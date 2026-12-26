// SPDX-License-Identifier: Apache-2.0
// Plays the same input to a QwtPlot 6.3.0 with Qwt's interaction classes and to one with Splot's,
// and compares them after every step. Qwt is linked into tests only.
//
// ACCEPTED DIFFERENCES, each bounded or shown by a test below.
//
// 1 to 3 have one cause. Before it takes its picture, QwtPanner disables every QwtPicker of the
// canvas and enables it again, which moves the zoomer to the front of the canvas's event filters.
// Splot's panner does not touch other filters. 1 and 2 show when the zoomer was behind the panner,
// that is when the tools were enabled again in the order of PlotWidgetBase::setZoomEnabled.
//
// 1. The move shifts the list that Qt is walking, and the panner gets the same press twice; Splot's
//    gets it once. Qwt's second call only repeats the first, but an override that is not idempotent
//    (PlotPanner pushes an override cursor) is out of balance.
// 2. When a selection and a pan are active together, the release goes to Qwt's zoomer first and to
//    Splot's panner first. Splot does what Qwt does when its panner is first.
// 3. A filter that the application installed after the tools, to take presses before them
//    (PlotJuggler's legend), comes after Qwt's zoomer once a pan has begun.
// 4. A wheel event during a selection moves its corner to the position of the event; Qwt moves it
// to
//    QCursor::pos(), which may be elsewhere when the event is handled. All other steps here put the
//    cursor where the event is.
// 5. Qwt repaints its tracker only when the corner moves. When the cursor leaves the canvas during
// a
//    selection, or the ranges change, the old text stays until something repaints it, and is cut to
//    its old rectangle; Splot's is up to date. What is compared is the text and the rectangle that
//    Qwt would paint.

#include <gtest/gtest.h>
#include <qwt_plot.h>
#include <qwt_plot_canvas.h>
#include <qwt_plot_item.h>
#include <qwt_plot_magnifier.h>
#include <qwt_plot_panner.h>
#include <qwt_plot_zoomer.h>
#include <qwt_scale_div.h>
#include <qwt_scale_map.h>
#include <qwt_text.h>

#include <QApplication>
#include <QCursor>
#include <QKeyEvent>
#include <QMouseEvent>
#include <QPainter>
#include <QStack>
#include <QTest>
#include <QWheelEvent>

#include <algorithm>
#include <cstring>
#include <iomanip>
#include <iostream>
#include <memory>
#include <set>
#include <sstream>
#include <string>
#include <vector>

#include "../../axis/tests/qwt_test_support.h"
#include "splot/interaction/magnifier.h"
#include "splot/interaction/panner.h"
#include "splot/interaction/zoomer.h"

namespace splot {
namespace {

class QwtPlotView : public PlotView {
public:
  explicit QwtPlotView(QwtPlot* plot) : plot_(plot) {
  }

  QWidget* canvas() const override {
    return plot_->canvas();
  }
  ScaleMap scaleMap(Axis axis) const override {
    const QwtScaleMap source = plot_->canvasMap(id(axis));
    ScaleMap map;
    map.setScaleInterval(source.s1(), source.s2());
    map.setPaintInterval(source.p1(), source.p2());
    return map;
  }
  void setRange(Axis axis, double v1, double v2) override {
    plot_->setAxisScale(id(axis), v1, v2);
  }
  bool autoReplot() const override {
    return plot_->autoReplot();
  }
  void setAutoReplot(bool on) override {
    plot_->setAutoReplot(on);
  }
  void replot() override {
    plot_->replot();
  }

private:
  static QwtAxisId id(Axis axis) {
    return axis == X_AXIS ? QwtPlot::xBottom : QwtPlot::yLeft;
  }

  QwtPlot* plot_;
};

using Log = std::vector<std::string>;

std::string text(const QRectF& rect) {
  std::ostringstream out;
  out << std::hexfloat << rect.x() << ' ' << rect.y() << ' ' << rect.width() << ' '
      << rect.height();
  return out.str();
}

// The library classes, brought to one constructor and one configuration.

class QwtZoomer : public QwtPlotZoomer {
public:
  explicit QwtZoomer(PlotView* view) : QwtPlotZoomer(view->canvas(), false) {
  }
  void trackerOff() {
    setTrackerMode(AlwaysOff);
  }
  QString currentTrackerText() const {
    return trackerText(trackerPosition()).text();
  }
  QRect currentTrackerRect() const {
    return trackerRect(trackerFont());
  }
  void zoomOut() {  // An override of zoom(QRectF) hides zoom(int).
    zoom(0);
  }
};

/// PlotJuggler's PlotZoomer calls the release of QwtPlotPicker: no button walks the zoom stack.
class QwtDragZoomer : public QwtZoomer {
public:
  using QwtZoomer::QwtZoomer;

protected:
  void widgetMouseReleaseEvent(QMouseEvent* event) override {
    QwtPlotPicker::widgetMouseReleaseEvent(event);
  }
};

class SplotZoomer : public Zoomer {
public:
  using Zoomer::Zoomer;
  void trackerOff() {
    setTrackerEnabled(false);
  }
  QString currentTrackerText() const {
    return trackerText();
  }
  QRect currentTrackerRect() const {
    return trackerRect();
  }
  void zoomOut() {
    zoom(0);
  }
};

/// The same with Splot.
class SplotDragZoomer : public SplotZoomer {
public:
  explicit SplotDragZoomer(PlotView* view) : SplotZoomer(view) {
    setMousePattern(MouseSelect2, Qt::NoButton);
    setMousePattern(MouseSelect3, Qt::NoButton);
    setMousePattern(MouseSelect6, Qt::NoButton);
  }
};

class QwtPannerTool : public QwtPlotPanner {
public:
  explicit QwtPannerTool(PlotView* view) : QwtPlotPanner(view->canvas()) {
  }
};

class QwtMagnifierTool : public QwtPlotMagnifier {
public:
  explicit QwtMagnifierTool(PlotView* view) : QwtPlotMagnifier(view->canvas()) {
    setMouseButton(Qt::NoButton);
  }
};

// PlotJuggler's overrides, written once over both libraries.

template <typename Base>
class JugglerZoomer : public Base {
public:
  JugglerZoomer(PlotView* view, Log* log) : Base(view), view_(view), log_(log) {
    this->trackerOff();
  }
  void keepAspectRatio(bool keep) {
    keep_ratio_ = keep;
  }

