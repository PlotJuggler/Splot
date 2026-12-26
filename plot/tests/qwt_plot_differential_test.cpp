// SPDX-License-Identifier: Apache-2.0
// splot::Plot against a QwtPlot 6.3.0 set up as in PlotJuggler: both are driven by the same calls
// and compared as widgets, in geometry and in pixels. Qwt is linked into tests only.
//
// Everything must be equal, once both have settled, except in these cases, which are counted and
// bounded:
// - The passes in between are not compared. A QwtPlot can need several replots or turns of the
// event
//   loop to settle, and shows the passes; Plot::replot() settles in the call. In rare plots, hardly
//   larger than their axes, a QwtPlot alternates between layouts without end: Splot must then show
//   one of them.
// - An empty canvas, in a plot smaller than its axes. The rectangles of both are empty, and nothing
//   can be seen of a difference in its maps.
// - Some settings have more than one settled layout, and the past decides. Splot must show one that
//   a QwtPlot settles in after other sizes.
// - A QwtScaleWidget can keep ticks laid out for a border it no longer has, beside the grid lines
// of
//   the same plot. Splot's are on the grid lines; drawn where Qwt has them, the picture is equal.
// - A title longer than its scale: Qwt breaks it between words and Splot does not. The titles here
//   are single words, which both keep in one line, so the geometry is compared, but not the
//   picture.

#include <gtest/gtest.h>
#include <qwt_scale_draw.h>
#include <qwt_scale_widget.h>
#include <qwt_text.h>

#include <QApplication>
#include <QDir>

#include <algorithm>
#include <cmath>
#include <functional>
#include <iostream>
#include <memory>
#include <sstream>

#include "qwt_reference_plot.h"
#include "qwt_test_support.h"
#include "splot/plot/plot.h"
#include "splot/plot/raster_canvas.h"
#include "vector_series.h"

namespace splot {
namespace {

constexpr auto X = PlotView::X_AXIS;
constexpr auto Y = PlotView::Y_AXIS;

int qwtAxis(PlotView::Axis axis) {
  return axis == X ? static_cast<int>(QwtPlot::xBottom) : static_cast<int>(QwtPlot::yLeft);
}

struct PlotSetup {
  TimeLabelFormat x_format = TimeLabelFormat::SECONDS;
  LayoutOptions options;
  int font_size = 10;
  int margin = 8;
};

class ReferenceScaleDraw : public QwtScaleDraw {
public:
  explicit ReferenceScaleDraw(TimeLabelFormat format) : format_(format) {
  }
  QwtText label(double value) const override {
    return referenceLabel(value, scaleDiv(), format_);
  }

private:
  TimeLabelFormat format_;
};

/// PlotJuggler's QwtPlotPimpl, as far as it touches layout and axes.
class ReferenceWidget : public QwtPlot {
public:
  explicit ReferenceWidget(const PlotSetup& setup)
    : reserve_(setup.options.reserve_x_label_overhang) {
    auto* canvas = new QwtPlotCanvas();
    canvas->setFrameStyle(setup.options.canvas_frame > 0 ? QFrame::Box | QFrame::Plain :
                                                           QFrame::NoFrame);
    canvas->setLineWidth(setup.options.canvas_frame);
    setCanvas(canvas);
    setAxisScaleDraw(yLeft, new ReferenceScaleDraw(TimeLabelFormat::SECONDS));
    setAxisScaleDraw(xBottom, new ReferenceScaleDraw(setup.x_format));
    if (setup.x_format != TimeLabelFormat::SECONDS) {
      setAxisScaleEngine(xBottom, new ReferenceTimeEngine(setup.x_format));
    }
    plotLayout()->setAlignCanvasToScales(setup.options.align_canvas_to_scales);
  }

