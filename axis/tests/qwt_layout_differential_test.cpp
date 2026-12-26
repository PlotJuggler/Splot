// SPDX-License-Identifier: Apache-2.0
// Compares the layout with a QwtPlot 6.3.0 set up as PlotJuggler does. Qwt is linked into tests
// only.

#include <gtest/gtest.h>
#include <qwt_plot.h>
#include <qwt_plot_canvas.h>
#include <qwt_plot_layout.h>
#include <qwt_scale_draw.h>
#include <qwt_scale_map.h>
#include <qwt_scale_widget.h>
#include <qwt_text.h>

#include <QApplication>

#include <algorithm>
#include <cmath>
#include <functional>
#include <iostream>
#include <memory>
#include <sstream>

#include "qwt_test_support.h"
#include "splot/axis/linear_scale_engine.h"
#include "splot/axis/plot_layout.h"
#include "splot/axis/time_scale_engine.h"

namespace splot {
namespace {

// The defaults of QwtPlot; PlotJuggler does not change them.
constexpr int MAX_MAJOR = 8;
constexpr int MAX_MINOR = 5;
// PlotJuggler's contents margin around an aligned plot.
constexpr int CHART_PAD = 8;

struct PlotSetup {
  TimeLabelFormat x_format = TimeLabelFormat::SECONDS;
  bool reserve = true;  ///< PlotJuggler: off for an XY plot.
  bool align = true;    ///< PlotJuggler: off for a chart embedded in a plugin's dialog.
  int font_size = 10;
  int canvas_frame = 1;  ///< PlotJuggler: 0 in the dialog preview.
  /// How often a view change calls updateAxes(). PlotJuggler: 2 in its replot(), and one more
  /// before that when applyRectToAxes() set the view.
  int axis_updates = 2;
};

struct View {
  double x1 = 0.0;
  double x2 = 1.0;
  double y1 = 0.0;
  double y2 = 1.0;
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

/// PlotJuggler's QwtPlotPimpl, as far as it touches the layout.
class ReferencePlot : public QwtPlot {
public:
  explicit ReferencePlot(const PlotSetup& setup) : reserve_(setup.reserve) {
    auto* canvas = new QwtPlotCanvas();
    canvas->setFrameStyle(setup.canvas_frame > 0 ? QFrame::Box | QFrame::Plain : QFrame::NoFrame);
    canvas->setLineWidth(setup.canvas_frame);
    setCanvas(canvas);
    for (const int axis : { QwtPlot::yLeft, QwtPlot::yRight, QwtPlot::xBottom, QwtPlot::xTop }) {
      setAxisScaleDraw(axis, new ReferenceScaleDraw(TimeLabelFormat::SECONDS));
      QFont font = axisWidget(axis)->font();
      font.setPointSize(setup.font_size);
      setAxisFont(axis, font);
    }
    const int pad = setup.align ? CHART_PAD : 0;
    setContentsMargins(pad, pad, pad, pad);
    plotLayout()->setAlignCanvasToScales(setup.align);
    setXFormat(setup.x_format);
    setView({});
  }

  void setXFormat(TimeLabelFormat format) {
    setAxisScaleDraw(QwtPlot::xBottom, new ReferenceScaleDraw(format));
    if (format == TimeLabelFormat::SECONDS) {
      setAxisScaleEngine(QwtPlot::xBottom, new QwtLinearScaleEngine);
    } else {
      setAxisScaleEngine(QwtPlot::xBottom, new ReferenceTimeEngine(format));
    }
    axisScaleEngine(QwtPlot::xBottom)->setAttribute(QwtScaleEngine::Floating, true);
  }

  void setView(const View& view) {
    setAxisScale(QwtPlot::yLeft, view.y1, view.y2);
    setAxisScale(QwtPlot::xBottom, view.x1, view.x2);
  }