  void zoom(const QRectF& rect) override {
    QRectF fitted = rect.normalized();
    const QRectF canvas = view_->canvas()->contentsRect();
    if (keep_ratio_ && canvas.height() > 0.0 && fitted.height() > 0.0) {
      const double ratio = canvas.width() / canvas.height();
      const QPointF center = fitted.center();
      fitted.setSize(fitted.width() / fitted.height() < ratio ?
                         QSizeF(fitted.height() * ratio, fitted.height()) :
                         QSizeF(fitted.width(), fitted.width() / ratio));
      fitted.moveCenter(center);
    }
    Base::zoom(keep_ratio_ ? fitted : rect);
  }

protected:
  void widgetMousePressEvent(QMouseEvent* event) override {
    pressed_ = this->mouseMatch(Base::MouseSelect1, event);
    if (pressed_) {
      start_ = event->position().toPoint();
    }
    Base::widgetMousePressEvent(event);
  }

  void widgetMouseMoveEvent(QMouseEvent* event) override {
    if (pressed_) {
      const QRect drawn(event->position().toPoint(), start_);
      const QRectF rect = this->invTransform(drawn.normalized());
      const QSizeF min_size = minZoomSize();
      const bool large = rect.width() > min_size.width() && rect.height() > min_size.height();
      if (large && !zooming_) {
        zooming_ = true;
        log_->push_back("zoom cursor on");
        this->setRubberBand(Base::RectRubberBand);
        this->setRubberBandPen(QPen(Qt::red, 1, Qt::DashLine));
      } else if (!large && zooming_) {
        zooming_ = false;
        log_->push_back("zoom cursor off");
        this->setRubberBand(Base::NoRubberBand);
      }
    }
    Base::widgetMouseMoveEvent(event);
  }

  void widgetMouseReleaseEvent(QMouseEvent* event) override {
    pressed_ = false;
    zooming_ = false;
    Base::widgetMouseReleaseEvent(event);
  }

  bool accept(QPolygon& polygon) const override {
    log_->push_back("accept " + std::to_string(polygon.size()));
    if (polygon.size() < 2) {
      return false;
    }
    const QRectF rect = this->invTransform(QRect(polygon.first(), polygon.last()).normalized());
    const QSizeF min_size = minZoomSize();
    if (rect.width() < min_size.width() && rect.height() < min_size.height()) {
      return false;
    }
    return Base::accept(polygon);
  }

  QSizeF minZoomSize() const override {
    return this->scaleRect().size() * 0.02;
  }

private:
  PlotView* view_;
  Log* log_;
  bool pressed_ = false;
  bool zooming_ = false;
  bool keep_ratio_ = false;
  QPoint start_;
};

template <typename Base>
class JugglerPanner : public Base {
public:
  JugglerPanner(PlotView* view, Log* log) : Base(view), log_(log) {
  }

  void moveCanvas(int dx, int dy) override {
    Base::moveCanvas(dx, dy);
    log_->push_back("moved " + std::to_string(dx) + ' ' + std::to_string(dy));
  }

protected:
  void widgetMousePressEvent(QMouseEvent* event) override {
    Qt::MouseButton button = Qt::NoButton;
    Qt::KeyboardModifiers modifiers;
    this->getMouseButton(button, modifiers);
    if (event->button() == button && event->modifiers() == modifiers) {
      log_->push_back("pan cursor on");
    }
    Base::widgetMousePressEvent(event);
  }

private:
  Log* log_;
};

template <typename Base>
class JugglerMagnifier : public Base {
public:
  JugglerMagnifier(PlotView* view, Log* log) : Base(view), view_(view), log_(log) {
  }

  void rescale(double factor) override {
    log_->push_back("rescale " + std::to_string(factor));
    const double scale = std::abs(1.0 / factor);
    if (scale == 1.0) {
      return;
    }
    const bool auto_replot = view_->autoReplot();
    view_->setAutoReplot(false);
    for (const PlotView::Axis axis : { PlotView::X_AXIS, PlotView::Y_AXIS }) {
      const ScaleMap map = view_->scaleMap(axis);
      const double center = axis == PlotView::X_AXIS ? mouse_.x() : mouse_.y();
      const double width = map.s2() - map.s1();
      const double ratio = (map.s2() - center) / width;
      view_->setRange(axis, center - width * scale * (1.0 - ratio), center + width * scale * ratio);
    }
    view_->setAutoReplot(auto_replot);
    view_->replot();
  }

protected:
  void widgetWheelEvent(QWheelEvent* event) override {
    remember(event->position().toPoint());
    Base::widgetWheelEvent(event);
  }
  void widgetMousePressEvent(QMouseEvent* event) override {
    remember(event->position().toPoint());
    Base::widgetMousePressEvent(event);
  }

private:
  void remember(const QPoint& pos) {
    mouse_ = { view_->scaleMap(PlotView::X_AXIS).invTransform(pos.x()),
               view_->scaleMap(PlotView::Y_AXIS).invTransform(pos.y()) };
  }

