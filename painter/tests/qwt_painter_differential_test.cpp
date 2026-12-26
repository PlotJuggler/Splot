// SPDX-License-Identifier: Apache-2.0
// paintScene() against Qwt 6.3.0 set up as in PlotJuggler, on random plots. Each plot is compared
// twice:
//
// 1. EXACT: every pixel must be equal, or within Limits::exact_worst. Qwt draws the plot from an
//    equivalent description, made by equivalent(), that keeps out of the comparison the things
//    listed below, in which Qwt overdraws or depends on the border of the canvas.
// 2. PLAIN: Qwt draws the plot as it is. No ink of one image may be further than STRAY_DISTANCE
//    from ink of the other, and the share of ink pixels that visibly differ has a limit per
//    family. This rule is coarse: a small marker is less than the limit of some families.
//
// ACCEPTED DIFFERENCES to the plain canvas:
// - Steps: Qwt does not reduce them, and strokes a polyline in pieces of 6 segments that blend
//   twice where they meet. Splot has fewer pieces. Equivalent: Lines through the corners, which
//   Qwt reduces as Splot does.
// - Dots, symbols: Qwt paints samples of one pixel on top of each other, which darkens their
//   antialiased edges. Equivalent: one sample per pixel.
// - Translucent Dots, Sticks and symbols: for the same reason their opacity adds up in Qwt. Splot
//   draws the samples of one pixel once (Sticks: neighbour samples on one pixel line). Five
//   samples of alpha 90 are 89% opaque in Qwt and 35% in Splot: OverlapsOfTranslucentCurves.
// - Dashed curves: Qwt starts the dashes anew every 6 segments and where the curve enters the
//   canvas; Splot starts them once, at the first visible point. The dashes are elsewhere, so
//   PLAIN is only reported. Equivalent: a wider canvas, one piece, and a dash offset that puts
//   the start of the pattern at the first visible point.
// - Diamond, triangles, Hexagon, Star: Splot draws them from their geometry, not as Qwt does. The
//   corners are up to a pixel elsewhere, the hexagon is always a regular one, and Qwt cuts the
//   tips off at the border of the pixmap it caches when the pen is wide. EXACT is only reported.
// - Beyond the int range PlotJuggler lets Qwt draw steps, sticks and dots unrounded: sticks become
//   one or two pixels wide by chance. It takes the baseline for an X value too, so this can be a
//   stick curve with no far sample. Equivalent: rounded, with far samples moved nearer.
#include <QApplication>
#include <QDir>

#include <gtest/gtest.h>

#include <iomanip>
#include <iostream>
#include <numeric>
#include <set>
#include <string>
#include <string_view>

#include "qwt_reference_plot.h"
#include "qwt_test_support.h"
#include "splot/painter/scene_painter.h"
#include "vector_series.h"

namespace splot {
namespace {

using Style = SceneCurve::Style;
using Samples = std::vector<QPointF>;

constexpr int CASES = 40;
constexpr int STRAY_DISTANCE = 3;  ///< In pixels: the cap of the widest pen reaches 2.1.
constexpr int VISIBLE = 32;  ///< Of 255: a smaller difference of a channel is not counted in PLAIN.

struct Difference {
  int worst = 0;    ///< Of any channel of any pixel.
  int visible = 0;  ///< Pixels that differ by more than VISIBLE.
  int ink = 0;      ///< Pixels that one of the images has painted.
  int stray = 0;    ///< Ink with no ink of the other image within STRAY_DISTANCE.