  void updateLayout() override {
    QwtScaleWidget* x_axis = axisWidget(QwtPlot::xBottom);
    double start = 0.0;
    double end = 0.0;
    if (reserve_) {
      for (const double tick : x_axis->scaleDraw()->scaleDiv().ticks(QwtScaleDiv::MajorTick)) {
        const QRectF label = x_axis->scaleDraw()->labelRect(x_axis->font(), tick);
        start = std::max(start, -label.left());
        end = std::max(end, label.right());
      }
    }
    x_axis->setMinBorderDist(static_cast<int>(std::ceil(start)), static_cast<int>(std::ceil(end)));
    QwtPlot::updateLayout();
  }

private:
  bool reserve_;
};

ScaleMap convert(const QwtScaleMap& map) {
  ScaleMap result;
  result.setScaleInterval(map.s1(), map.s2());
  result.setPaintInterval(map.p1(), map.p2());
  return result;
}

struct Geometry {
  QRect canvas;
  QRect x_axis;
  QRect y_axis;
  ScaleMap x_map;
  ScaleMap y_map;
  ScaleMap x_ticks;  ///< In the axis widget.
  ScaleMap y_ticks;
};

bool sameMap(const ScaleMap& a, const ScaleMap& b) {
  return a.s1() == b.s1() && a.s2() == b.s2() && a.p1() == b.p1() && a.p2() == b.p2();
}

bool operator==(const Geometry& a, const Geometry& b) {
  return a.canvas == b.canvas && a.x_axis == b.x_axis && a.y_axis == b.y_axis &&
         sameMap(a.x_map, b.x_map) && sameMap(a.y_map, b.y_map);
}

std::ostream& operator<<(std::ostream& out, const QRect& r) {
  return out << "(" << r.x() << "," << r.y() << " " << r.width() << "x" << r.height() << ")";
}

std::ostream& operator<<(std::ostream& out, const ScaleMap& map) {
  return out << "[" << map.s1() << ", " << map.s2() << "] -> " << map.p1() << ".." << map.p2();
}

std::ostream& operator<<(std::ostream& out, const Geometry& g) {
  return out << "canvas " << g.canvas << " x axis " << g.x_axis << " y axis " << g.y_axis << " x "
             << g.x_map << " y " << g.y_map << " ticks x " << g.x_ticks.p1() << ".."
             << g.x_ticks.p2() << " y " << g.y_ticks.p1() << ".." << g.y_ticks.p2();
}

/// Both plots, driven by the same calls.
class Pair {
public:
  explicit Pair(const PlotSetup& setup) : qwt_(setup) {
    auto* canvas = qobject_cast<RasterCanvas*>(plot_.canvas());
    canvas->setFrameVisible(setup.options.canvas_frame > 0);
    plot_.setLayoutOptions(setup.options);
    plot_.setTimeFormat(X, setup.x_format);
    setMargin(setup.margin);
    setFontSize(X, setup.font_size);
    setFontSize(Y, setup.font_size);
    qwt_.resize(300, 200);
    plot_.resize(300, 200);
    setRange(X, 0.0, 1.0);
    setRange(Y, 0.0, 1.0);
    qwt_.show();
    plot_.show();
    replot();
    settle();
  }

  void resize(const QSize& size) {
    qwt_.resize(size);
    plot_.resize(size);
  }

  void setMargin(int margin) {
    qwt_.setContentsMargins(margin, margin, margin, margin);
    qwt_.updateLayout();
    plot_.setContentsMargins(margin, margin, margin, margin);
  }

  void setRange(PlotView::Axis axis, double v1, double v2, double step = 0.0) {
    qwt_.setAxisScale(qwtAxis(axis), v1, v2, step);
    plot_.setRange(axis, v1, v2, step);
  }

  void setFontSize(PlotView::Axis axis, int size) {
    QFont font = qwt_.axisWidget(qwtAxis(axis))->font();
    font.setPointSize(size);
    qwt_.setAxisFont(qwtAxis(axis), font);
    font = plot_.axisWidget(axis)->font();
    font.setPointSize(size);
    plot_.axisWidget(axis)->setFont(font);
  }

  void setVisible(PlotView::Axis axis, bool visible) {
    qwt_.setAxisVisible(qwtAxis(axis), visible);
    plot_.setAxisVisible(axis, visible);
  }

  void setTitle(PlotView::Axis axis, const QString& title) {
    qwt_.setAxisTitle(qwtAxis(axis), title);
    plot_.axisWidget(axis)->setTitle(title);
  }

  void setPalette(const QPalette& palette) {
    qwt_.setPalette(palette);
    plot_.setPalette(palette);
  }

  void replot() {
    qwt_.replot();
    plot_.replot();
  }