  PlotView* view_;
  Log* log_;
  QPointF mouse_;
};

/// The library's own zoom, pan and wheel.
template <typename Base>
class PlainTool : public Base {
public:
  PlainTool(PlotView* view, Log* /*log*/) : Base(view) {
  }
  void keepAspectRatio(bool /*keep*/) {
  }
};

template <typename ZoomerType, typename PannerType, typename MagnifierType>
struct Tools {
  using Zoom = ZoomerType;
  using Pan = PannerType;
  using Magnify = MagnifierType;
};

using QwtJuggler = Tools<JugglerZoomer<QwtDragZoomer>, JugglerPanner<QwtPannerTool>,
                         JugglerMagnifier<QwtMagnifierTool>>;
using SplotJuggler =
    Tools<JugglerZoomer<SplotDragZoomer>, JugglerPanner<Panner>, JugglerMagnifier<Magnifier>>;
using QwtPlain = Tools<PlainTool<QwtZoomer>, PlainTool<QwtPannerTool>, PlainTool<QwtMagnifierTool>>;
using SplotPlain = Tools<PlainTool<SplotZoomer>, PlainTool<Panner>, PlainTool<Magnifier>>;

struct Step {
  enum Kind {
    PRESS,
    MOVE,
    RELEASE,
    DOUBLE_CLICK,
    WHEEL,
    KEY,
    LEAVE,
    FOCUS_OUT,
    DEACTIVATE,
    ZOOM_OUT,             ///< zoom(0), by the program.
    SET_BASE,             ///< setZoomBase(value).
    SWAP,                 ///< PlotJuggler's swap of zoom and pan (value: swapped).
    ENABLE_AS_BUILT,      ///< All four, in the order in which they were created.
    ENABLE_ZOOMER_FIRST,  ///< All four, in the order of PlotWidgetBase::setZoomEnabled.
    RESIZE,
    SET_VIEW,  ///< New ranges from the program, as a streaming plot does.
  };
  Kind kind = MOVE;
  QPoint pos;  ///< In the canvas. In RESIZE, the size of the plot.
  Qt::MouseButton button = Qt::NoButton;
  Qt::KeyboardModifiers modifiers;
  QPoint delta;
  int key = 0;
  bool value = false;  ///< In WHEEL: the cursor stays where it is.
  QRectF view;
};

std::ostream& operator<<(std::ostream& out, const Step& step) {
  static const char* const NAMES[] = {
    "press",     "move",       "release", "double-click", "wheel", "key",    "leave",
    "focus-out", "deactivate", "zoom(0)", "setZoomBase",  "swap",  "enable", "enable-zoomer-first",
    "resize",    "set-view"
  };
  return out << NAMES[step.kind] << " pos=" << step.pos.x() << ',' << step.pos.y()
             << " button=" << int(step.button) << " mods=" << std::hex << step.modifiers.toInt()
             << " key=" << step.key << std::dec << " delta=" << step.delta.x() << ','
             << step.delta.y() << " value=" << step.value;
}

struct Script {
  bool rebase = false;      ///< PlotWidgetBase::replot: every change resets the zoom base.
  bool keep_ratio = false;  ///< PlotJuggler's XY plots.
  QSize size{ 640, 480 };
  QRectF view{ 0.0, 0.0, 10.0, 5.0 };
  bool x_inverted = false;
  bool y_inverted = false;
  std::vector<Step> steps;
};

/// Everything compared after a step.
struct Frame {
  double range[4] = {};
  QList<QRectF> stack;
  int index = 0;
  bool tracking = false;
  int overlays = 0;  ///< Visible: the rubber band and the moving pictures.
  std::string tracker_text;
  QRect tracker;  ///< Empty when no tracker shows.
  Log log;        ///< Signals and hook calls of this step, with arguments.
};

bool sameBits(double a, double b) {
  return std::memcmp(&a, &b, sizeof a) == 0;
}

bool sameRect(const QRectF& a, const QRectF& b) {  // QRectF::operator== is fuzzy.
  return sameBits(a.x(), b.x()) && sameBits(a.y(), b.y()) && sameBits(a.width(), b.width()) &&
         sameBits(a.height(), b.height());
}

bool sameRanges(const Frame& a, const Frame& b) {
  return std::equal(std::begin(a.range), std::end(a.range), std::begin(b.range), sameBits);
}

bool operator==(const Frame& a, const Frame& b) {
  return sameRanges(a, b) && a.index == b.index && a.tracking == b.tracking &&
         a.overlays == b.overlays && a.tracker_text == b.tracker_text && a.tracker == b.tracker &&
         a.log == b.log && a.stack.size() == b.stack.size() &&
         std::equal(a.stack.begin(), a.stack.end(), b.stack.begin(), sameRect);
}

std::ostream& operator<<(std::ostream& out, const Frame& frame) {
  out << std::setprecision(17) << "x [" << frame.range[0] << ", " << frame.range[1] << "] y ["
      << frame.range[2] << ", " << frame.range[3] << "] index " << frame.index << " of "
      << frame.stack.size() << " tracking " << frame.tracking << " overlays " << frame.overlays
      << " tracker '" << frame.tracker_text << "' " << frame.tracker.x() << ',' << frame.tracker.y()
      << ' ' << frame.tracker.width() << 'x' << frame.tracker.height();
  for (const QRectF& rect : frame.stack) {
    out << "\n      stack " << text(rect);
  }
  for (const std::string& line : frame.log) {
    out << "\n      " << line;
  }
  return out;
}

/// Something to see in the moving picture.
class Lines : public QwtPlotItem {
public:
  void draw(QPainter* painter, const QwtScaleMap& x, const QwtScaleMap& y,
            const QRectF& /*canvas*/) const override {
    painter->setPen(Qt::darkGreen);
    for (int i = 1; i < 10; ++i) {
      painter->drawLine(QPointF(x.transform(i), y.p1()), QPointF(x.transform(10 - i), y.p2()));
    }
  }
};

/// One plot in a window, with the tools set up as PlotWidgetBase does.
template <typename ToolSet>
class Side {
public:
  explicit Side(const Script& script) {
    auto* canvas = new QwtPlotCanvas();
    canvas->setFrameStyle(QFrame::Box | QFrame::Plain);
    canvas->setLineWidth(1);
    canvas->setPalette(QColor(240, 240, 250));
    plot_.setCanvas(canvas);
    (new Lines())->attach(&plot_);
    setView(script.view, script.x_inverted, script.y_inverted);
    plot_.resize(script.size);
    plot_.move(0, 0);
    plot_.show();
    static_cast<void>(QTest::qWaitForWindowExposed(&plot_));
    plot_.replot();

    using Zoom = typename ToolSet::Zoom;
    magnifier_ = new typename ToolSet::Magnify(&view_, &log_);
    panner1_ = new typename ToolSet::Pan(&view_, &log_);
    panner2_ = new typename ToolSet::Pan(&view_, &log_);
    zoomer_ = new Zoom(&view_, &log_);
    zoomer_->keepAspectRatio(script.keep_ratio);
    zoomer_->setRubberBandPen(QPen(Qt::blue, 1, Qt::DotLine));
    zoomer_->setMousePattern(Zoom::MouseSelect1, Qt::LeftButton, Qt::NoModifier);
    if (!std::is_base_of_v<QwtDragZoomer, Zoom> && !std::is_base_of_v<SplotDragZoomer, Zoom>) {
      // ChartPreviewWidget: the middle button pans.
      zoomer_->setMousePattern(Zoom::MouseSelect3, Qt::NoButton);
    }
    magnifier_->setZoomInKey(Qt::Key_Plus, Qt::ControlModifier);
    magnifier_->setZoomOutKey(Qt::Key_Minus, Qt::ControlModifier);
    panner1_->setMouseButton(Qt::LeftButton, Qt::ControlModifier);
    panner2_->setMouseButton(Qt::MiddleButton, Qt::NoModifier);
    QObject::connect(zoomer_, &Zoom::zoomed, &plot_, [this, script](const QRectF& rect) {
      log_.push_back("zoomed " + text(rect));
      if (script.rebase) {
        zoomer_->setZoomBase(false);
      }
    });
    settle();
  }