  void replot() override {
    updateAxes();
    QwtPlot::replot();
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

PlotGeometry geometryOf(const QwtPlot& plot) {
  const auto convert = [](const QwtScaleMap& map) {
    ScaleMap result;
    result.setScaleInterval(map.s1(), map.s2());
    result.setPaintInterval(map.p1(), map.p2());
    return result;
  };
  PlotGeometry result;
  result.canvas = plot.canvas()->geometry();
  result.x_axis = plot.axisWidget(QwtPlot::xBottom)->geometry();
  result.y_axis = plot.axisWidget(QwtPlot::yLeft)->geometry();
  result.x_map = convert(plot.canvasMap(QwtPlot::xBottom));
  result.y_map = convert(plot.canvasMap(QwtPlot::yLeft));
  return result;
}

/// For pixels.
bool near(double a, double b) {
  return std::abs(a - b) <= 1e-9 * std::max(std::abs(a), std::abs(b));
}

bool sameMap(const ScaleMap& a, const ScaleMap& b) {
  return a.s1() == b.s1() && a.s2() == b.s2() && near(a.p1(), b.p1()) && near(a.p2(), b.p2());
}

bool sameGeometry(const PlotGeometry& a, const PlotGeometry& b) {
  return a.canvas == b.canvas && a.x_axis == b.x_axis && a.y_axis == b.y_axis &&
         sameMap(a.x_map, b.x_map) && sameMap(a.y_map, b.y_map);
}

std::ostream& operator<<(std::ostream& out, const QRect& r) {
  return out << "(" << r.x() << "," << r.y() << " " << r.width() << "x" << r.height() << ")";
}

std::ostream& operator<<(std::ostream& out, const PlotGeometry& g) {
  return out << "canvas " << g.canvas << " x axis " << g.x_axis << " y axis " << g.y_axis
             << " x map " << g.x_map.p1() << ".." << g.x_map.p2() << " y map " << g.y_map.p1()
             << ".." << g.y_map.p2();
}

/// The two sides of the comparison, driven in the same way.
class Pair {
public:
  explicit Pair(const PlotSetup& setup) : setup_(setup), plot_(setup), font_(axisFont()) {
    configure(layout_);
    layout_.setRect(plot_.contentsRect());
    plot_.show();
    setView({});
    settle();
  }

  void resize(const QSize& size) {
    plot_.resize(size);
    layout_.setRect(plot_.contentsRect());
    layout_.update();
  }

  /// What the event loop does next: one pass of QwtPlot per turn, while it asks for more.
  void runEventLoop() {
    drainPlot();
    for (int i = 0; i < MAX_TURNS && layout_.update(); ++i) {
    }
  }

  /// Replots until the plot stops moving. False when it never does, but goes round a few layouts,
  /// in replots or in the event loop alone: then up to the one Splot chose, if that is among them.
  bool settle() {
    layout_.settle(REPLOT_AXIS_UPDATES);
    int unchanged = 0;
    for (int i = 0; i < MAX_TURNS; ++i) {
      const PlotGeometry before = expected();
      plot_.replot();
      drainPlot();
      unchanged = sameGeometry(before, expected()) ? unchanged + 1 : 0;
      if (unchanged == 3) {  // not the first time: a border can change without moving anything
        const PlotGeometry last = expected();
        turnPlot();
        if (sameGeometry(last, expected())) {
          return true;
        }
        break;
      }
    }
    for (int i = 0; i < MAX_TURNS && !sameGeometry(actual(), expected()); ++i) {
      plot_.replot();
      for (int turn = 0; turn < MAX_TURNS && !sameGeometry(actual(), expected()); ++turn) {
        turnPlot();
      }
    }
    return false;
  }

  void setView(const View& view) {
    view_ = view;
    plot_.setView(view);
    for (int i = REPLOT_AXIS_UPDATES; i < setup_.axis_updates; ++i) {
      plot_.updateAxes();
    }
    plot_.replot();
    one_update_ = layout_;
    setAxes(one_update_);
    for (int i = 0; i < setup_.axis_updates; ++i) {
      setAxes(layout_);
    }
    layout_.update();
  }

  /// PlotLayout's promise, to be asked when settled.
  [[nodiscard]] bool sameAxesChangeNothing() const {
    PlotLayout layout = layout_;
    setAxes(layout);
    layout.settle(REPLOT_AXIS_UPDATES);
    return sameGeometry(layout.geometry(), layout_.geometry());
  }

  /// Whether one setAxes() for the last view settles where the plot's number of them does.
  [[nodiscard]] bool sameWithOneUpdate() const {
    PlotLayout layout = one_update_;
    layout.settle(1);
    return sameGeometry(layout.geometry(), layout_.geometry());
  }

  void setXFormat(TimeLabelFormat format) {
    setup_.x_format = format;
    plot_.setXFormat(format);
    setView(view_);
  }

  [[nodiscard]] PlotGeometry expected() const {
    return geometryOf(plot_);
  }

  [[nodiscard]] PlotGeometry actual() const {
    return layout_.geometry();
  }

  /// The same view in a layout without a past.
  [[nodiscard]] PlotGeometry actualFromScratch() const {
    PlotLayout layout;
    configure(layout);
    layout.setRect(plot_.contentsRect());
    setAxes(layout);
    layout.settle(REPLOT_AXIS_UPDATES);
    return layout.geometry();
  }

  [[nodiscard]] std::string describe() const {
    std::ostringstream out;
    out.precision(17);
    out << "font " << setup_.font_size << " format " << static_cast<int>(setup_.x_format)
        << " reserve " << setup_.reserve << " align " << setup_.align << " plot " << plot_.width()
        << "x" << plot_.height() << " x [" << view_.x1 << ", " << view_.x2 << "] y [" << view_.y1
        << ", " << view_.y2 << "]\n    qwt   " << expected() << "\n    splot " << actual();
    return out.str();
  }

private:
  static constexpr int MAX_TURNS = 50;
  static constexpr int REPLOT_AXIS_UPDATES = 2;  ///< In ReferencePlot::replot().

  void turnPlot() {
    QCoreApplication::sendPostedEvents(&plot_, QEvent::LayoutRequest);
  }

  void drainPlot() {
    for (int i = 0; i < MAX_TURNS; ++i) {
      turnPlot();
    }
  }

  [[nodiscard]] QFont axisFont() const {
    return plot_.axisWidget(QwtPlot::xBottom)->font();
  }

  void configure(PlotLayout& layout) const {
    LayoutOptions options;
    options.align_canvas_to_scales = setup_.align;
    options.reserve_x_label_overhang = setup_.reserve;
    options.canvas_frame = plot_.canvas()->contentsMargins().left();
    layout.setOptions(options);
  }

  void setAxes(PlotLayout& layout) const {
    const ScaleDiv x_div =
        setup_.x_format == TimeLabelFormat::SECONDS ?
            LinearScaleEngine().divideScale(view_.x1, view_.x2, MAX_MAJOR, MAX_MINOR) :
            TimeScaleEngine(setup_.x_format).divideScale(view_.x1, view_.x2, MAX_MAJOR, MAX_MINOR);
    const ScaleDiv y_div =
        LinearScaleEngine().divideScale(view_.y1, view_.y2, MAX_MAJOR, MAX_MINOR);
    const auto x_label = [&](double value) {
      return setup_.x_format == TimeLabelFormat::SECONDS ?
                 valueLabel(value) :
                 timeTickLabel(value, x_div, setup_.x_format);
    };
    layout.setAxes(measureAxis(AxisSide::BOTTOM, x_div, font_, x_label),
                   measureAxis(AxisSide::LEFT, y_div, font_, valueLabel));
  }

  PlotSetup setup_;
  View view_;
  ReferencePlot plot_;
  LabelFont font_;
  PlotLayout layout_;
  PlotLayout one_update_;
};

/// Counts the cases of one family. The first ones that differ are printed. The test fails when more
/// than `accepted` differ before both sides are settled, or any one after that.
class Tally {
public:
  explicit Tally(std::string family, int accepted = 0)
    : family_(std::move(family)), accepted_(accepted) {
  }

  ~Tally() {
    std::cout << "[ PARITY   ] " << family_ << ": " << total_ - failed_ << " of " << total_
              << " cases match (" << failed_settled_
              << " differ settled); Qwt moved in the event loop in " << unsettled_
              << ", in later replots in " << replot_moved_ << ", without end in " << endless_
              << "; the past matters in " << history_ << ", the number of axis updates in "
              << updates_matter_ << "\n";
    EXPECT_LE(failed_, accepted_) << family_;
    EXPECT_EQ(failed_settled_, 0) << family_;
  }

  Tally(const Tally&) = delete;
  Tally& operator=(const Tally&) = delete;

  /// Compares right after replot(), after the event loop, and when both sides have settled.
  void add(Pair& pair) {
    ++total_;
    bool same = check(pair, "after replot()");
    const PlotGeometry first = pair.expected();
    pair.runEventLoop();
    same = check(pair, "after the event loop") && same;
    const PlotGeometry second = pair.expected();
    endless_ += pair.settle() ? 0 : 1;
    if (!check(pair, "settled")) {
      same = false;
      ++failed_settled_;
    }
    EXPECT_TRUE(pair.sameAxesChangeNothing()) << pair.describe();
    updates_matter_ += pair.sameWithOneUpdate() ? 0 : 1;
    replot_moved_ += sameGeometry(second, pair.expected()) ? 0 : 1;
    failed_ += same ? 0 : 1;
    unsettled_ += sameGeometry(first, second) ? 0 : 1;
    history_ += sameGeometry(pair.actual(), pair.actualFromScratch()) ? 0 : 1;
  }

private:
  bool check(const Pair& pair, const char* when) const {
    const bool same = sameGeometry(pair.actual(), pair.expected());
    if (!same && failed_ < 10) {
      std::cout << "[ DIFFERS  ] " << family_ << " case " << total_ << ", " << when << ": "
                << pair.describe() << "\n";
    }
    return same;
  }

  std::string family_;
  int accepted_;
  int total_ = 0;
  int failed_ = 0;
  int failed_settled_ = 0;
  int unsettled_ = 0;       ///< Qwt moved something in the event loop after replot().
  int replot_moved_ = 0;    ///< Qwt moved something in a later replot() of the same view.
  int endless_ = 0;         ///< Qwt alternates between layouts.
  int history_ = 0;         ///< A layout without a past differs.
  int updates_matter_ = 0;  ///< See Pair::sameWithOneUpdate().
};

QSize randomSize(Random& random) {
  if (random.chance(0.15)) {
    return { random.integer(60, 200), random.integer(40, 150) };
  }
  return { static_cast<int>(random.logUniform(60.0, 2500.0)),
           static_cast<int>(random.logUniform(40.0, 1500.0)) };
}

/// Any magnitude, either sign, tiny windows far from zero.
void randomInterval(Random& random, double& low, double& high) {
  const double width = random.logUniform(1e-6, 1e9);
  double centre = random.uniform(-width, width);
  if (random.chance(0.4)) {
    centre = random.logUniform(1e-3, 1.7e9) * (random.chance(0.5) ? 1.0 : -1.0);
  }
  low = centre - 0.5 * width;
  high = centre + 0.5 * width;
  if (random.chance(0.2)) {
    low = std::floor(low);
    high = std::ceil(high);
  }
}

View randomView(Random& random, TimeLabelFormat x_format) {
  View view;
  randomInterval(random, view.y1, view.y2);
  if (x_format == TimeLabelFormat::SECONDS && random.chance(0.6)) {
    randomInterval(random, view.x1, view.x2);
  } else {
    const double start = random.chance(0.3) ? 0.0 : random.uniform(1.5e9, 1.8e9);
    const double width = random.logUniform(1e-3, 1e7);
    view.x1 = start + width * random.uniform(0.0, 1.0);
    view.x2 = view.x1 + width;
  }
  return view;
}

using SizeSource = std::function<QSize(Random&)>;
using ViewSource = std::function<View(Random&, TimeLabelFormat)>;

void compareSequence(const std::string& name, PlotSetup setup, std::uint64_t seed,
                     const ViewSource& next_view = randomView,
                     const SizeSource& next_size = randomSize) {
  for (const int font_size : { 7, 10, 16 }) {
    setup.font_size = font_size;
    Random random(seed + static_cast<std::uint64_t>(font_size));
    Tally tally(name + ", font " + std::to_string(font_size));
    Pair pair(setup);
    for (int i = 0; i < 250; ++i) {
      if (random.chance(0.7)) {
        pair.resize(next_size(random));
        if (random.chance(0.5)) {
          pair.runEventLoop();
        }
      }
      pair.setView(next_view(random, setup.x_format));
      tally.add(pair);
    }
  }
}

TEST(QwtLayoutDifferential, ScaleMap) {
  Random random(800);
  for (int i = 0; i < 1000; ++i) {
    double s1 = 0.0;
    double s2 = 0.0;
    randomInterval(random, s1, s2);
    const double p1 = random.uniform(-100.0, 100.0);
    const double p2 = random.uniform(-2500.0, 2500.0);
    ScaleMap map;
    map.setScaleInterval(s1, s2);
    map.setPaintInterval(p1, p2);
    QwtScaleMap reference;
    reference.setScaleInterval(s1, s2);
    reference.setPaintInterval(p1, p2);
    const double value = random.uniform(s1, s2);
    const double pixel = random.uniform(p1, p2);
    EXPECT_EQ(map.transform(value), reference.transform(value));
    EXPECT_EQ(map.invTransform(pixel), reference.invTransform(pixel));
  }
}

TEST(QwtLayoutDifferential, AxisMetrics) {
  Random random(900);
  for (int i = 0; i < 500; ++i) {
    double low = 0.0;
    double high = 0.0;
    randomInterval(random, low, high);
    const bool left = random.chance(0.5);
    QwtScaleWidget reference(left ? QwtScaleDraw::LeftScale : QwtScaleDraw::BottomScale);
    QFont font = reference.font();
    font.setPointSize(random.integer(6, 24));
    reference.setFont(font);
    reference.setMargin(2);  // as QwtPlot does
    reference.setScaleDraw(new ReferenceScaleDraw(TimeLabelFormat::SECONDS));
    reference.setScaleDiv(QwtLinearScaleEngine().divideScale(low, high, MAX_MAJOR, MAX_MINOR));
    const AxisSide side = left ? AxisSide::LEFT : AxisSide::BOTTOM;
    const AxisMetrics axis =
        measureAxis(side, LinearScaleEngine().divideScale(low, high, MAX_MAJOR, MAX_MINOR),
                    LabelFont(font), valueLabel);
    EXPECT_EQ(axis.thickness, reference.dimForLength(1000, font));
    const QwtScaleDraw& draw = *reference.scaleDraw();
    for (std::size_t tick = 0; tick < axis.div.major.size(); ++tick) {
      const double value = axis.div.major[tick];
      const QRectF rect = labelRect(side, draw.scaleMap().transform(value), axis.label_sizes[tick]);
      EXPECT_EQ(rect, draw.labelRect(font, value)) << value;
    }
  }
}

TEST(QwtLayoutDifferential, EmptyLabels) {
  /// No label for every other tick, or for all.
  struct SparseScaleDraw : QwtScaleDraw {
    [[nodiscard]] static QString text(double value, int keep) {
      return static_cast<int>(std::lround(value)) % keep == 0 ? referenceValueLabel(value) :
                                                                QString();
    }
    QwtText label(double value) const override {
      return text(value, keep);
    }
    int keep = 1;
  };
  for (const bool left : { true, false }) {
    for (const int keep : { 2, 1000 }) {
      auto* draw = new SparseScaleDraw;
      draw->keep = keep;
      QwtScaleWidget reference(left ? QwtScaleDraw::LeftScale : QwtScaleDraw::BottomScale);
      reference.setMargin(2);
      reference.setScaleDraw(draw);
      reference.setScaleDiv(QwtLinearScaleEngine().divideScale(1.0, 9.0, MAX_MAJOR, MAX_MINOR));
      const AxisSide side = left ? AxisSide::LEFT : AxisSide::BOTTOM;
      const AxisMetrics axis =
          measureAxis(side, LinearScaleEngine().divideScale(1.0, 9.0, MAX_MAJOR, MAX_MINOR),
                      LabelFont(reference.font()),
                      [keep](double value) { return SparseScaleDraw::text(value, keep); });
      EXPECT_EQ(axis.thickness, reference.dimForLength(1000, reference.font()));
      ASSERT_EQ(axis.div.major.size(), 9U);
      for (std::size_t tick = 0; tick < axis.div.major.size(); ++tick) {
        const double value = axis.div.major[tick];
        EXPECT_EQ(labelRect(side, draw->scaleMap().transform(value), axis.label_sizes[tick]),
                  draw->labelRect(reference.font(), value))
            << value;
      }
    }
  }
}

TEST(QwtLayoutDifferential, LinearX) {
  compareSequence("linear X, border reserved", {}, 100);
}

TEST(QwtLayoutDifferential, XYPlot) {
  PlotSetup setup;
  setup.reserve = false;
  compareSequence("linear X, no border (XY plot)", setup, 200);
}

TEST(QwtLayoutDifferential, ClockX) {
  PlotSetup setup;
  setup.x_format = TimeLabelFormat::UTC_CLOCK;
  compareSequence("clock-time X, border reserved", setup, 300);
}

TEST(QwtLayoutDifferential, CanvasNotAligned) {
  PlotSetup setup;
  setup.align = false;
  compareSequence("canvas not aligned", setup, 400);
}

// PlotJuggler's applyRectToAxes() and then replot().
TEST(QwtLayoutDifferential, ThreeAxisUpdates) {
  PlotSetup setup;
  setup.axis_updates = 3;
  compareSequence("linear X, 3 axis updates", setup, 1000);
  setup.reserve = false;
  compareSequence("XY plot, 3 axis updates", setup, 1100);
  setup.reserve = true;
  setup.x_format = TimeLabelFormat::UTC_CLOCK;
  compareSequence("clock-time X, 3 axis updates", setup, 1200);
}

PlotSetup dialogPreview() {
  PlotSetup setup;
  setup.align = false;
  setup.reserve = false;
  setup.canvas_frame = 0;
  return setup;
}

TEST(QwtLayoutDifferential, DialogPreview) {
  compareSequence("dialog preview", dialogPreview(), 1300);
}

View invertedView(Random& random, TimeLabelFormat format) {
  View view = randomView(random, format);
  const int which = random.integer(1, 3);
  if ((which & 1) != 0) {
    std::swap(view.x1, view.x2);
  }
  if ((which & 2) != 0) {
    std::swap(view.y1, view.y2);
  }
  return view;
}

TEST(QwtLayoutDifferential, InvertedAxes) {
  PlotSetup setup;
  compareSequence("inverted axes", setup, 1400, invertedView);
  setup.x_format = TimeLabelFormat::UTC_CLOCK;
  compareSequence("inverted axes, clock-time X", setup, 1500, invertedView);
  compareSequence("inverted axes, dialog preview", dialogPreview(), 1600, invertedView);
}

/// X, Y or both without ticks. A clock-time X has none inside one millisecond.
View tickLessView(Random& random, TimeLabelFormat format) {
  View view = randomView(random, format);
  const int which = random.integer(1, 3);
  if ((which & 1) != 0) {
    view.x2 = view.x1;
    if (format != TimeLabelFormat::SECONDS) {
      view.x1 = std::floor(view.x1) + 0.5001;
      view.x2 = view.x1 + 0.0005;
    }
  }
  if ((which & 2) != 0) {
    view.y2 = view.y1;
  }
  return view;
}

TEST(QwtLayoutDifferential, AxisWithoutTicks) {
  PlotSetup setup;
  compareSequence("axis without ticks", setup, 1700, tickLessView);
  setup.x_format = TimeLabelFormat::UTC_CLOCK;
  compareSequence("axis without ticks, clock-time X", setup, 1800, tickLessView);
  compareSequence("axis without ticks, dialog preview", dialogPreview(), 1900, tickLessView);
}

// Below the size of the axes themselves.
TEST(QwtLayoutDifferential, TinyPlots) {
  const SizeSource tiny = [](Random& random) {
    return QSize(random.integer(1, 120), random.integer(1, 70));
  };
  const ViewSource any = [](Random& random, TimeLabelFormat format) {
    return random.chance(0.3) ? tickLessView(random, format) : randomView(random, format);
  };
  PlotSetup setup;
  setup.align = false;
  compareSequence("tiny, canvas not aligned", setup, 2000, any, tiny);
  compareSequence("tiny, dialog preview", dialogPreview(), 2100, any, tiny);
  compareSequence("tiny, aligned", {}, 2200, any, tiny);
}

// Each case in a plot and a layout made for it.
TEST(QwtLayoutDifferential, NewPlots) {
  Random random(500);
  Tally tally("new plot per case");
  for (int i = 0; i < 400; ++i) {
    PlotSetup setup;
    setup.font_size = random.integer(6, 20);
    setup.reserve = random.chance(0.6);
    setup.x_format = random.chance(0.5) ? TimeLabelFormat::UTC_CLOCK : TimeLabelFormat::SECONDS;
    Pair pair(setup);
    pair.resize(randomSize(random));
    pair.setView(randomView(random, setup.x_format));
    tally.add(pair);
  }
}

// PlotJuggler's date-time toggle, on a plot in use and not below its minimum size. A known
// difference before both sides are settled, seen in plots up to 164 pixels wide: Qwt gets a new
// scale draw, which is 100 pixels long, and first lays out the old ticks with the new labels at
// that length. Splot goes from the old geometry to the new axis directly.
TEST(QwtLayoutDifferential, SwitchTimeFormat) {
  constexpr int CASES = 300;
  Random random(600);
  Tally tally("switch between seconds and clock time", 6);
  Pair pair({});
  bool clock = false;
  for (int i = 0; i < CASES; ++i) {
    pair.resize(randomSize(random).expandedTo(QSize(100, 100)));
    pair.setView(randomView(random, TimeLabelFormat::UTC_CLOCK));
    clock = !clock;
    pair.setXFormat(clock ? TimeLabelFormat::UTC_CLOCK : TimeLabelFormat::SECONDS);
    tally.add(pair);
  }
}

TEST(QwtLayoutDifferential, ScrollingTimeAxis) {
  for (const bool reserve : { true, false }) {
    for (const TimeLabelFormat format : { TimeLabelFormat::UTC_CLOCK, TimeLabelFormat::SECONDS }) {
      PlotSetup setup;
      setup.x_format = format;
      setup.reserve = reserve;
      Tally tally(std::string("scrolling, ") +
                  (format == TimeLabelFormat::SECONDS ? "seconds" : "clock") +
                  (reserve ? ", border reserved" : ", no border"));
      Pair pair(setup);
      pair.resize({ 640, 300 });
      int canvas_changes = 0;
      QRect canvas;
      for (int i = 0; i < 200; ++i) {
        const double x = 1.7e9 + 0.37 * i;  // the ticks are 5 s apart
        pair.setView({ x, x + 30.0, -1.0, 1.0 });
        tally.add(pair);
        canvas_changes += i > 0 && pair.actual().canvas != canvas ? 1 : 0;
        canvas = pair.actual().canvas;
      }
      std::cout << "[ SCROLL   ] the canvas changed " << canvas_changes << " times in 200 steps\n";
      if (reserve) {
        EXPECT_EQ(canvas_changes, 0);
      }
    }
  }
}

// In a few trips Qwt settles in another layout than the first time, and a PlotLayout with the same
// past follows it at every step. A new PlotLayout is what a new QwtPlot is.
TEST(QwtLayoutDifferential, ResizeRoundTrip) {
  Random random(700);
  Tally tally("resize round trip");
  Tally new_tally("resize round trip, both new");
  int returns = 0;
  constexpr int TRIPS = 200;
  for (int i = 0; i < TRIPS; ++i) {
    PlotSetup setup;
    setup.reserve = random.chance(0.5);
    setup.x_format = random.chance(0.5) ? TimeLabelFormat::UTC_CLOCK : TimeLabelFormat::SECONDS;
    Pair pair(setup);
    const View view = randomView(random, setup.x_format);
    const QSize size(random.integer(200, 1200), random.integer(150, 800));
    const auto show = [&](const QSize& next) {
      pair.resize(next);
      pair.setView(view);
      tally.add(pair);
      Pair new_pair(setup);
      new_pair.resize(next);
      new_pair.setView(view);
      new_tally.add(new_pair);
    };
    show(size);
    const PlotGeometry first = pair.expected();
    show(size * 1.7);
    show(size * 0.6);
    show(size);
    returns += sameGeometry(pair.expected(), first) ? 1 : 0;
  }
  std::cout << "[ RETURN   ] Qwt returns to the first geometry in " << returns << " of " << TRIPS
            << " trips\n";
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