  /// Replots Qwt until it stops moving. False when it never does, but goes round a few layouts:
  /// then up to the one Splot chose, if that is among them. This is the rule of
  /// axis/tests/qwt_layout_differential_test.cpp.
  bool settle() {
    turn(plot_);
    drainQwt();
    int unchanged = 0;
    for (int i = 0; i < MAX_TURNS; ++i) {
      const Geometry before = expected();
      qwt_.replot();
      drainQwt();
      unchanged = before == expected() ? unchanged + 1 : 0;
      if (unchanged == 3) {  // not the first time: a border can change without moving anything
        const Geometry last = expected();
        turn(qwt_);
        if (last == expected()) {
          return true;
        }
        break;
      }
    }
    // The layouts it goes round depend on how replots and turns of the event loop take turns.
    for (int turns = 0; turns < 8; ++turns) {
      for (int i = 0; i < MAX_TURNS; ++i) {
        qwt_.replot();
        for (int j = 0; j < turns && !(actual() == expected()); ++j) {
          turn(qwt_);
        }
        if (actual() == expected()) {
          return false;
        }
      }
    }
    return false;
  }

  /// Whether a QwtPlot with the settings of the last step, but other sizes before it, settles where
  /// Splot did: some settings have more than one settled layout. See PlotLayout.
  bool matchesOtherPast() {
    const QSize size = qwt_.size();
    for (int i = 1; i <= 60; ++i) {
      qwt_.resize(size + QSize(7 * i % 31 * (i / 31 + 1), 5 * i % 23));
      qwt_.replot();
      qwt_.resize(size);
      settle();
      if (actual() == expected()) {
        return true;
      }
    }
    return false;
  }

  [[nodiscard]] Geometry expected() const {
    return { qwt_.canvas()->geometry(),
             qwt_.axisWidget(QwtPlot::xBottom)->geometry(),
             qwt_.axisWidget(QwtPlot::yLeft)->geometry(),
             convert(qwt_.canvasMap(QwtPlot::xBottom)),
             convert(qwt_.canvasMap(QwtPlot::yLeft)),
             convert(qwt_.axisWidget(QwtPlot::xBottom)->scaleDraw()->scaleMap()),
             convert(qwt_.axisWidget(QwtPlot::yLeft)->scaleDraw()->scaleMap()) };
  }

  [[nodiscard]] Geometry actual() const {
    return { plot_.canvas()->geometry(),
             plot_.axisWidget(X)->geometry(),
             plot_.axisWidget(Y)->geometry(),
             plot_.scaleMap(X),
             plot_.scaleMap(Y),
             plot_.axisWidget(X)->scaleMap(),
             plot_.axisWidget(Y)->scaleMap() };
  }

  ReferenceWidget& qwt() {
    return qwt_;
  }
  Plot& plot() {
    return plot_;
  }

private:
  static constexpr int MAX_TURNS = 50;

  static void turn(QWidget& widget) {
    QCoreApplication::sendPostedEvents(&widget, QEvent::LayoutRequest);
  }

  void drainQwt() {
    for (int i = 0; i < MAX_TURNS; ++i) {
      turn(qwt_);
    }
  }

  ReferenceWidget qwt_;
  Plot plot_;
};

QImage picture(QWidget* widget) {
  return widget->grab().toImage().convertToFormat(QImage::Format_ARGB32_Premultiplied);
}

struct Difference {
  int pixels = 0;
  int worst = 0;  ///< Of any channel, 255 for another size.
};

Difference difference(const QImage& a, const QImage& b) {
  if (a.size() != b.size()) {
    return { std::max(a.width() * a.height(), b.width() * b.height()), 255 };
  }
  Difference result;
  for (int y = 0; y < a.height(); ++y) {
    for (int x = 0; x < a.width(); ++x) {
      const QRgb p = a.pixel(x, y);
      const QRgb q = b.pixel(x, y);
      if (p != q) {
        ++result.pixels;
        result.worst =
            std::max({ result.worst, std::abs(qRed(p) - qRed(q)), std::abs(qGreen(p) - qGreen(q)),
                       std::abs(qBlue(p) - qBlue(q)), std::abs(qAlpha(p) - qAlpha(q)) });
      }
    }
  }
  return result;
}

/// Counts and judges the cases of one family.
class Tally {
public:
  explicit Tally(std::string family) : family_(std::move(family)) {
  }