  /// Lets the panners see the next events before the zoomer, or after it.
  void setPannersFirst(bool first) {
    if (first) {
      canvas()->installEventFilter(panner1_);  // Installed again, a filter moves to the front.
      canvas()->installEventFilter(panner2_);
    } else {
      canvas()->installEventFilter(zoomer_);
    }
  }

  Frame play(const Step& step) {
    log_.clear();
    QWidget* canvas = plot_.canvas();
    const QPoint global = canvas->mapToGlobal(step.pos);
    const auto mouse = [&](QEvent::Type type) {
      QCursor::setPos(global);  // The cursor is where the event is.
      if (type == QEvent::MouseButtonRelease) {
        buttons_ &= ~Qt::MouseButtons(step.button);
      } else if (type != QEvent::MouseMove) {
        buttons_ |= step.button;
      }
      QMouseEvent event(type, step.pos, global, step.button, buttons_, step.modifiers);
      QCoreApplication::sendEvent(canvas, &event);
    };
    const auto simple = [&](QEvent::Type type) {
      QEvent event(type);
      QCoreApplication::sendEvent(canvas, &event);
    };
    switch (step.kind) {
      case Step::PRESS:
        mouse(QEvent::MouseButtonPress);
        break;
      case Step::MOVE:
        mouse(QEvent::MouseMove);
        break;
      case Step::RELEASE:
        mouse(QEvent::MouseButtonRelease);
        break;
      case Step::DOUBLE_CLICK:
        mouse(QEvent::MouseButtonDblClick);
        break;
      case Step::WHEEL: {
        if (!step.value) {
          QCursor::setPos(global);
        }
        QWheelEvent event(step.pos, global, QPoint(), step.delta, buttons_, step.modifiers,
                          Qt::NoScrollPhase, false);
        QCoreApplication::sendEvent(canvas, &event);
        break;
      }
      case Step::KEY: {
        QKeyEvent press(QEvent::KeyPress, step.key, step.modifiers, QString(), step.value);
        QCoreApplication::sendEvent(canvas, &press);
        QKeyEvent release(QEvent::KeyRelease, step.key, step.modifiers, QString(), step.value);
        QCoreApplication::sendEvent(canvas, &release);
        break;
      }
      case Step::LEAVE:
        simple(QEvent::Leave);
        break;
      case Step::FOCUS_OUT: {
        QFocusEvent event(QEvent::FocusOut);
        QCoreApplication::sendEvent(canvas, &event);
        break;
      }
      case Step::DEACTIVATE:
        simple(QEvent::WindowDeactivate);
        break;
      case Step::ZOOM_OUT:
        zoomer_->zoomOut();
        break;
      case Step::SET_BASE:
        zoomer_->setZoomBase(step.value);
        break;
      case Step::SWAP:
        zoomer_->setMousePattern(ToolSet::Zoom::MouseSelect1, Qt::LeftButton,
                                 step.value ? Qt::ControlModifier : Qt::NoModifier);
        panner1_->setMouseButton(Qt::LeftButton, step.value ? Qt::NoModifier : Qt::ControlModifier);
        break;
      case Step::ENABLE_AS_BUILT:
        magnifier_->setEnabled(step.value);
        panner1_->setEnabled(step.value);
        panner2_->setEnabled(step.value);
        zoomer_->setEnabled(step.value);
        break;
      case Step::ENABLE_ZOOMER_FIRST:
        zoomer_->setEnabled(step.value);
        magnifier_->setEnabled(step.value);
        panner1_->setEnabled(step.value);
        panner2_->setEnabled(step.value);
        break;
      case Step::RESIZE:
        plot_.resize(step.pos.x(), step.pos.y());
        break;
      case Step::SET_VIEW:
        setView(step.view, false, false);
        plot_.replot();
        break;
    }
    settle();
    return frame();
  }

  QWidget* canvas() {
    return plot_.canvas();
  }

  /// The contents of the canvas as the user sees them, without its frame.
  QImage picture() {
    const QRect contents = plot_.canvas()->contentsRect();
    return plot_.grab(contents.translated(plot_.canvas()->pos()))
        .toImage()
        .convertToFormat(QImage::Format_RGB32);
  }