  double share() const {
    return ink > 0 ? static_cast<double>(visible) / ink : 0.0;
  }
};

int channelDifference(QRgb a, QRgb b) {
  return std::max({ std::abs(qRed(a) - qRed(b)), std::abs(qGreen(a) - qGreen(b)),
                    std::abs(qBlue(a) - qBlue(b)) });
}

Difference compare(const Scene& scene, const QImage& a, const QImage& b) {
  Difference result;
  const QRect rect = scene.contents.toRect();
  // Near the border the ink of the other image may be just off the canvas.
  const QRect inner =
      rect.adjusted(STRAY_DISTANCE, STRAY_DISTANCE, -STRAY_DISTANCE, -STRAY_DISTANCE);
  const QRgb background = scene.background.rgb();
  const auto has_ink = [&](const QImage& image, int x, int y) {
    return channelDifference(image.pixel(x, y), background) > VISIBLE;
  };
  const auto is_stray = [&](const QImage& image, const QImage& other, int x, int y) {
    if (!inner.contains(x, y) || !has_ink(image, x, y)) {
      return false;
    }
    for (int near_y = std::max(rect.top(), y - STRAY_DISTANCE);
         near_y <= std::min(rect.bottom(), y + STRAY_DISTANCE); ++near_y) {
      for (int near_x = std::max(rect.left(), x - STRAY_DISTANCE);
           near_x <= std::min(rect.right(), x + STRAY_DISTANCE); ++near_x) {
        if (other.pixel(near_x, near_y) != background) {
          return false;
        }
      }
    }
    return true;
  };
  for (int y = rect.top(); y <= rect.bottom(); ++y) {
    for (int x = rect.left(); x <= rect.right(); ++x) {
      const int difference = channelDifference(a.pixel(x, y), b.pixel(x, y));
      result.worst = std::max(result.worst, difference);
      result.visible += difference > VISIBLE ? 1 : 0;
      result.ink += a.pixel(x, y) != background || b.pixel(x, y) != background ? 1 : 0;
      result.stray += difference > 0 && (is_stray(a, b, x, y) || is_stray(b, a, x, y)) ? 1 : 0;
    }
  }
  return result;
}

QPointF toCanvas(const Scene& scene, const QPointF& sample) {
  return { scene.x_map.transform(sample.x()), scene.y_map.transform(sample.y()) };
}

bool isFinite(const QPointF& point) {
  return std::isfinite(point.x()) && std::isfinite(point.y());
}

/// One sample per pixel of the canvas. Qwt tests the position of antialiased or translucent Dots
/// before rounding it.
Samples onePerPixel(const Scene& scene, const Samples& samples, bool test_before_rounding) {
  Samples result;
  std::set<std::pair<int, int>> pixels;
  for (const QPointF& sample : samples) {
    const QPointF position = toCanvas(scene, sample);
    if (!isFinite(position) || !scene.contents.adjusted(-1, -1, 1, 1).contains(position)) {
      continue;
    }
    const QPoint pixel(qRound(position.x()), qRound(position.y()));
    if ((test_before_rounding ? scene.contents.contains(position) :
                                scene.contents.toRect().contains(pixel)) &&
        pixels.emplace(pixel.x(), pixel.y()).second) {
      result.push_back(sample);
    }
  }
  return result;
}

Samples stepCorners(const SceneCurve& curve, const Samples& samples) {
  const bool rise_first = (curve.orientation == Qt::Vertical) != curve.steps_inverted;
  Samples result;
  for (std::size_t i = 0; i < samples.size(); ++i) {
    if (i > 0 && isFinite(samples[i - 1]) && isFinite(samples[i])) {
      result.push_back(rise_first ? QPointF(samples[i - 1].x(), samples[i].y()) :
                                    QPointF(samples[i].x(), samples[i - 1].y()));
    }
    result.push_back(samples[i]);
  }
  return result;
}

/// The value, or one that is a million pixels off the canvas if it is further away.
double keepInReach(const ScaleMap& map, double value) {
  const double low = std::min(map.p1(), map.p2()) - 1e6;
  const double high = std::max(map.p1(), map.p2()) + 1e6 + 1.0;
  const double pixel = map.transform(value);
  return pixel < low || pixel > high ? map.invTransform(std::clamp(pixel, low, high)) : value;
}

/// For horizontal and vertical lines only: a slope would change.
Samples cutToReach(const Scene& scene, Samples samples) {
  for (QPointF& sample : samples) {
    if (isFinite(sample)) {
      sample = { keepInReach(scene.x_map, sample.x()), keepInReach(scene.y_map, sample.y()) };
    }
  }
  return samples;
}

bool isDashed(const SceneCurve& curve) {
  return curve.pen.style() != Qt::SolidLine;
}

/// The dash offset that starts the pattern where the path through the samples, each on a whole
/// pixel, comes into reach of the pen on the canvas.
double dashOffsetFromCanvas(const Scene& scene, const QPen& pen, const Samples& samples) {
  const double reach = std::max(1.0, pen.widthF());
  const QRectF rect = scene.contents.adjusted(-reach, -reach, reach, reach);
  const auto pixel = [&](const QPointF& sample) {
    const QPointF position = toCanvas(scene, sample);
    return QPointF(std::round(position.x()), std::round(position.y()));
  };
  double length = 0.0;
  for (std::size_t i = 1; i < samples.size(); ++i) {
    const QPointF from = pixel(samples[i - 1]);
    const QPointF delta = pixel(samples[i]) - from;
    // The part [enter, leave] of the segment is inside.
    double enter = 0.0;
    double leave = 1.0;
    const auto cut = [&](double start, double step, double low, double high) {
      if (step == 0.0) {
        leave = start < low || start > high ? -1.0 : leave;
      } else {
        enter = std::max(enter, std::min((low - start) / step, (high - start) / step));
        leave = std::min(leave, std::max((low - start) / step, (high - start) / step));
      }
    };
    cut(from.x(), delta.x(), rect.left(), rect.right());
    cut(from.y(), delta.y(), rect.top(), rect.bottom());
    const double segment = std::hypot(delta.x(), delta.y());
    if (enter <= leave) {
      const QList<qreal> pattern = pen.dashPattern();
      const double period = std::accumulate(pattern.begin(), pattern.end(), 0.0);
      return period - std::fmod((length + enter * segment) / pen.widthF(), period);
    }
    length += segment;
  }
  return 0.0;
}

/// The same picture, described so that Qwt draws it without the differences listed above.
Scene equivalent(const Scene& scene) {
  Scene result = scene;
  result.items.clear();
  for (const SceneItem& item : scene.items) {
    const auto* source = std::get_if<SceneCurve>(&item);
    if (source == nullptr) {
      result.items.push_back(item);
      continue;
    }
    const auto& samples = dynamic_cast<const VectorSeries&>(*source->series).samples();
    const auto add = [&](SceneCurve curve, Samples changed) {
      if (isDashed(curve) && curve.style == Style::Lines) {
        curve.pen.setDashOffset(dashOffsetFromCanvas(scene, curve.pen, changed));
      }
      curve.series = std::make_shared<VectorSeries>(std::move(changed));
      result.items.emplace_back(std::move(curve));
    };
    SceneCurve line = *source;
    line.symbol = {};
    if (line.style == Style::Steps) {
      line.style = Style::Lines;
      add(line, stepCorners(*source, cutToReach(scene, samples)));
    } else if (line.style == Style::Dots) {
      add(line, onePerPixel(scene, samples, line.antialiased || line.pen.color().alpha() != 255));
    } else if (line.style == Style::Sticks) {
      line.baseline =
          keepInReach(line.orientation == Qt::Vertical ? scene.y_map : scene.x_map, line.baseline);
      add(line, cutToReach(scene, samples));
    } else {
      add(line, samples);
    }
    if (source->symbol.style != SceneSymbol::Style::None) {
      SceneCurve symbols = *source;
      symbols.style = Style::None;
      add(symbols, onePerPixel(scene, samples, false));
    }
  }
  return result;
}

bool needsWideCanvas(const Scene& scene) {
  return std::any_of(scene.items.begin(), scene.items.end(), [](const SceneItem& item) {
    const auto* curve = std::get_if<SceneCurve>(&item);
    return curve != nullptr && isDashed(*curve) && curve->style != Style::Sticks;
  });
}

bool hasLines(const Scene& scene) {
  return std::any_of(scene.items.begin(), scene.items.end(), [](const SceneItem& item) {
    const auto* curve = std::get_if<SceneCurve>(&item);
    return curve != nullptr && curve->style == Style::Lines;
  });
}

QImage renderSplot(const Scene& scene, const QSize& size) {
  QImage image(size, QImage::Format_ARGB32_Premultiplied);
  image.fill(scene.background);
  QPainter painter(&image);
  paintScene(painter, scene);
  return image;
}

struct Comparison {
  Difference exact;
  Difference plain;
  QImage splot;
  QImage qwt_equivalent;
  QImage qwt;
};

/// `fault` changes the scene that Splot draws.
Comparison compareWithQwt(Scene& scene, const QSize& size,
                          const std::function<void(Scene&)>& fault = {}) {
  ReferencePlot plot(scene, size);
  Scene other = equivalent(scene);
  // Neither Splot nor PlotJuggler rounds Lines beyond the int range first.
  ReferencePlot equivalent_plot(other, size, { !hasLines(scene) });
  Comparison result;
  result.qwt = plot.render();
  result.qwt_equivalent =
      needsWideCanvas(other) ? equivalent_plot.renderWide() : equivalent_plot.render();
  Scene drawn = scene;
  if (fault) {
    fault(drawn);
  }
  result.splot = renderSplot(drawn, plot.canvasSize());
  result.exact = compare(scene, result.splot, result.qwt_equivalent);
  result.plain = compare(scene, result.splot, result.qwt);
  return result;
}

// ---------------------------------------------------------------------------- random plots

QColor randomColor(Random& random) {
  constexpr std::array COLORS{ "#1f77b4", "#d62728", "#1ac938", "#ff7f0e",
                               "#f14cc1", "#9467bd", "#17becf", "#bcbd22" };
  return QColor(COLORS[static_cast<std::size_t>(random.integer(0, COLORS.size() - 1))]);
}

/// PlotJuggler's line widths, 1.4 times 1, 1.5, 2 and 3.
double randomWidth(Random& random) {
  constexpr std::array WIDTHS{ 1.4, 2.1, 2.8, 4.2 };
  return WIDTHS[static_cast<std::size_t>(random.integer(0, WIDTHS.size() - 1))];
}

double dotWidth(double line_width) {
  return line_width * 1.5 + 1.0;
}

Scene randomView(Random& random) {
  Scene scene;
  scene.background = random.chance(0.5) ? QColor(30, 30, 34) : QColor(Qt::white);
  const double x = random.chance(0.3) ? 1.7e9 : random.uniform(-10, 10);
  scene.x_map.setScaleInterval(x, x + random.logUniform(0.01, 1000));
  const double y = random.uniform(-10, 10);
  scene.y_map.setScaleInterval(y, y + random.logUniform(0.01, 1000));
  return scene;
}

QSize randomSize(Random& random) {
  return { random.integer(150, 900), random.integer(120, 600) };
}

/// From fractions of the view to scale units.
Samples toScale(const Scene& scene, Samples samples) {
  for (QPointF& sample : samples) {
    sample = { scene.x_map.s1() + sample.x() * (scene.x_map.s2() - scene.x_map.s1()),
               scene.y_map.s1() + sample.y() * (scene.y_map.s2() - scene.y_map.s1()) };
  }
  return samples;
}

/// A time series over [begin, end] of the view, which it leaves up and down when `jump` is large.
Samples randomWalk(Random& random, int count, double begin, double end, double jump) {
  Samples samples;
  double y = 0.5;
  for (int i = 0; i < count; ++i) {
    y += random.uniform(-jump, jump);
    if (random.chance(0.1)) {
      y = 0.5 + 0.5 * (y - 0.5);
    }
    samples.emplace_back(begin + (end - begin) * (i + random.uniform(0, 0.9)) / count, y);
  }
  return samples;
}

enum class View { All, Zoomed };

Samples randomSeries(Random& random, const Scene& scene, int count, View view) {
  return toScale(scene, view == View::All ? randomWalk(random, count, 0.02, 0.98, 0.05) :
                                            randomWalk(random, count, -random.uniform(0, 3),
                                                       1 + random.uniform(0, 3), 0.3));
}

SceneCurve randomCurve(Random& random, Style style, Samples samples) {
  SceneCurve curve;
  curve.series = std::make_shared<VectorSeries>(std::move(samples));
  curve.style = style;
  const double width = randomWidth(random);
  curve.pen = QPen(randomColor(random), style == Style::Dots ? dotWidth(width) : width);
  return curve;
}

SceneGrid randomGrid(Random& random) {
  SceneGrid grid;
  grid.x_major = random.chance(0.9);
  grid.y_major = random.chance(0.9);
  grid.x_minor = random.chance(0.7);
  grid.y_minor = random.chance(0.7);
  grid.major_pen = QPen(QColor(128, 128, 128), random.chance(0.7) ? 0.0 : 2.0, Qt::DashLine);
  grid.minor_pen = QPen(QColor(128, 128, 128), 0.0, Qt::DotLine);
  return grid;
}

SceneSymbol randomSymbol(Random& random, SceneSymbol::Style style, double max_pen) {
  SceneSymbol symbol;
  symbol.style = style;
  symbol.size = { random.integer(1, 16), random.integer(1, 16) };
  symbol.pen = random.chance(0.2) ? QPen(Qt::NoPen) :
                                    QPen(randomColor(random), random.uniform(0.0, max_pen));
  symbol.brush = random.chance(0.2) ? QBrush() : QBrush(randomColor(random));
  return symbol;
}

SceneMarker randomMarker(Random& random, const Scene& scene, const SceneSymbol& symbol) {
  SceneMarker marker;
  marker.symbol = symbol;
  marker.line_style = static_cast<SceneMarker::LineStyle>(random.integer(0, 3));
  marker.line_pen = QPen(randomColor(random), random.integer(0, 3),
                         static_cast<Qt::PenStyle>(random.integer(Qt::SolidLine, Qt::DotLine)));
  marker.position =
      toScale(scene, { { random.uniform(-0.05, 1.05), random.uniform(-0.05, 1.05) } }).front();
  return marker;
}

// ---------------------------------------------------------------------------- the comparison

struct Limits {
  int exact_worst = 0;       ///< ANY: reported, not judged.
  double plain_share = 0.0;  ///< Above 1: the plain canvas is reported, not judged.
  int plain_stray = 0;       ///< Pixels; only the tips that Qwt cuts off need one.
};

constexpr int ANY = 255;
constexpr double NOT_JUDGED = 2.0;

bool passesExact(const Comparison& comparison, const Limits& limits) {
  return comparison.exact.worst <= limits.exact_worst;
}

bool passesPlain(const Comparison& comparison, const Limits& limits) {
  return limits.plain_share > 1.0 || (comparison.plain.share() <= limits.plain_share &&
                                      comparison.plain.stray <= limits.plain_stray);
}

void saveImages(const std::string& name, const Comparison& comparison) {
  const QDir folder(QStringLiteral(FAILED_IMAGE_DIR));
  folder.mkpath(QStringLiteral("."));
  const QString base = QString::fromStdString(name);
  comparison.splot.save(folder.filePath(base + QStringLiteral("_splot.png")));
  comparison.qwt_equivalent.save(folder.filePath(base + QStringLiteral("_qwt_equivalent.png")));
  comparison.qwt.save(folder.filePath(base + QStringLiteral("_qwt.png")));
}

void comparePlots(const std::string& name, const Limits& limits,
                  const std::function<void(Random&, Scene&)>& fill) {
  Random random(20261226);
  int exact = 0;
  int plain_equal = 0;
  int drawn = 0;
  int worst_exact = 0;
  int worst_stray = 0;
  double worst_share = 0.0;
  for (int i = 0; i < CASES; ++i) {
    Scene scene = randomView(random);
    fill(random, scene);
    const Comparison comparison = compareWithQwt(scene, randomSize(random));
    exact += comparison.exact.worst == 0 ? 1 : 0;
    plain_equal += comparison.plain.worst == 0 ? 1 : 0;
    worst_exact = std::max(worst_exact, comparison.exact.worst);
    worst_stray = std::max(worst_stray, comparison.plain.stray);
    worst_share = std::max(worst_share, comparison.plain.share());
    drawn += comparison.exact.ink > 0 ? 1 : 0;
    if (!passesExact(comparison, limits) || !passesPlain(comparison, limits)) {
      const std::string file = name + "_" + std::to_string(i);
      saveImages(file, comparison);
      ADD_FAILURE() << file << ": exact worst " << comparison.exact.worst << ", "
                    << comparison.exact.visible << " visible; plain share "
                    << comparison.plain.share() << ", stray " << comparison.plain.stray
                    << "; images in " FAILED_IMAGE_DIR;
    }
  }
  EXPECT_GT(drawn, CASES * 3 / 4) << name << " compares empty plots";
  std::cout << "[ COMPARED ] " << std::left << std::setw(32) << name << std::right << " exact "
            << exact << "/" << CASES << " (worst " << worst_exact << "), plain equal "
            << plain_equal << "/" << CASES << ", worst share " << std::setprecision(3)
            << worst_share << ", stray " << worst_stray << '\n';
}

void setAntialiased(SceneItem& scene_item, bool on) {
  std::visit([on](auto& item) { item.antialiased = on; }, scene_item);
}

/// The same plots twice: every item with the render hint, and without. Without it no pixel may
/// differ.
void compareFamily(const std::string& name, const Limits& limits,
                   const std::function<void(Random&, Scene&)>& fill) {
  for (const bool antialiased : { true, false }) {
    Limits hint_limits = limits;
    hint_limits.exact_worst = antialiased || limits.exact_worst == ANY ? limits.exact_worst : 0;
    comparePlots(name + (antialiased ? "" : "_aliased"), hint_limits,
                 [&](Random& random, Scene& scene) {
                   fill(random, scene);
                   for (SceneItem& item : scene.items) {
                     setAntialiased(item, antialiased);
                   }
                 });
  }
}

/// Of the ordinary families of a style, and of the plots in which faults must be seen.
double plainShare(Style style) {
  switch (style) {
    case Style::Dots:
      return 0.05;
    case Style::Steps:
      return 0.16;
    default:
      return 0.0;
  }
}

/// PlotJuggler lets Qwt round sticks only when the baseline, taken as an X and as a Y value, is in
/// reach. The other sticks are in SamplesFarOffTheCanvas.
void keepSticksInReach(Random& random, Scene& scene) {
  const double x = random.uniform(-10, 10);
  scene.x_map.setScaleInterval(x, x + random.logUniform(0.01, 1000));
}

struct CurveFamily {
  const char* name;
  Style style;
  bool dots = false;
  bool inverted = false;
  Qt::Orientation orientation = Qt::Vertical;
};

TEST(QwtPainter, CurvesOfEveryStyle) {
  const std::vector<CurveFamily> families{
    { "lines", Style::Lines },
    { "lines_and_dots", Style::Lines, true },
    { "dots", Style::Dots },
    { "sticks", Style::Sticks },
    { "sticks_horizontal", Style::Sticks, false, false, Qt::Horizontal },
    { "steps", Style::Steps },
    { "steps_inverted", Style::Steps, false, true },
    { "steps_horizontal", Style::Steps, false, false, Qt::Horizontal },
  };
  for (const CurveFamily& family : families) {
    for (const int count : { 30, 500, 20000 }) {
      for (const View view : { View::All, View::Zoomed }) {
        const std::string name = std::string(family.name) + "_" + std::to_string(count) +
                                 (view == View::Zoomed ? "_zoomed" : "");
        compareFamily(name, { 0, plainShare(family.style) }, [&](Random& random, Scene& scene) {
          if (family.style == Style::Sticks) {
            keepSticksInReach(random, scene);
          }
          SceneCurve curve =
              randomCurve(random, family.style, randomSeries(random, scene, count, view));
          curve.dot_width = family.dots ? dotWidth(curve.pen.widthF()) : 0.0;
          curve.steps_inverted = family.inverted;
          curve.orientation = family.orientation;
          curve.baseline = random.uniform(-10, 10);
          scene.items.emplace_back(curve);
        });
      }
    }
  }
}

struct Shape {
  const char* name;
  Style style;
  bool symbols = false;
};

constexpr std::array SHAPES{ Shape{ "lines", Style::Lines }, Shape{ "steps", Style::Steps },
                             Shape{ "dots", Style::Dots }, Shape{ "sticks", Style::Sticks },
                             Shape{ "symbols", Style::None, true } };

/// A family of plots with one curve for each entry of SHAPES. `samples` may change the scales.
void compareShapes(const std::string& name, const std::function<Limits(const Shape&)>& limits,
                   const std::function<Samples(Random&, Scene&)>& samples) {
  for (const Shape& shape : SHAPES) {
    compareFamily(name + "_" + shape.name, limits(shape), [&](Random& random, Scene& scene) {
      if (shape.style == Style::Sticks) {
        keepSticksInReach(random, scene);
      }
      const Samples content = samples(random, scene);
      SceneCurve curve = randomCurve(random, shape.style, content);
      if (shape.style == Style::Sticks) {
        curve.baseline = random.uniform(-10, 10);
      }
      if (shape.symbols) {
        curve.symbol = {
          SceneSymbol::Style::Ellipse, { 7, 7 }, QPen(randomColor(random), 1.0), randomColor(random)
        };
      }
      scene.items.emplace_back(curve);
    });
  }
}

Limits ordinaryLimits(const Shape& shape) {
  return { 0, shape.symbols ? 0.01 : plainShare(shape.style) };
}

/// For samples that Qwt overdraws more often than the ordinary ones.
std::function<Limits(const Shape&)> limitsWith(double steps, double dots, double sticks = 0.0) {
  return [=](const Shape& shape) {
    switch (shape.style) {
      case Style::Steps:
        return Limits{ 0, steps };
      case Style::Dots:
        return Limits{ 0, dots };
      case Style::Sticks:
        return Limits{ 0, sticks };
      default:
        return ordinaryLimits(shape);
    }
  };
}

TEST(QwtPainter, UnsortedCurves) {
  compareShapes("xy", ordinaryLimits, [](Random& random, Scene& scene) {
    Samples samples;
    const int count = static_cast<int>(random.logUniform(5, 5000));
    const double a = random.uniform(1, 50);
    const double b = random.uniform(1, 50);
    const double radius = random.uniform(0.2, 2);
    for (int i = 0; i < count; ++i) {
      samples.emplace_back(0.5 + radius * std::sin(a * i / count),
                           0.5 + radius * std::cos(b * i / count));
    }
    return toScale(scene, samples);
  });
}

void reverseAxes(Scene& scene) {
  scene.x_map.setScaleInterval(scene.x_map.s2(), scene.x_map.s1());
  scene.y_map.setScaleInterval(scene.y_map.s2(), scene.y_map.s1());
}

// The samples are sorted and partly off the canvas: the visible ones are searched for.
TEST(QwtPainter, ReversedAxes) {
  compareShapes("reversed", ordinaryLimits, [](Random& random, Scene& scene) {
    const int count = static_cast<int>(random.logUniform(5, 5000));
    const Samples samples = randomSeries(random, scene, count, View::Zoomed);
    reverseAxes(scene);
    return samples;
  });
}

TEST(QwtPainter, TranslucentCurvesOnReversedAxes) {
  compareFamily("translucent_reversed", {}, [](Random& random, Scene& scene) {
    const int count = static_cast<int>(random.logUniform(5, 5000));
    SceneCurve curve =
        randomCurve(random, Style::Lines, randomSeries(random, scene, count, View::Zoomed));
    reverseAxes(scene);
    QColor color = curve.pen.color();
    color.setAlpha(random.integer(40, 200));
    curve.pen.setColor(color);
    scene.items.emplace_back(curve);
  });
}

// An accepted difference: five samples on one pixel at an alpha of 90 of 255. For symbols there
// are 600 samples elsewhere between them: of symbols nearer in the series Qwt draws only one.
TEST(QwtPainter, OverlapsOfTranslucentCurves) {
  const QColor translucent(0, 0, 0, 90);
  for (const Shape& shape : SHAPES) {
    if (shape.style == Style::Lines || shape.style == Style::Steps) {
      continue;
    }
    Scene scene;
    scene.background = Qt::white;
    scene.x_map.setScaleInterval(0, 100);
    scene.y_map.setScaleInterval(0, 100);
    SceneCurve curve;
    Samples samples;
    for (int i = 0; i < 5; ++i) {
      samples.emplace_back(50, 50);
      samples.insert(samples.end(), shape.symbols ? 600 : 0, QPointF(20, 50));
    }
    curve.series = std::make_shared<VectorSeries>(samples);
    curve.style = shape.style;
    curve.antialiased = true;
    curve.pen = QPen(translucent, 5.0);
    if (shape.symbols) {
      curve.symbol = { SceneSymbol::Style::Rect, { 7, 7 }, QPen(Qt::NoPen), translucent };
    }
    scene.items.emplace_back(curve);
    const Comparison comparison = compareWithQwt(scene, { 200, 200 });
    const QPoint pixel = toCanvas(scene, { 50, 50 }).toPoint();
    const auto opacity = [&pixel](const QImage& image) {
      return 1.0 - qGray(image.pixel(pixel)) / 255.0;
    };
    EXPECT_NEAR(opacity(comparison.splot), 0.35, 0.01) << shape.name;
    EXPECT_NEAR(opacity(comparison.qwt), 0.89, 0.01) << shape.name;
  }
}

TEST(QwtPainter, Gaps) {
  compareShapes("gaps", ordinaryLimits, [](Random& random, Scene& scene) {
    const int count = static_cast<int>(random.logUniform(20, 5000));
    Samples samples = toScale(scene, randomWalk(random, count, -0.5, 1.5, 0.1));
    const bool only_y = random.chance(0.5);  // X stays sorted
    for (QPointF& sample : samples) {
      if (random.chance(0.05)) {
        const double hole = random.chance(0.5) ? qQNaN() : random.chance(0.5) ? qInf() : -qInf();
        if (only_y || random.chance(0.5)) {
          sample.setY(hole);
        } else {
          sample.setX(hole);
        }
      }
    }
    return samples;
  });
}

TEST(QwtPainter, FlatStretches) {
  compareShapes("flat", limitsWith(0.21, 0.06), [](Random& random, Scene& scene) {
    Samples samples = randomWalk(random, 300, -0.2, 1.2, 0.1);
    for (std::size_t i = 0; i < samples.size();) {
      const auto length = static_cast<std::size_t>(random.integer(1, 20));
      for (std::size_t j = i; j < std::min(i + length, samples.size()); ++j) {
        samples[j].setY(samples[i].y());
      }
      i += length;
    }
    return toScale(scene, samples);
  });
}

TEST(QwtPainter, RepeatedX) {
  compareShapes("repeated_x", limitsWith(0.2, 0.05), [](Random& random, Scene& scene) {
    Samples samples = randomWalk(random, 400, -0.2, 1.2, 0.1);
    for (QPointF& sample : samples) {
      sample.setX(std::floor(sample.x() * 40.0) / 40.0);
    }
    return toScale(scene, samples);
  });
}

// Neighbouring doubles are 0.24 microseconds apart there: several samples share an X.
TEST(QwtPainter, OneMicrosecondOfAnEpochTime) {
  // The baseline of the sticks is far from this X, see keepSticksInReach().
  compareShapes("microsecond", limitsWith(0.06, 0.15, 0.31), [](Random& random, Scene& scene) {
    scene.x_map.setScaleInterval(1.7e9, 1.7e9 + 1e-6);
    return toScale(scene, randomWalk(random, 30, -1.0, 2.0, 0.1));
  });
}

// Up to 1e12 canvases away: past the int range, where Qwt's rounding is undefined.
TEST(QwtPainter, SamplesFarOffTheCanvas) {
  const std::vector<std::pair<Style, double>> styles{
    { Style::Lines, 0.0 }, { Style::Steps, 1.0 }, { Style::Sticks, 1.0 }, { Style::Dots, 1.0 }
  };
  for (const auto& [style, share] : styles) {
    compareFamily("far_" + std::to_string(static_cast<int>(style)), { 0, share },
                  [style = style](Random& random, Scene& scene) {
                    Samples samples = randomWalk(random, 20, -0.5, 1.5, 0.1);
                    const auto far_value = [&random] {
                      return random.uniform(-1, 1) * random.logUniform(1, 1e12);
                    };
                    samples.front() = { -random.logUniform(1e6, 1e12), far_value() };
                    samples.back() = { random.logUniform(1e6, 1e12), far_value() };
                    samples[7].setY(random.logUniform(1e6, 1e12));
                    scene.items.emplace_back(randomCurve(random, style, toScale(scene, samples)));
                  });
  }
}

TEST(QwtPainter, DashedCurves) {
  const auto dashed = [](Style style, int max_count, double begin, double end) {
    return [=](Random& random, Scene& scene) {
      const int count = static_cast<int>(random.logUniform(3, max_count));
      SceneCurve curve =
          randomCurve(random, style, toScale(scene, randomWalk(random, count, begin, end, 0.05)));
      curve.pen.setStyle(
          static_cast<Qt::PenStyle>(random.integer(Qt::DashLine, Qt::DashDotDotLine)));
      curve.baseline = scene.y_map.s1();
      scene.items.emplace_back(curve);
    };
  };
  for (const auto& [name, style] :
       { std::pair("lines", Style::Lines), std::pair("steps", Style::Steps),
         std::pair("sticks", Style::Sticks) }) {
    const std::string prefix = std::string("dashed_") + name;
    compareFamily(prefix, { 2, NOT_JUDGED }, dashed(style, 30, 0.02, 0.98));
    compareFamily(prefix + "_zoomed", { 2, NOT_JUDGED }, dashed(style, 30, -0.9, 1.9));
  }
}

TEST(QwtPainter, Grids) {
  compareFamily("grid", {}, [](Random& random, Scene& scene) {
    SceneGrid grid = randomGrid(random);
    grid.x_major = true;
    scene.items.emplace_back(grid);
  });
}

struct SymbolFamily {
  const char* name;
  SceneSymbol::Style style;
  Limits symbols;  ///< On every sample of a curve.
  Limits symbols_wide_pen;
  Limits markers;
};

TEST(QwtPainter, SymbolsOfEveryStyle) {
  using Symbol = SceneSymbol::Style;
  const Limits same{ 0, 0.01 };
  const Limits equal;
  const std::vector<SymbolFamily> families{
    { "ellipse", Symbol::Ellipse, same, same, equal },
    { "rect", Symbol::Rect, same, same, equal },
    { "diamond", Symbol::Diamond, { ANY, 0.68 }, { ANY, 0.43, 170 }, { ANY, 0.09 } },
    { "up_triangle", Symbol::UpTriangle, { ANY, 0.36 }, { ANY, 0.26, 90 }, { ANY, 0.06 } },
    { "down_triangle", Symbol::DownTriangle, { ANY, 0.36 }, { ANY, 0.26, 90 }, { ANY, 0.06 } },
    { "left_triangle", Symbol::LeftTriangle, { ANY, 0.38 }, { ANY, 0.41, 60 }, { ANY, 0.06 } },
    { "right_triangle", Symbol::RightTriangle, { ANY, 0.39 }, { ANY, 0.42 }, { ANY, 0.06 } },
    { "hexagon", Symbol::Hexagon, { ANY, 0.84 }, { ANY, 0.31 }, { ANY, 0.15, 2 } },
    { "cross", Symbol::Cross, same, same, equal },
    { "xcross", Symbol::XCross, same, same, equal },
    { "hline", Symbol::HLine, same, same, equal },
    { "vline", Symbol::VLine, same, same, equal },
    { "star", Symbol::Star, { ANY, 0.84 }, { ANY, 0.4 }, { ANY, 0.14 } },
  };
  for (const SymbolFamily& family : families) {
    const auto random_symbol = [&family](Random& random, double max_pen) {
      SceneSymbol symbol = randomSymbol(random, family.style, max_pen);
      if (family.style == Symbol::Hexagon) {
        symbol.size.setHeight(symbol.size.width());  // Qwt stretches it
      }
      return symbol;
    };
    for (const double max_pen : { 1.0, 4.0 }) {
      const std::string name = std::string(family.name) + (max_pen > 1.0 ? "_wide_pen" : "");
      const Limits& symbols = max_pen > 1.0 ? family.symbols_wide_pen : family.symbols;
      compareFamily("symbol_" + name, symbols, [&](Random& random, Scene& scene) {
        const int count = static_cast<int>(random.logUniform(3, 3000));
        SceneCurve curve = randomCurve(random, random.chance(0.5) ? Style::None : Style::Lines,
                                       toScale(scene, randomWalk(random, count, -0.1, 1.1, 0.1)));
        curve.symbol = random_symbol(random, max_pen);
        if (curve.style == Style::None) {
          curve.symbol.pen = QPen(randomColor(random), max_pen);
        }
        scene.items.emplace_back(curve);
      });
      compareFamily("marker_" + name, family.markers, [&](Random& random, Scene& scene) {
        const SceneSymbol symbol = random_symbol(random, max_pen);
        for (int marker = 0; marker < 6; ++marker) {
          scene.items.emplace_back(randomMarker(random, scene, symbol));
        }
      });
    }
  }
}

TEST(QwtPainter, SymbolsOnSticks) {
  compareFamily("symbols_on_sticks", {}, [](Random& random, Scene& scene) {
    keepSticksInReach(random, scene);
    SceneCurve curve =
        randomCurve(random, Style::Sticks, randomSeries(random, scene, 30, View::All));
    curve.baseline = scene.y_map.s1();
    curve.symbol = randomSymbol(random, SceneSymbol::Style::Ellipse, 1.0);
    scene.items.emplace_back(curve);
  });
}

Scene mixedPlot(Random& random, Scene scene) {
  scene.items.emplace_back(randomGrid(random));
  constexpr std::array STYLES{ Style::Lines, Style::Steps, Style::Dots };
  for (int i = 0; i < 4; ++i) {
    const Style style = STYLES[static_cast<std::size_t>(random.integer(0, STYLES.size() - 1))];
    const int count = static_cast<int>(random.logUniform(5, 5000));
    scene.items.emplace_back(
        randomCurve(random, style, randomSeries(random, scene, count, View::Zoomed)));
  }
  ScenePaintedItem label;
  label.draw = [](QPainter* painter) {
    painter->setPen(Qt::red);
    painter->setBrush(QColor(0, 0, 255, 100));
    painter->drawRoundedRect(QRectF(-5.5, 10.5, 90, 30), 6, 6);
    painter->drawText(QPointF(12, 30), QStringLiteral("legend"));
  };
  scene.items.emplace_back(label);
  // The tracker's dot and line.
  SceneMarker marker = randomMarker(random, scene, {});
  marker.symbol = { SceneSymbol::Style::Ellipse, { 5, 5 }, QPen(Qt::gray), randomColor(random) };
  scene.items.emplace_back(marker);
  return scene;
}

TEST(QwtPainter, WholePlots) {
  comparePlots("whole_plot", { 0, 0.15 }, [](Random& random, Scene& scene) {
    scene = mixedPlot(random, scene);
    for (SceneItem& item : scene.items) {
      setAntialiased(item, random.chance(0.5));
    }
  });
}

// ---------------------------------------------------------------------------- what is caught

SceneCurve& curveOf(Scene& scene) {
  return std::get<SceneCurve>(scene.items.at(1));
}

struct Fault {
  const char* name;
  std::function<void(Scene&)> apply;
  bool small = false;  ///< Few pixels: a plain rule with a limit above 0 passes it.
};

/// The rules above are worth something only if they fail when the painter is wrong: Splot draws
/// each fault, and the rules of the ordinary families must reject it.
TEST(QwtPainter, FaultsAreSeen) {
  const auto shift = [](ScaleMap& map) { map.setPaintInterval(map.p1() + 1, map.p2() + 1); };
  const std::vector<Fault> any_style{
    { "curve missing", [](Scene& scene) { scene.items.erase(scene.items.begin() + 1); } },
    { "grid missing", [](Scene& scene) { scene.items.erase(scene.items.begin()); } },
    { "marker missing", [](Scene& scene) { scene.items.pop_back(); }, true },
    { "one grid line missing",
      [](Scene& scene) { scene.x_div.major.erase(scene.x_div.major.begin() + 1); } },
    { "a pixel to the right", [&](Scene& scene) { shift(scene.x_map); } },
    { "a pixel down", [&](Scene& scene) { shift(scene.y_map); } },
    { "colour", [](Scene& scene) { curveOf(scene).pen.setColor(QColor("#d62728")); } },
    { "width",
      [](Scene& scene) { curveOf(scene).pen.setWidthF(curveOf(scene).pen.widthF() * 3.0); } },
    { "marker symbol a pixel larger",
      [](Scene& scene) { std::get<SceneMarker>(scene.items.back()).symbol.size += QSize(1, 1); },
      true },
    { "marker symbol colour",
      [](Scene& scene) { std::get<SceneMarker>(scene.items.back()).symbol.brush = Qt::green; },
      true },
    { "grid antialiased", [](Scene& scene) { setAntialiased(scene.items.front(), true); } },
    { "marker antialiased", [](Scene& scene) { setAntialiased(scene.items.back(), true); }, true },
  };
  const Fault not_antialiased{ "curve not antialiased",
                               [](Scene& scene) { setAntialiased(scene.items.at(1), false); } };
  // stepCorners() above says where the corners are with the expression that the painter uses, so
  // for these the plain rule is the one that counts.
  const Fault inverted{ "steps inverted", [](Scene& scene) {
                         curveOf(scene).steps_inverted = !curveOf(scene).steps_inverted;
                       } };
  const Fault turned{ "orientation wrong",
                      [](Scene& scene) { curveOf(scene).orientation = Qt::Horizontal; } };
  for (const Style style : { Style::Lines, Style::Steps, Style::Sticks, Style::Dots }) {
    std::vector<Fault> faults = any_style;
    if (style != Style::Sticks) {
      faults.push_back(not_antialiased);  // sticks never are
    }
    if (style == Style::Steps) {
      faults.push_back(inverted);
    }
    if (style == Style::Steps || style == Style::Sticks) {
      faults.push_back(turned);
    }
    Random random(20261227);
    Scene scene;
    scene.background = Qt::white;
    scene.x_map.setScaleInterval(0, 100);
    scene.y_map.setScaleInterval(0, 100);
    SceneGrid grid;
    grid.major_pen = QPen(QColor(128, 128, 128), 0.0, Qt::DashLine);
    scene.items.emplace_back(grid);
    SceneCurve curve =
        randomCurve(random, style, toScale(scene, randomWalk(random, 40, 0.02, 0.98, 0.1)));
    curve.antialiased = true;
    curve.pen = QPen(QColor("#1f77b4"), style == Style::Dots ? 3.1 : 1.4);
    scene.items.emplace_back(curve);
    SceneMarker marker;
    marker.position = { 50, 80 };
    marker.symbol = { SceneSymbol::Style::Ellipse, { 5, 5 }, QPen(Qt::black), Qt::red };
    scene.items.emplace_back(marker);

    const QSize size(400, 300);
    const Limits limits{ 0, plainShare(style) };
    const Comparison good = compareWithQwt(scene, size);
    EXPECT_TRUE(passesExact(good, limits) && passesPlain(good, limits));
    std::cout << "[ FAULTS   ] style " << static_cast<int>(style) << ": none: plain share "
              << good.plain.share() << '\n';
    for (const Fault& fault : faults) {
      const Comparison bad = compareWithQwt(scene, size, fault.apply);
      std::cout << "[ FAULTS   ]   " << fault.name << ": exact visible " << bad.exact.visible
                << ", plain share " << bad.plain.share() << ", stray " << bad.plain.stray
                << (passesPlain(bad, limits) ? ", passes the plain rule" : "") << '\n';
      EXPECT_FALSE(passesExact(bad, limits)) << fault.name;
      EXPECT_TRUE((fault.small && limits.plain_share > 0.0) || !passesPlain(bad, limits))
          << fault.name;
    }
  }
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