  ~Tally() {
    std::cout << "[ COMPARED ] " << family_ << ": geometry equal in "
              << total_ - moved_ - other_past_ - no_canvas_ << " of " << total_;
    if (pictures_ > 0) {
      std::cout << ", " << pictures_ - painted_ << " of " << pictures_
                << " pictures equal, worst difference " << worst_;
    }
    if (long_titles_ > 0) {
      std::cout << " (without " << long_titles_ << " whose title does not fit)";
    }
    if (off_grid_ > 0) {
      std::cout << "; Qwt's ticks were beside its own grid in " << off_grid_ << ", by up to "
                << farthest_ << " pixels";
    }
    if (no_canvas_ > 0) {
      std::cout << "; other maps of an empty canvas in " << no_canvas_;
    }
    if (other_past_ > 0) {
      std::cout << "; as a QwtPlot with another past in " << other_past_;
    }
    std::cout << "; Qwt never settled in " << endless_ << "\n";
    EXPECT_EQ(moved_, 0) << family_;
    EXPECT_LE(no_canvas_, 6) << family_;
    EXPECT_LE(other_past_, 4) << family_;
    EXPECT_LE(off_grid_, 25) << family_;
    EXPECT_EQ(painted_, 0) << family_;
  }

  Tally(const Tally&) = delete;
  Tally& operator=(const Tally&) = delete;

  /// Settles both. False when their geometry differs.
  bool compareGeometry(Pair& pair) {
    ++total_;
    const bool settled = pair.settle();
    endless_ += settled ? 0 : 1;
    if (pair.actual() == pair.expected()) {
      return true;
    }
    if (pair.actual().canvas.isEmpty() && pair.expected().canvas.isEmpty()) {
      ++no_canvas_;
      return false;
    }
    if (pair.matchesOtherPast()) {
      ++other_past_;
      return false;
    }
    if (++moved_ <= 5) {
      std::cout.precision(17);
      std::cout << "[ DIFFERS  ] " << family_ << " case " << total_ << " plot "
                << (settled ? "" : "(endless) ") << pair.plot().width() << "x"
                << pair.plot().height() << "\n    qwt   " << pair.expected() << "\n    splot "
                << pair.actual() << "\n";
    }
    return false;
  }

  /// Whether the picture of this axis must be equal; counts the reason when not.
  bool comparable(Pair& pair, PlotView::Axis axis) {
    if (ticksOnlyRightInSplot(pair, axis)) {
      ++off_grid_;
      return false;
    }
    if (!titleFits(pair, axis)) {
      ++long_titles_;
      return false;
    }
    return true;
  }

  void compareAxes(Pair& pair) {
    for (const auto axis : { X, Y }) {
      QWidget* reference = pair.qwt().axisWidget(qwtAxis(axis));
      if (reference->isVisible() && !reference->size().isEmpty()) {
        AxisWidget* widget = pair.plot().axisWidget(axis);
        const ScaleMap own = widget->scaleMap();
        if (!comparable(pair, axis)) {
          if (!widget->title().isEmpty()) {
            continue;
          }
          // Only the place of the ticks is wrong: with Qwt's, the picture must be Qwt's.
          const Geometry qwt = pair.expected();
          const ScaleMap& qwt_ticks = axis == X ? qwt.x_ticks : qwt.y_ticks;
          farthest_ = std::max({ farthest_, std::abs(own.p1() - qwt_ticks.p1()),
                                 std::abs(own.p2() - qwt_ticks.p2()) });
          widget->setScaleMap(qwt_ticks);
        }
        comparePictures(picture(widget), picture(reference), axis == X ? "x" : "y");
        widget->setScaleMap(own);
      }
    }
  }

  void comparePictures(const QImage& splot, const QImage& qwt, const std::string& what) {
    ++pictures_;
    const Difference result = difference(splot, qwt);
    worst_ = std::max(worst_, result.worst);
    if (result.pixels > 0 && ++painted_ <= 5) {
      QString base =
          QString::fromStdString(family_ + "_" + std::to_string(total_) + "_" + what + "_dpr" +
                                 std::to_string(qRound(qApp->devicePixelRatio())));
      base.replace(QChar(' '), QChar('_'));
      const QDir folder(QStringLiteral(FAILED_IMAGE_DIR));
      folder.mkpath(QStringLiteral("."));
      splot.save(folder.filePath(base + QStringLiteral("_splot.png")));
      qwt.save(folder.filePath(base + QStringLiteral("_qwt.png")));
      std::cout << "[ DIFFERS  ] " << base.toStdString() << ": " << result.pixels
                << " pixels, worst " << result.worst << ", images in " FAILED_IMAGE_DIR "\n";
    }
  }

  /// A QwtScaleWidget can keep ticks laid out for its last border or font: they are not where the
  /// canvas map of the same plot puts the grid lines. Only true when Splot's own ticks are.
  static bool ticksOnlyRightInSplot(Pair& pair, PlotView::Axis axis) {
    const auto on_grid = [axis](const Geometry& g) {
      const ScaleMap& map = axis == X ? g.x_map : g.y_map;
      const ScaleMap& ticks = axis == X ? g.x_ticks : g.y_ticks;
      const int offset = axis == X ? g.canvas.x() - g.x_axis.x() : g.canvas.y() - g.y_axis.y();
      return ticks.p1() == map.p1() + offset && ticks.p2() == map.p2() + offset;
    };
    return on_grid(pair.actual()) && !on_grid(pair.expected());
  }