  Frame frame() {
    Frame result;
    const QwtScaleDiv& x = plot_.axisScaleDiv(QwtPlot::xBottom);
    const QwtScaleDiv& y = plot_.axisScaleDiv(QwtPlot::yLeft);
    result.range[0] = x.lowerBound();
    result.range[1] = x.upperBound();
    result.range[2] = y.lowerBound();
    result.range[3] = y.upperBound();
    result.stack = zoomer_->zoomStack();
    result.index = int(zoomer_->zoomRectIndex());
    result.tracking = plot_.canvas()->hasMouseTracking();
    for (const QObject* child : plot_.canvas()->children()) {
      const auto* widget = qobject_cast<const QWidget*>(child);
      if (widget == nullptr || !widget->isVisible()) {
        continue;
      }
      if (child->objectName() != "PickerTracker" && child->objectName() != "splotTracker") {
        ++result.overlays;
      } else if (const QRect rect = zoomer_->currentTrackerRect(); !rect.isEmpty()) {
        result.tracker = rect;
        result.tracker_text = zoomer_->currentTrackerText().toStdString();
      }
    }
    result.log = log_;
    return result;
  }

private:
  void setView(const QRectF& view, bool x_inverted, bool y_inverted) {
    double x[2] = { view.left(), view.right() };
    double y[2] = { view.top(), view.bottom() };
    plot_.setAxisScale(QwtPlot::xBottom, x[x_inverted ? 1 : 0], x[x_inverted ? 0 : 1]);
    plot_.setAxisScale(QwtPlot::yLeft, y[y_inverted ? 1 : 0], y[y_inverted ? 0 : 1]);
  }

  /// Layout requests, and the mouse moves that QCursor::setPos produces.
  static void settle() {
    QCoreApplication::sendPostedEvents();
    QCoreApplication::processEvents();
  }

  Log log_;
  Qt::MouseButtons buttons_;
  QwtPlot plot_;
  QwtPlotView view_{ &plot_ };
  typename ToolSet::Magnify* magnifier_ = nullptr;
  typename ToolSet::Pan* panner1_ = nullptr;
  typename ToolSet::Pan* panner2_ = nullptr;
  typename ToolSet::Zoom* zoomer_ = nullptr;
};

/// In the steps of `panners_first`, the panners see the event before the zoomer.
template <typename ToolSet>
std::vector<Frame> play(const Script& script, const std::set<std::size_t>& panners_first = {}) {
  // One window at a time: both have the same place, so the cursor means the same to both.
  QCursor::setPos(2000, 2000);
  Side<ToolSet> side(script);
  std::vector<Frame> frames{ side.frame() };
  for (std::size_t i = 0; i < script.steps.size(); ++i) {
    const bool reorder = panners_first.count(i) != 0;
    if (reorder) {
      side.setPannersFirst(true);
    }
    frames.push_back(side.play(script.steps[i]));
    if (reorder) {
      side.setPannersFirst(false);
    }
  }
  return frames;
}

struct Comparison {
  std::vector<Frame> qwt;
  std::vector<Frame> splot;
  std::size_t first_difference = 0;  ///< In `qwt`; 0 is the state before the first step.

  void findDifference() {
    const auto at = std::mismatch(qwt.begin(), qwt.end(), splot.begin()).first;
    first_difference = std::size_t(at - qwt.begin());
  }

  bool equal() const {
    return first_difference == qwt.size();
  }
};

Comparison compare(const Script& script, bool juggler) {
  Comparison result;
  result.qwt = juggler ? play<QwtJuggler>(script) : play<QwtPlain>(script);
  result.splot = juggler ? play<SplotJuggler>(script) : play<SplotPlain>(script);
  result.findDifference();
  return result;
}

std::string describe(const Script& script, const Comparison& comparison) {
  std::ostringstream out;
  const std::size_t at = comparison.first_difference;
  for (std::size_t i = 0; i < at; ++i) {
    out << "  " << script.steps[i] << '\n';
  }
  if (!comparison.equal()) {
    out << "    Qwt:   " << comparison.qwt[at] << "\n    Splot: " << comparison.splot[at] << '\n';
  }
  return out.str();
}

Step mouse(Step::Kind kind, QPoint pos, Qt::MouseButton button = Qt::NoButton,
           Qt::KeyboardModifiers modifiers = Qt::NoModifier) {
  Step step;
  step.kind = kind;
  step.pos = pos;
  step.button = button;
  step.modifiers = modifiers;
  return step;
}

Step wheel(QPoint pos, QPoint delta, Qt::KeyboardModifiers modifiers = Qt::NoModifier) {
  Step step = mouse(Step::WHEEL, pos, Qt::NoButton, modifiers);
  step.delta = delta;
  return step;
}

Step key(int code, Qt::KeyboardModifiers modifiers = Qt::NoModifier, bool auto_repeat = false) {
  Step step;
  step.kind = Step::KEY;
  step.key = code;
  step.modifiers = modifiers;
  step.value = auto_repeat;
  return step;
}

Step program(Step::Kind kind, bool value = false) {
  Step step;
  step.kind = kind;
  step.value = value;
  return step;
}

class ScriptGenerator {
public:
  ScriptGenerator(std::uint64_t seed, Step::Kind enable_order)
    : random_(seed), enable_order_(enable_order) {
  }

  Script next() {
    script_ = {};
    script_.rebase = random_.chance(0.4);
    script_.keep_ratio = random_.chance(0.3);
    script_.size = { random_.integer(250, 900), random_.integer(200, 700) };
    script_.view = view();
    script_.x_inverted = random_.chance(0.1);
    script_.y_inverted = random_.chance(0.1);
    const int gestures = random_.integer(4, 12);
    for (int i = 0; i < gestures; ++i) {
      gesture();
    }
    return script_;
  }

private:
  QRectF view() {
    const double center = random_.chance(0.3) ? 1.7e9 : random_.uniform(-100.0, 100.0);
    const double width = random_.logUniform(1e-2, 1e4);
    const double height = random_.logUniform(1e-4, 1e6);
    return { center, random_.uniform(-1.0, 1.0) * height, width, height };
  }

  QPoint pos() {
    const int margin = random_.chance(0.1) ? 60 : 0;  // Sometimes outside the canvas.
    return { random_.integer(-margin, script_.size.width() - 80 + margin),
             random_.integer(-margin, script_.size.height() - 50 + margin) };
  }

  Qt::KeyboardModifiers modifiers() {
    const Qt::KeyboardModifiers all[] = { Qt::NoModifier,      Qt::NoModifier,
                                          Qt::NoModifier,      Qt::ControlModifier,
                                          Qt::ControlModifier, Qt::ShiftModifier,
                                          Qt::AltModifier };
    return all[random_.integer(0, 6)];
  }

  Qt::MouseButton button() {
    const Qt::MouseButton all[] = { Qt::LeftButton, Qt::LeftButton, Qt::LeftButton,
                                    Qt::MiddleButton, Qt::RightButton };
    return all[random_.integer(0, 4)];
  }

  void add(const Step& step) {
    script_.steps.push_back(step);
  }

  void drag() {
    const Qt::MouseButton pressed = button();
    const Qt::KeyboardModifiers held = modifiers();
    const QPoint start = pos();
    add(mouse(Step::PRESS, start, pressed, held));
    const bool click = random_.chance(0.15);
    QPoint last = start;
    const int moves = random_.integer(0, 4);
    for (int i = 0; i < moves; ++i) {
      last = click ? start + QPoint(random_.integer(-6, 6), random_.integer(-6, 6)) : pos();
      add(mouse(Step::MOVE, last, Qt::NoButton, held));
      if (random_.chance(0.12)) {
        interruption();
      }
    }
    if (!random_.chance(0.05)) {
      add(mouse(Step::RELEASE, random_.chance(0.8) ? last : pos(), pressed, held));
    }
    if (click && random_.chance(0.3)) {
      add(mouse(Step::DOUBLE_CLICK, last, pressed, held));
      add(mouse(Step::RELEASE, last, pressed, held));
    }
  }

  void anyKey() {
    const int codes[] = { Qt::Key_Plus,   Qt::Key_Minus,  Qt::Key_Plus,  Qt::Key_Minus,
                          Qt::Key_Escape, Qt::Key_Return, Qt::Key_Left,  Qt::Key_Right,
                          Qt::Key_Up,     Qt::Key_Down,   Qt::Key_Space, Qt::Key_A };
    add(key(codes[random_.integer(0, 11)], modifiers(), random_.chance(0.3)));
  }

  void anyWheel() {
    const int deltas[] = { 120, -120, 240, -240, 15, -45, 0 };
    const int main = deltas[random_.integer(0, 6)];
    const int other = random_.chance(0.2) ? deltas[random_.integer(0, 6)] : 0;
    add(wheel(pos(), { other, main }, modifiers()));
  }

  void interruption() {
    switch (random_.integer(0, 11)) {
      case 0:
        add(program(Step::LEAVE));
        break;
      case 1:
        add(program(Step::FOCUS_OUT));
        break;
      case 2:
        add(program(Step::DEACTIVATE));
        break;
      case 3:
        add(program(enable_order_, false));
        if (random_.chance(0.3)) {
          add(mouse(Step::RELEASE, pos(), button()));
        }
        add(program(enable_order_, true));
        break;
      case 4:
        add(mouse(Step::PRESS, pos(), button(), modifiers()));
        break;
      case 5:
        add(mouse(Step::RELEASE, pos(), button(), modifiers()));
        break;
      case 6: {
        Step step = program(Step::RESIZE);
        step.pos = { random_.integer(250, 900), random_.integer(200, 700) };
        script_.steps.push_back(step);
        break;
      }
      case 7: {
        Step step = program(Step::SET_VIEW);
        step.view = view();
        add(step);
        break;
      }
      case 8:
        add(program(Step::SET_BASE, random_.chance(0.5)));
        break;
      case 9:
        add(program(Step::SWAP, random_.chance(0.5)));
        break;
      case 10:
        anyWheel();
        break;
      default:
        anyKey();
        break;
    }
  }

  void gesture() {
    const double choice = random_.uniform(0.0, 1.0);
    if (choice < 0.5) {
      drag();
    } else if (choice < 0.7) {
      anyWheel();
    } else if (choice < 0.85) {
      anyKey();
    } else if (choice < 0.9) {
      add(program(Step::ZOOM_OUT));
    } else {
      interruption();
    }
  }

  Random random_;
  Step::Kind enable_order_;
  Script script_;
};

/// Counts, so that a run that never zooms or pans cannot pass as a comparison.
struct Coverage {
  int steps = 0;
  int zoomed = 0;
  int range_changes = 0;
  int bands_or_pictures = 0;
  int trackers = 0;
  std::size_t deepest_stack = 0;