  static bool titleFits(Pair& pair, PlotView::Axis axis) {
    const QString title = pair.plot().axisWidget(axis)->title();
    const ScaleMap map = pair.plot().scaleMap(axis);
    const QFont font = pair.qwt().axisTitle(qwtAxis(axis)).font();
    const double length = axis == X ? map.p2() - map.p1() : map.p1() - map.p2();
    // Below 10 pixels the ticks have another length than the canvas, and Qwt's title that of the
    // canvas.
    return title.isEmpty() ||
           (length >= 10.0 && QFontMetricsF(font).horizontalAdvance(title) <= length);
  }

private:
  std::string family_;
  int long_titles_ = 0;
  int off_grid_ = 0;
  double farthest_ = 0.0;
  int total_ = 0;
  int moved_ = 0;
  int other_past_ = 0;
  int no_canvas_ = 0;
  int endless_ = 0;
  int pictures_ = 0;
  int painted_ = 0;
  int worst_ = 0;
};

// ---------------------------------------------------------------------------- random plots

QSize randomSize(Random& random) {
  if (random.chance(0.15)) {
    return { random.integer(1, 160), random.integer(1, 110) };
  }
  return { static_cast<int>(random.logUniform(100.0, 1600.0)),
           static_cast<int>(random.logUniform(80.0, 1000.0)) };
}

void setRandomRange(Random& random, Pair& pair, PlotView::Axis axis, TimeLabelFormat format) {
  double width = random.logUniform(1e-6, 1e9);
  double centre = random.uniform(-width, width);
  if (format != TimeLabelFormat::SECONDS || random.chance(0.25)) {  // epoch scale
    width = random.logUniform(1e-3, 1e7);
    centre = random.chance(0.2) ? 0.6 * width : random.uniform(1.5e9, 1.8e9);
  } else if (random.chance(0.3)) {
    centre = random.logUniform(1e-3, 1.7e9);
  }
  double low = centre - 0.5 * width;
  double high = centre + 0.5 * width;
  if (random.chance(0.1)) {
    std::swap(low, high);
  }
  // PlotJuggler passes the step of the ticks on display.
  const bool with_step = format == TimeLabelFormat::SECONDS && random.chance(0.1);
  pair.setRange(axis, low, high, with_step ? width / random.integer(2, 6) : 0.0);
}

QString randomTitle(Random& random) {
  const QStringList titles{ QString(), QStringLiteral("t"), QStringLiteral("Velocity"),
                            QStringLiteral("gyrojq") };
  return titles[random.integer(0, static_cast<int>(titles.size()) - 1)];
}

struct Family {
  const char* name;
  PlotSetup setup;
};

std::vector<Family> families() {
  PlotSetup aligned;
  PlotSetup xy;
  xy.options.reserve_x_label_overhang = false;
  PlotSetup utc;
  utc.x_format = TimeLabelFormat::UTC_CLOCK;
  PlotSetup local;
  local.x_format = TimeLabelFormat::LOCAL_CLOCK;
  PlotSetup unaligned;
  unaligned.options.align_canvas_to_scales = false;
  unaligned.margin = 0;
  PlotSetup preview = unaligned;
  preview.options.reserve_x_label_overhang = false;
  preview.options.canvas_frame = 0;
  return { { "time series", aligned },   { "XY plot", xy },
           { "UTC clock", utc },         { "local clock", local },
           { "not aligned", unaligned }, { "dialog preview", preview } };
}

/// One random change of everything but what makes the family.
void changeRandomly(Random& random, Pair& pair, const PlotSetup& setup) {
  if (random.chance(0.6)) {
    pair.resize(randomSize(random));
  }
  if (random.chance(0.2)) {
    pair.setFontSize(random.chance(0.5) ? X : Y, random.integer(6, 20));
  }
  if (random.chance(0.1)) {
    pair.setMargin(random.integer(0, 15));
  }
  if (random.chance(0.8)) {
    setRandomRange(random, pair, X, setup.x_format);
  }
  if (random.chance(0.8)) {
    setRandomRange(random, pair, Y, TimeLabelFormat::SECONDS);
  }
}

// ---------------------------------------------------------------------------- the comparisons

/// Geometry and axis pictures after every step of a long use of one pair.
void compareSteps(const std::string& name, const std::function<void(Random&, Pair&)>& extra) {
  std::uint64_t seed = 100;
  for (const Family& family : families()) {
    Random random(seed++);
    Tally tally(std::string(family.name) + name);
    Pair pair(family.setup);
    for (int i = 0; i < 150; ++i) {
      changeRandomly(random, pair, family.setup);
      extra(random, pair);
      pair.replot();
      if (tally.compareGeometry(pair)) {
        tally.compareAxes(pair);
      }
    }
  }
}

TEST(QwtPlotDifferential, Sequence) {
  compareSteps("", [](Random&, Pair&) {});
}

TEST(QwtPlotDifferential, Titles) {
  compareSteps(", titles", [](Random& random, Pair& pair) {
    if (random.chance(0.3)) {
      pair.setTitle(random.chance(0.5) ? X : Y, randomTitle(random));
    }
  });
}

TEST(QwtPlotDifferential, HiddenAxes) {
  compareSteps(", hidden axes", [](Random& random, Pair& pair) {
    if (random.chance(0.5)) {
      pair.setVisible(random.chance(0.5) ? X : Y, random.chance(0.5));
    }
  });
}

TEST(QwtPlotDifferential, NewPlots) {
  Tally tally("new plot per case");
  Random random(200);
  const std::vector<Family> all = families();
  for (int i = 0; i < 200; ++i) {
    PlotSetup setup = all[static_cast<std::size_t>(i) % all.size()].setup;
    setup.font_size = random.integer(6, 20);
    Pair pair(setup);
    pair.setTitle(X, randomTitle(random));
    pair.setTitle(Y, randomTitle(random));
    QPalette palette;
    palette.setColor(QPalette::Window, QColor(30, 30, 34));
    palette.setColor(QPalette::WindowText, QColor(200, 90, 40));
    palette.setColor(QPalette::Text, QColor(210, 220, 230));
    pair.setPalette(palette);
    changeRandomly(random, pair, setup);
    pair.replot();
    if (tally.compareGeometry(pair)) {
      tally.compareAxes(pair);
    }
  }
}

/// Both plots show a grid and a curve.
class Contents {
public:
  Contents(Random& random, Pair& pair, double x1, double x2) : pair_(pair) {
    grid_.x_minor = grid_.y_minor = true;
    grid_.major_pen = QPen(QColor(128, 128, 128), 0.0, Qt::DashLine);
    grid_.minor_pen = QPen(QColor(128, 128, 128), 0.0, Qt::DotLine);
    std::vector<QPointF> samples;
    double y = 0.0;
    const int count = random.integer(10, 3000);
    for (int i = 0; i <= count; ++i) {
      samples.emplace_back(x1 + (x2 - x1) * i / count, y += random.uniform(-0.1, 0.1));
    }
    curve_.antialiased = true;
    curve_.series = std::make_shared<VectorSeries>(samples);
    curve_.pen = QPen(QColor(31, 119, 180), random.uniform(1.0, 4.0));

    auto* grid = new QwtPlotGrid();
    grid->enableXMin(true);
    grid->enableYMin(true);
    grid->setMajorPen(grid_.major_pen);
    grid->setMinorPen(grid_.minor_pen);
    grid->attach(&pair.qwt());
    auto* curve = new JugglerCurve();
    curve->setPaintAttribute(QwtPlotCurve::ClipPolygons, true);
    curve->setPaintAttribute(QwtPlotCurve::FilterPointsAggressive, true);
    curve->setRenderHint(QwtPlotItem::RenderAntialiased, true);
    curve->setData(new SeriesView(curve_.series));
    curve->setPen(curve_.pen);
    curve->attach(&pair.qwt());

    const QColor background(250, 250, 240);
    pair.qwt().setCanvasBackground(background);
    qobject_cast<RasterCanvas*>(pair.plot().canvas())->setSceneSource([this, background] {
      const Plot& plot = pair_.plot();
      Scene scene;
      scene.contents = plot.canvas()->contentsRect();
      scene.font = plot.canvas()->font();
      scene.background = background;
      scene.x_map = plot.scaleMap(X);
      scene.y_map = plot.scaleMap(Y);
      scene.x_div = plot.division(X);
      scene.y_div = plot.division(Y);
      scene.items = { grid_, curve_ };
      return scene;
    });
  }

private:
  Pair& pair_;
  SceneGrid grid_;
  SceneCurve curve_;
};

TEST(QwtPlotDifferential, WholePlot) {
  Random random(300);
  for (const Family& family : families()) {
    Tally tally(std::string(family.name) + ", whole plot");
    for (int i = 0; i < 25; ++i) {
      Pair pair(family.setup);
      const double x1 = random.chance(0.5) ? 1.7e9 : 0.0;
      const double x2 = x1 + random.logUniform(0.01, 1e5);
      const Contents contents(random, pair, x1, x2);
      pair.setTitle(X, randomTitle(random));
      pair.resize({ random.integer(60, 900), random.integer(60, 600) });
      const double cut = 0.1 * (x2 - x1);
      pair.setRange(X, x1 + cut, x2 - cut);
      pair.setRange(Y, random.uniform(-3.0, -0.5), random.uniform(0.5, 3.0));
      pair.replot();
      if (tally.compareGeometry(pair) && tally.comparable(pair, X) && tally.comparable(pair, Y)) {
        tally.comparePictures(picture(&pair.plot()), picture(&pair.qwt()), "plot");
      }
    }
  }
}

/// Canvas of the reference that logs the replot.
class LoggingCanvas : public QFrame {
  Q_OBJECT

public:
  QStringList* log = nullptr;

public slots:
  void replot() {
    if (log != nullptr) {
      *log << QStringLiteral("canvas");
    }
  }

protected:
  void resizeEvent(QResizeEvent* /*event*/) override {
    if (log != nullptr) {
      *log << QStringLiteral("layout");
    }
  }
};

class HookedPlot : public Plot {
public:
  QStringList* log = nullptr;

protected:
  void beforeCanvasPaint() override {
    if (log != nullptr) {
      *log << QStringLiteral("series");
    }
  }
};

/// Learns the new divisions of a QwtPlot, as a curve does.
class LoggingItem : public QwtPlotItem {
public:
  explicit LoggingItem(QStringList* log) : log_(log) {
    setItemInterest(ScaleInterest, true);
  }
  void draw(QPainter*, const QwtScaleMap&, const QwtScaleMap&, const QRectF&) const override {
  }
  void updateScaleDiv(const QwtScaleDiv&, const QwtScaleDiv&) override {
    *log_ << QStringLiteral("series");
  }

private:
  QStringList* log_;
};

TEST(QwtPlotDifferential, ReplotOrder) {
  QStringList log;
  const auto notification = [&log](const char* axis, double y, double x) {
    log << QStringLiteral("%1: y %2 x %3").arg(QLatin1String(axis)).arg(y).arg(x);
  };

  QwtPlot qwt;
  auto* qwt_canvas = new LoggingCanvas;
  qwt.setCanvas(qwt_canvas);
  const auto change = [](auto& plot, const auto& set_range) {
    set_range(0.0, 1.0);
    plot.resize(400, 300);
    plot.show();
    plot.replot();
    QCoreApplication::processEvents();
    set_range(0.0, 1e6);  // wide labels: another canvas
  };
  change(qwt, [&qwt](double low, double high) {
    qwt.setAxisScale(QwtPlot::xBottom, low, high);
    qwt.setAxisScale(QwtPlot::yLeft, low, high);
  });
  const auto connect_qwt = [&](int axis, const char* name) {
    QObject::connect(qwt.axisWidget(axis), &QwtScaleWidget::scaleDivChanged, &qwt,
                     [&notification, &qwt, name] {
                       notification(name, qwt.axisScaleDiv(QwtPlot::yLeft).upperBound(),
                                    qwt.axisScaleDiv(QwtPlot::xBottom).upperBound());
                     });
  };
  connect_qwt(QwtPlot::xBottom, "X");
  connect_qwt(QwtPlot::yLeft, "Y");
  (new LoggingItem(&log))->attach(&qwt);
  qwt_canvas->log = &log;
  log.clear();
  qwt.replot();
  const QStringList qwt_log = log;
  std::cout << "[ ORDER    ] qwt:   " << qwt_log.join(QStringLiteral(" | ")).toStdString() << "\n";
  // A curve of a QwtPlot learns its window before the layout. PlotJuggler's hook, which this step
  // of a splot::Plot replaces, runs before the layout too, but nothing in it can depend on that:
  // a QwtPlot gives no geometry there that belongs to the new ranges.
  EXPECT_EQ(qwt_log, (QStringList{ QStringLiteral("Y: y 1e+06 x 1"),
                                   QStringLiteral("X: y 1e+06 x 1e+06"), QStringLiteral("series"),
                                   QStringLiteral("layout"), QStringLiteral("canvas") }));

  HookedPlot plot;
  auto* canvas = new LoggingCanvas;
  plot.setCanvas(canvas);
  log.clear();
  canvas->log = &log;
  change(plot, [&plot](double low, double high) {
    plot.setRange(X, low, high);
    plot.setRange(Y, low, high);
  });
  QObject::connect(&plot, &Plot::divisionChanged, &plot, [&](PlotView::Axis axis) {
    notification(axis == X ? "X" : "Y", plot.division(Y).upper, plot.division(X).upper);
  });
  plot.log = &log;
  log.clear();
  plot.replot();
  std::cout << "[ ORDER    ] splot: " << log.join(QStringLiteral(" | ")).toStdString() << "\n";
  EXPECT_EQ(log, (QStringList{ QStringLiteral("Y: y 1e+06 x 1"),
                               QStringLiteral("X: y 1e+06 x 1e+06"), QStringLiteral("layout"),
                               QStringLiteral("series"), QStringLiteral("canvas") }));
}

// The predicates of this file must reject a plot that is off by little.
TEST(QwtPlotDifferential, FaultsAreFound) {
  Pair pair({});
  pair.resize({ 500, 300 });
  pair.setRange(X, 0.0, 10.0);
  pair.setRange(Y, 0.0, 10.0);
  pair.replot();
  ASSERT_TRUE(pair.settle());
  ASSERT_TRUE(pair.actual() == pair.expected());
  const auto axis_difference = [&](PlotView::Axis axis) {
    return difference(picture(pair.plot().axisWidget(axis)),
                      picture(pair.qwt().axisWidget(qwtAxis(axis))))
        .pixels;
  };
  ASSERT_EQ(axis_difference(X), 0);

  const auto expect_found = [&](const char* fault, const std::function<void(Plot&)>& change) {
    Pair faulty({});
    faulty.resize({ 500, 300 });
    faulty.setRange(X, 0.0, 10.0);
    faulty.setRange(Y, 0.0, 10.0);
    change(faulty.plot());
    faulty.replot();
    const bool settled = faulty.settle();
    const bool same_geometry = settled && faulty.actual() == faulty.expected();
    const auto pixels = [&](PlotView::Axis axis) {
      return difference(picture(faulty.plot().axisWidget(axis)),
                        picture(faulty.qwt().axisWidget(qwtAxis(axis))))
          .pixels;
    };
    EXPECT_TRUE(!same_geometry || pixels(X) > 0 || pixels(Y) > 0) << fault;
  };
  expect_found("margin", [](Plot& plot) { plot.setContentsMargins(8, 8, 8, 9); });
  expect_found("range", [](Plot& plot) { plot.setRange(X, 0.0, 10.000001); });
  expect_found("title", [](Plot& plot) { plot.axisWidget(Y)->setTitle(QStringLiteral(".")); });
  expect_found("colour of the ticks", [](Plot& plot) {
    QPalette palette;
    palette.setColor(QPalette::WindowText, QColor(1, 0, 0));
    plot.axisWidget(X)->setPalette(palette);
  });
  // The same size, another text.
  expect_found("one label", [](Plot& plot) {
    plot.axisWidget(X)->setLabels([](double value, const ScaleDiv&) {
      return value == 6.0 ? QStringLiteral("9") : valueLabel(value);
    });
  });
  // One tick one pixel away.
  ScaleMap shifted;
  const double offset =
      pair.plot().canvas()->x() - pair.plot().axisWidget(X)->x();  // the maps are of the canvas
  const ScaleMap map = pair.plot().scaleMap(X);
  shifted.setScaleInterval(map.s1(), map.s2());
  shifted.setPaintInterval(map.p1() + offset + 1.0, map.p2() + offset + 1.0);
  pair.plot().axisWidget(X)->setScaleMap(shifted);
  EXPECT_GT(axis_difference(X), 0);
}

}  // namespace
}  // namespace splot

int main(int argc, char** argv) {
  // Never a window on the user's display, also when CMake runs this to list the tests.
  qputenv("QT_QPA_PLATFORM", "offscreen");
  const QApplication app(argc, argv);
  std::cout << "device pixel ratio " << app.devicePixelRatio() << "\n";
  testing::InitGoogleTest(&argc, argv);
  return RUN_ALL_TESTS();
}

#include "qwt_plot_differential_test.moc"