  void add(const Comparison& comparison) {
    for (std::size_t i = 1; i < comparison.qwt.size(); ++i) {
      const Frame& frame = comparison.qwt[i];
      ++steps;
      for (const std::string& line : frame.log) {
        zoomed += line.rfind("zoomed", 0) == 0 ? 1 : 0;
      }
      range_changes += sameRanges(frame, comparison.qwt[i - 1]) ? 0 : 1;
      bands_or_pictures += frame.overlays > 0 ? 1 : 0;
      trackers += frame.tracker.isEmpty() ? 0 : 1;
      deepest_stack = std::max(deepest_stack, std::size_t(frame.stack.size()));
    }
  }
};

std::ostream& operator<<(std::ostream& out, const Coverage& coverage) {
  return out << coverage.steps << " steps, " << coverage.range_changes << " changed a range, "
             << coverage.zoomed << " zoomed signals, " << coverage.bands_or_pictures
             << " steps with a rubber band or a moving picture, " << coverage.trackers
             << " with a tracker, zoom stack up to " << coverage.deepest_stack;
}

void expectEqual(const Script& script, bool juggler) {
  const Comparison comparison = compare(script, juggler);
  EXPECT_TRUE(comparison.equal()) << describe(script, comparison);
}

void playRandom(bool juggler, std::uint64_t seed) {
  constexpr int SEQUENCES = 500;
  ScriptGenerator generator(seed, Step::ENABLE_AS_BUILT);
  Coverage coverage;
  int different = 0;
  for (int i = 0; i < SEQUENCES; ++i) {
    const Script script = generator.next();
    const Comparison comparison = compare(script, juggler);
    coverage.add(comparison);
    if (!comparison.equal() && ++different <= 5) {
      ADD_FAILURE() << "sequence " << i << '\n' << describe(script, comparison);
    }
  }
  std::cout << "[ COMPARED ] " << SEQUENCES << " sequences, " << coverage << "; " << different
            << " sequences differ\n";
  EXPECT_EQ(different, 0);
  EXPECT_GT(coverage.zoomed, SEQUENCES / 2);
  EXPECT_GT(coverage.range_changes, SEQUENCES);
  EXPECT_GT(coverage.bands_or_pictures, SEQUENCES);
  if (juggler) {
    EXPECT_EQ(coverage.trackers, 0);
  } else {
    EXPECT_GT(coverage.trackers, SEQUENCES);
  }
}

/// A drag from `start` over `middle` to `end`.
std::vector<Step> drag(Qt::MouseButton button, Qt::KeyboardModifiers modifiers, QPoint start,
                       QPoint middle, QPoint end) {
  return { mouse(Step::PRESS, start, button, modifiers),
           mouse(Step::MOVE, middle, Qt::NoButton, modifiers),
           mouse(Step::MOVE, end, Qt::NoButton, modifiers),
           mouse(Step::RELEASE, end, button, modifiers) };
}

Script scriptOf(std::initializer_list<std::vector<Step>> parts) {
  Script script;
  for (const std::vector<Step>& part : parts) {
    script.steps.insert(script.steps.end(), part.begin(), part.end());
  }
  return script;
}

TEST(QwtInteraction, ZoomPanAndWheel) {
  const Script script = scriptOf({
      drag(Qt::LeftButton, Qt::NoModifier, { 100, 100 }, { 200, 150 }, { 300, 250 }),
      drag(Qt::LeftButton, Qt::ControlModifier, { 100, 100 }, { 200, 150 }, { 130, 80 }),
      drag(Qt::MiddleButton, Qt::NoModifier, { 100, 100 }, { 900, 150 }, { 900, 80 }),
      { wheel({ 50, 60 }, { 0, 120 }), wheel({ 300, 60 }, { 0, -240 }) },
      { key(Qt::Key_Plus, Qt::ControlModifier), key(Qt::Key_Minus, Qt::ControlModifier) },
      drag(Qt::LeftButton, Qt::NoModifier, { 400, 300 }, { 200, 150 }, { 100, 250 }),
      { program(Step::ZOOM_OUT), key(Qt::Key_Plus), key(Qt::Key_Minus), key(Qt::Key_Escape) },
      { mouse(Step::RELEASE, { 9, 9 }, Qt::RightButton) },
  });
  expectEqual(script, true);
  expectEqual(script, false);
}

/// Plays the script to both and compares the pixels of the canvas after every step, which must have
/// changed in the steps of `visible`.
template <typename QwtTools, typename SplotTools>
void comparePictures(const Script& script, const std::set<std::size_t>& visible) {
  Side<QwtTools> qwt(script);
  std::vector<QImage> expected;
  for (const Step& step : script.steps) {
    qwt.play(step);
    expected.push_back(qwt.picture());
  }
  Side<SplotTools> splot(script);
  for (std::size_t i = 0; i < script.steps.size(); ++i) {
    splot.play(script.steps[i]);
    const QImage actual = splot.picture();
    ASSERT_EQ(actual.size(), expected[i].size());
    int different = 0;
    for (int y = 0; y < actual.height(); ++y) {
      for (int x = 0; x < actual.width(); ++x) {
        different += actual.pixel(x, y) != expected[i].pixel(x, y) ? 1 : 0;
      }
    }
    EXPECT_EQ(different, 0) << "pixels, after step " << i << ": " << script.steps[i];
    if (visible.count(i) != 0) {
      EXPECT_NE(actual, expected[i - 1]) << i;
    }
  }
}

TEST(QwtInteraction, PicturesDuringTheGestures) {
  // The gesture shows: a rubber band, or a moved picture.
  comparePictures<QwtJuggler, SplotJuggler>(
      scriptOf({
          drag(Qt::LeftButton, Qt::NoModifier, { 100, 100 }, { 200, 150 }, { 300, 250 }),
          drag(Qt::LeftButton, Qt::ControlModifier, { 100, 100 }, { 200, 150 }, { 30, 180 }),
      }),
      { 1, 2, 5, 6 });
}

TEST(QwtInteraction, PicturesWithTheTracker) {
  comparePictures<QwtPlain, SplotPlain>(
      scriptOf({
          { mouse(Step::MOVE, { 300, 200 }) },
          { mouse(Step::PRESS, { 300, 200 }, Qt::LeftButton) },
          { mouse(Step::MOVE, { 400, 300 }), mouse(Step::MOVE, { 200, 300 }) },
          { mouse(Step::MOVE, { 200, 100 }), mouse(Step::MOVE, { 400, 100 }) },
          { mouse(Step::MOVE, { 3, 3 }), mouse(Step::MOVE, { 560, 420 }) },
          { mouse(Step::RELEASE, { 560, 420 }, Qt::LeftButton) },
      }),
      { 1, 2, 3, 4, 5, 6, 7, 8 });
}

/// Accepted difference 2: a release that Qwt used to finish a selection and then to pan.
bool isZoomThenPan(const Step& step, const Log& log) {
  const auto accept = std::find(log.begin(), log.end(), "accept 2");
  return step.kind == Step::RELEASE && std::any_of(accept, log.end(), [](const std::string& line) {
           return line.rfind("moved", 0) == 0;
         });
}

// Accepted differences 1 and 2. Where a release ends a zoom and a pan, Qwt plays the sequence again
// with its panners before its zoomer for that release only: Splot must then be equal to Qwt in that
// step and in the rest of the sequence.
TEST(QwtInteraction, EnabledZoomerFirst) {
  constexpr int SEQUENCES = 500;
  ScriptGenerator generator(20261228, Step::ENABLE_ZOOMER_FIRST);
  Coverage coverage;
  int doubled = 0;
  std::size_t opposite = 0;
  std::size_t compared_after = 0;
  int different = 0;
  for (int i = 0; i < SEQUENCES; ++i) {
    const Script script = generator.next();
    Comparison comparison = compare(script, true);
    std::set<std::size_t> panners_first;
    int doubled_here = 0;
    while (true) {
      // Take out the second call, and nothing else.
      doubled_here = 0;
      for (std::size_t step = 1; step < comparison.qwt.size(); ++step) {
        Log& log = comparison.qwt[step].log;
        if (script.steps[step - 1].kind == Step::PRESS && log == Log(2, "pan cursor on")) {
          log.pop_back();
          ++doubled_here;
        }
      }
      comparison.findDifference();
      const std::size_t at = comparison.first_difference;
      if (comparison.equal() || at == 0 ||
          !isZoomThenPan(script.steps[at - 1], comparison.qwt[at].log) ||
          !panners_first.insert(at - 1).second) {
        break;
      }
      comparison.qwt = play<QwtJuggler>(script, panners_first);
    }
    coverage.add(comparison);
    doubled += doubled_here;
    opposite += panners_first.size();
    if (!panners_first.empty()) {
      compared_after += script.steps.size() - 1 - *panners_first.begin();
    }
    if (!comparison.equal() && ++different <= 5) {
      ADD_FAILURE() << "sequence " << i << '\n' << describe(script, comparison);
    }
  }
  std::cout << "[ COMPARED ] " << SEQUENCES << " sequences, " << coverage << "; " << doubled
            << " presses that Qwt delivers twice, " << opposite
            << " zooms and pans in opposite order with " << compared_after << " steps after them, "
            << different << " other differences\n";
  EXPECT_EQ(different, 0);
  EXPECT_GT(doubled, 0) << "Qwt no longer does this: remove the exception";
  EXPECT_LT(doubled, SEQUENCES / 10);
  EXPECT_GT(opposite, 0U) << "Qwt no longer does this: remove the exception";
  EXPECT_LT(opposite, std::size_t(SEQUENCES / 100));
}

// Accepted difference 4.
TEST(QwtInteraction, WheelDuringASelectionWithTheCursorElsewhere) {
  const QPoint start(100, 100);
  const QPoint cursor(150, 120);
  const QPoint event(300, 250);
  // With Control, the wheel does not zoom.
  Step wheel_elsewhere = wheel(event, { 0, 120 }, Qt::ControlModifier);
  wheel_elsewhere.value = true;
  const Script script = scriptOf({
      { mouse(Step::PRESS, start, Qt::LeftButton), mouse(Step::MOVE, cursor), wheel_elsewhere },
      { mouse(Step::RELEASE, cursor, Qt::LeftButton) },
  });
  const Comparison result = compare(script, false);
  const auto zoomed_to = [&](QPoint corner) {
    const Comparison plain =
        compare(scriptOf({ drag(Qt::LeftButton, Qt::NoModifier, start, corner, corner) }), false);
    EXPECT_TRUE(plain.equal());
    return plain.qwt.back().stack.back();
  };
  ASSERT_EQ(result.qwt.back().stack.size(), 2);
  ASSERT_EQ(result.splot.back().stack.size(), 2);
  EXPECT_TRUE(sameRect(result.qwt.back().stack.back(), zoomed_to(cursor)));
  EXPECT_TRUE(sameRect(result.splot.back().stack.back(), zoomed_to(event)));
}

// Accepted difference 3.
TEST(QwtInteraction, ApplicationFilterStaysInFront) {
  class TakesLeftPresses : public QObject {
  public:
    bool eventFilter(QObject* /*object*/, QEvent* event) override {
      return event->type() == QEvent::MouseButtonPress &&
             static_cast<QMouseEvent*>(event)->button() == Qt::LeftButton;
    }
  };
  const auto stack_sizes = [](auto& side) {
    TakesLeftPresses filter;
    side.canvas()->installEventFilter(&filter);
    std::vector<qsizetype> sizes;
    for (const Qt::MouseButton button : { Qt::LeftButton, Qt::MiddleButton, Qt::LeftButton }) {
      for (const Step& step :
           drag(button, Qt::NoModifier, { 100, 100 }, { 200, 150 }, { 300, 250 })) {
        side.play(step);
      }
      sizes.push_back(side.frame().stack.size());
    }
    return sizes;
  };
  Side<QwtJuggler> qwt({});
  EXPECT_EQ(stack_sizes(qwt), std::vector<qsizetype>({ 1, 1, 2 }));
  Side<SplotJuggler> splot({});
  EXPECT_EQ(stack_sizes(splot), std::vector<qsizetype>({ 1, 1, 1 }));
}

TEST(QwtInteraction, RandomInputWithPlotJugglerOverrides) {
  playRandom(true, 20261226);
}

TEST(QwtInteraction, RandomInputWithTheLibraryClasses) {
  playRandom(false, 20261227);
}

}  // namespace
}  // namespace splot

int main(int argc, char** argv) {
  // Never a window on the user's display, also when CMake runs this to list the tests.
  qputenv("QT_QPA_PLATFORM", "offscreen");
  const QApplication app(argc, argv);
  testing::InitGoogleTest(&argc, argv);
  return RUN_ALL_TESTS();
}
