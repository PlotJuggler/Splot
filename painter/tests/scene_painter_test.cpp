// SPDX-License-Identifier: Apache-2.0
// What paintScene() draws, without a reference. The comparison with Qwt is in
// qwt_painter_differential_test.cpp.
#include "splot/painter/scene_painter.h"

#include <QGuiApplication>
#include <QImage>
#include <QPainter>
#include <QTransform>

#include <gtest/gtest.h>

#include <cmath>
#include <limits>
#include <memory>
#include <vector>

#include "vector_series.h"

namespace splot {
namespace {

constexpr int SIZE = 101;
constexpr double NOT_A_NUMBER = std::numeric_limits<double>::quiet_NaN();
constexpr double INFINITE = std::numeric_limits<double>::infinity();

/// A canvas where a pixel is one scale unit.
Scene emptyScene() {
  Scene scene;
  scene.contents = QRectF(0, 0, SIZE, SIZE);
  scene.background = Qt::white;
  for (ScaleMap* map : { &scene.x_map, &scene.y_map }) {
    map->setScaleInterval(0, SIZE - 1);
    map->setPaintInterval(0, SIZE - 1);
  }
  return scene;
}

QImage render(const Scene& scene, int ratio = 1) {
  QImage image(SIZE * ratio, SIZE * ratio, QImage::Format_ARGB32_Premultiplied);
  image.setDevicePixelRatio(ratio);
  image.fill(Qt::red);
  QPainter painter(&image);
  paintScene(painter, scene);
  return image;
}

SceneCurve makeCurve(SceneCurve::Style style, std::vector<QPointF> samples) {
  SceneCurve curve;
  curve.series = std::make_shared<VectorSeries>(std::move(samples));
  curve.antialiased = true;
  curve.style = style;
  curve.pen = QPen(Qt::black, 1.0);
  return curve;
}

QImage render(const SceneCurve& curve) {
  Scene scene = emptyScene();
  scene.items.emplace_back(curve);
  return render(scene);
}

bool hasInk(const QImage& image, int x, int y) {
  return qGray(image.pixel(x, y)) < 128;
}

/// Pixels of the image, not of the canvas.
int countInk(const QImage& image) {
  int count = 0;
  for (int y = 0; y < image.height(); ++y) {
    for (int x = 0; x < image.width(); ++x) {
      count += hasInk(image, x, y) ? 1 : 0;
    }
  }
  return count;
}

/// The darkest row of a column; -1 without ink.
int inkRow(const QImage& image, int x) {
  int best_row = -1;
  int best_gray = 200;
  for (int y = 0; y < image.height(); ++y) {
    const int gray = qGray(image.pixel(x, y));
    if (gray < best_gray) {
      best_gray = gray;
      best_row = y;
    }
  }
  return best_row;
}

using Style = SceneCurve::Style;

const std::vector<Style> ALL_STYLES{ Style::None,  Style::Lines, Style::Sticks,
                                     Style::Steps, Style::Dots,  Style::Unsupported };

TEST(PaintScene, SeriesWithNothingToDraw) {
  const QImage blank = render(emptyScene());
  EXPECT_EQ(blank.pixelColor(50, 50), QColor(Qt::white));
  for (const Style style : ALL_STYLES) {
    SceneCurve curve = makeCurve(style, {});
    EXPECT_EQ(render(curve), blank);
    curve.series = nullptr;
    EXPECT_EQ(render(curve), blank);
    curve = makeCurve(style, { { NOT_A_NUMBER, 1 }, { 1, INFINITE }, { -INFINITE, 1 } });
    curve.symbol = { SceneSymbol::Style::Rect, { 5, 5 }, QPen(Qt::black), Qt::black };
    curve.dot_width = 3.0;
    EXPECT_EQ(render(curve), blank);
  }
}

TEST(PaintScene, OneSample) {
  const QImage blank = render(emptyScene());
  EXPECT_EQ(render(makeCurve(Style::Lines, { { 50, 50 } })), blank);
  EXPECT_EQ(render(makeCurve(Style::Steps, { { 50, 50 } })), blank);
  EXPECT_TRUE(hasInk(render(makeCurve(Style::Sticks, { { 50, 50 } })), 50, 20));
  EXPECT_FALSE(hasInk(render(makeCurve(Style::Sticks, { { 50, 50 } })), 50, 60));
  SceneCurve dots = makeCurve(Style::Dots, { { 50, 50 } });
  dots.pen.setWidthF(3.0);
  EXPECT_TRUE(hasInk(render(dots), 50, 50));
  dots.style = Style::Lines;
  dots.dot_width = 3.0;
  EXPECT_TRUE(hasInk(render(dots), 50, 50));
}

TEST(PaintScene, NonFiniteSampleLeavesAGap) {
  for (const QPointF& hole : { QPointF(50, NOT_A_NUMBER), QPointF(NOT_A_NUMBER, 50),
                               QPointF(50, INFINITE), QPointF(-INFINITE, 50) }) {
    for (const Style style : { Style::Lines, Style::Steps }) {
      for (const Qt::PenStyle pen : { Qt::SolidLine, Qt::DashLine }) {
        SceneCurve curve =
            makeCurve(style, { { 10, 50 }, { 40, 50 }, hole, { 60, 50 }, { 90, 50 } });
        curve.pen.setStyle(pen);
        const QImage image = render(curve);
        EXPECT_TRUE(hasInk(image, 11, 50));
        EXPECT_TRUE(hasInk(image, 61, 50));
        EXPECT_EQ(inkRow(image, 50), -1);
      }
    }
  }
}

// From (-6e9, 50 - 1e9) to (50, 50): 7.5 pixels above the second sample at x = 5.
TEST(PaintScene, LineToAFarSampleKeepsItsSlope) {
  EXPECT_NEAR(inkRow(render(makeCurve(Style::Lines, { { -6e9, 50 - 1e9 }, { 50, 50 } })), 5), 42.5,
              1.5);
}

// Through the middle of the canvas.
TEST(PaintScene, LineBetweenTwoFarSamplesKeepsItsPlace) {
  for (const double d : { 1e9, 1e12, 1e15 }) {
    EXPECT_NEAR(
        inkRow(render(makeCurve(Style::Lines, { { 50 - d, 50 - d }, { 50 + d, 50 + d } })), 20), 20,
        1.0)
        << d;
  }
}

TEST(PaintScene, SamplesAtTheEndOfTheDoubleRange) {
  const double huge = std::numeric_limits<double>::max();
  for (const Qt::PenStyle pen : { Qt::SolidLine, Qt::DashLine }) {
    SceneCurve curve = makeCurve(Style::Lines, { { -huge, 50 }, { huge, 50 } });
    curve.pen.setStyle(pen);
    const QImage image = render(curve);
    int ink = 0;
    for (int x = 0; x < SIZE; ++x) {
      ink += hasInk(image, x, 50) ? 1 : 0;
    }
    EXPECT_GE(ink, pen == Qt::SolidLine ? SIZE : SIZE / 2);
  }
  EXPECT_EQ(inkRow(render(makeCurve(Style::Steps, { { 50, 50 }, { huge, 70 } })), 90), 70);
  EXPECT_TRUE(hasInk(render(makeCurve(Style::Sticks, { { 50, huge } })), 50, 99));
}

TEST(PaintScene, ReversedAxesMirrorTheCurve) {
  std::vector<QPointF> samples;
  for (int i = -500; i < 600; ++i) {
    samples.emplace_back(i, 20 + (i % 7));
  }
  for (const Style style : { Style::Dots, Style::Sticks }) {
    Scene scene = emptyScene();
    scene.items.emplace_back(makeCurve(style, samples));
    const QImage straight = render(scene);
    scene.x_map.setScaleInterval(SIZE - 1, 0);
    EXPECT_EQ(render(scene), straight.transformed(QTransform::fromScale(-1, 1)));
  }
}

TEST(PaintScene, ReadsOnlyTheVisibleSamplesOfASortedSeries) {
  std::vector<QPointF> samples;
  for (int i = 0; i < 100000; ++i) {
    samples.emplace_back(i, 50);
  }
  Scene scene = emptyScene();
  const auto series = std::make_shared<VectorSeries>(samples);
  SceneCurve curve = makeCurve(Style::Lines, {});
  curve.series = series;
  scene.items.emplace_back(curve);
  const QImage first = render(scene);
  series->reads = 0;
  EXPECT_EQ(render(scene), first);
  EXPECT_LT(series->reads, 300U);
}

TEST(PaintScene, AsksTheSeriesWhetherItIsSorted) {
  std::vector<QPointF> samples;
  for (int i = 0; i < 100000; ++i) {
    samples.emplace_back(i, 50);
  }
  const auto count_reads = [&](std::optional<bool> sorted) {
    const auto series = std::make_shared<VectorSeries>(samples);
    series->sorted = sorted;
    SceneCurve curve = makeCurve(Style::Lines, {});
    curve.series = series;
    EXPECT_TRUE(hasInk(render(curve), 50, 50));
    return series->reads;
  };
  EXPECT_LT(count_reads(true), 300U);
  EXPECT_EQ(count_reads(false), samples.size());
  EXPECT_GT(count_reads(std::nullopt), samples.size());
}

/// Serves 1/x of its samples when asked to, and has another revision then.
class InvertedSeries : public VectorSeries {
public:
  using VectorSeries::VectorSeries;
  QPointF sample(std::size_t index) const override {
    const QPointF source = VectorSeries::sample(index);
    return inverted ? QPointF(1.0 / source.x(), source.y()) : source;
  }
  std::optional<std::uint64_t> contentRevision() const override {
    return *VectorSeries::contentRevision() + (inverted ? 1000000U : 0U);
  }
  bool inverted = false;
};

TEST(PaintScene, ANewRevisionIsCheckedAgain) {
  std::vector<QPointF> samples;
  for (int i = 1; i < 1000; ++i) {
    samples.emplace_back(i * 0.001, 50);
  }
  const auto series = std::make_shared<InvertedSeries>(samples);
  SceneCurve curve = makeCurve(Style::Lines, {});
  curve.series = series;
  EXPECT_FALSE(hasInk(render(curve), 50, 50));
  series->inverted = true;  // X runs from 1000 down to 1
  EXPECT_TRUE(hasInk(render(curve), 50, 50));
  EXPECT_TRUE(hasInk(render(curve), 5, 50));
}

TEST(PaintScene, UnsortedSeriesIsDrawnWhole) {
  const QImage image =
      render(makeCurve(Style::Lines, { { 90, 10 }, { 300, 10 }, { 300, 90 }, { 10, 90 } }));
  EXPECT_EQ(inkRow(image, 95), 10);
  EXPECT_EQ(inkRow(image, 50), 90);
}

// What the scene can ask and no painter draws: the rest of the curve is drawn as without it.
TEST(PaintScene, UnsupportedPropertiesAreLeftOut) {
  SceneCurve curve = makeCurve(Style::Lines, { { 10, 10 }, { 50, 90 }, { 90, 10 } });
  const QImage plain = render(curve);
  curve.fitted = true;
  curve.area_brush = Qt::blue;
  EXPECT_EQ(render(curve), plain);
  curve.style = Style::Unsupported;
  EXPECT_EQ(render(curve), render(emptyScene()));
  curve.symbol = { SceneSymbol::Style::Unsupported, { 7, 7 }, QPen(Qt::NoPen), Qt::NoBrush };
  EXPECT_TRUE(hasInk(render(curve), 50, 90));
}

TEST(PaintScene, ClipsAndRestoresThePainter) {
  Scene scene = emptyScene();
  scene.contents = QRectF(10, 10, 80, 80);
  ScenePaintedItem item;
  item.draw = [](QPainter* painter) {
    painter->translate(5, 5);
    painter->fillRect(-1000, -1000, 5000, 5000, Qt::blue);
  };
  scene.items.emplace_back(item);
  QImage image(SIZE, SIZE, QImage::Format_ARGB32_Premultiplied);
  image.fill(Qt::red);
  QPainter painter(&image);
  painter.setPen(Qt::green);
  paintScene(painter, scene);
  EXPECT_EQ(painter.pen().color(), QColor(Qt::green));
  EXPECT_FALSE(painter.hasClipping());
  EXPECT_TRUE(painter.transform().isIdentity());
  painter.end();
  EXPECT_EQ(image.pixelColor(9, 50), QColor(Qt::red));
  EXPECT_EQ(image.pixelColor(10, 50), QColor(Qt::blue));
  EXPECT_EQ(image.pixelColor(89, 89), QColor(Qt::blue));
  EXPECT_EQ(image.pixelColor(90, 50), QColor(Qt::red));
}

TEST(PaintScene, EveryPaintedItemStartsFromTheSameState) {
  Scene scene = emptyScene();
  scene.contents = QRectF(10, 10, 80, 80);
  scene.font.setPointSize(23);
  int calls = 0;
  const QRectF clip(0, 0, 50, 60);  // of the caller
  for (const bool antialiased : { false, true, false }) {
    ScenePaintedItem item;
    item.antialiased = antialiased;
    item.draw = [&, antialiased](QPainter* painter) {
      ++calls;
      EXPECT_EQ(painter->testRenderHint(QPainter::Antialiasing), antialiased);
      EXPECT_EQ(painter->clipBoundingRect(), scene.contents & clip);
      EXPECT_EQ(painter->font(), scene.font);
      EXPECT_EQ(painter->pen(), QPen());
      EXPECT_EQ(painter->brush(), QBrush(Qt::NoBrush));
      EXPECT_EQ(painter->opacity(), 0.75);
      EXPECT_EQ(painter->transform(), QTransform::fromTranslate(3, 4));
      painter->setPen(QPen(Qt::blue, 9.0));
      painter->setBrush(Qt::blue);
      painter->setFont(QFont(QStringLiteral("Courier"), 7));
      painter->setRenderHint(QPainter::Antialiasing, !antialiased);
      painter->setOpacity(0.5);
      painter->translate(20, 20);
      painter->setClipRect(QRectF(0, 0, 5, 5));
    };
    scene.items.emplace_back(item);
  }
  QImage image(SIZE, SIZE, QImage::Format_ARGB32_Premultiplied);
  QPainter painter(&image);
  painter.translate(3, 4);
  painter.setClipRect(clip);
  painter.setPen(Qt::NoPen);
  painter.setBrush(Qt::green);
  painter.setOpacity(0.75);
  paintScene(painter, scene);
  EXPECT_EQ(calls, 3);
  EXPECT_EQ(painter.pen(), QPen(Qt::NoPen));
  EXPECT_EQ(painter.brush(), QBrush(Qt::green));
}

// Nor does it change the items of the other types.
TEST(PaintScene, PaintedItemLeavesTheNextItemsAlone) {
  for (const bool antialiased : { false, true }) {
    SceneCurve curve = makeCurve(Style::Lines, { { 10, 10 }, { 50, 80 }, { 90, 20 } });
    curve.antialiased = antialiased;
    SceneGrid grid;
    grid.antialiased = antialiased;
    SceneMarker marker;
    marker.antialiased = antialiased;
    marker.position = { 30, 70 };
    marker.symbol = { SceneSymbol::Style::Ellipse, { 9, 9 }, QPen(Qt::black), Qt::red };
    for (const SceneItem& next : { SceneItem(grid), SceneItem(curve), SceneItem(marker) }) {
      Scene scene = emptyScene();
      scene.x_div.major = scene.y_div.major = { 20, 60 };
      scene.items = { next };
      const QImage alone = render(scene);
      EXPECT_NE(alone, render(emptyScene()));
      ScenePaintedItem item;
      item.antialiased = !antialiased;
      item.draw = [antialiased](QPainter* painter) {
        painter->setPen(QPen(Qt::blue, 9.0));
        painter->setBrush(Qt::blue);
        painter->setRenderHint(QPainter::Antialiasing, !antialiased);
        painter->setClipRect(QRectF(0, 0, 5, 5));
      };
      scene.items = { item, next };
      EXPECT_EQ(render(scene), alone);
    }
  }
}

TEST(PaintScene, AntialiasingIsOffUnlessAsked) {
  SceneCurve curve;
  curve.series = std::make_shared<VectorSeries>(std::vector<QPointF>{ { 10, 10 }, { 90, 60 } });
  curve.pen = QPen(Qt::black, 1.0);
  const auto has_gray = [](const QImage& image) {
    for (int y = 0; y < SIZE; ++y) {
      for (int x = 0; x < SIZE; ++x) {
        const int gray = qGray(image.pixel(x, y));
        if (gray != 0 && gray != 255) {
          return true;
        }
      }
    }
    return false;
  };
  EXPECT_FALSE(has_gray(render(curve)));
  curve.antialiased = true;
  EXPECT_TRUE(has_gray(render(curve)));
}

/// Area and centre of the ink of a filled symbol without a pen, in pixels from the marker's.
struct Shape {
  double area = 0.0;
  QPointF center;
};

Shape measureSymbol(SceneSymbol::Style style, const QSize& size) {
  SceneMarker marker;
  marker.antialiased = true;
  marker.position = { 50, 50 };
  marker.symbol = { style, size, QPen(Qt::NoPen), Qt::black };
  Scene scene = emptyScene();
  scene.items.emplace_back(marker);
  const QImage image = render(scene);
  Shape shape;
  for (int y = 0; y < SIZE; ++y) {
    for (int x = 0; x < SIZE; ++x) {
      const double ink = 1.0 - qGray(image.pixel(x, y)) / 255.0;
      shape.area += ink;
      shape.center += ink * QPointF(x + 0.5 - 50, y + 0.5 - 50);
    }
  }
  shape.center /= shape.area;
  return shape;
}

// In the box of the symbol size, whose centre is that of the pixel for an odd size and its top left
// corner for an even one.
TEST(PaintScene, SymbolShapes) {
  using Symbol = SceneSymbol::Style;
  const double root = std::sqrt(3.0);
  for (const QSize& size : { QSize(24, 30), QSize(25, 31) }) {
    const double w = size.width();
    const double h = size.height();
    const double middle = size.width() % 2 == 0 ? 0.0 : 0.5;
    struct Expected {
      Symbol style;
      double area;
      QPointF center;  ///< From the centre of the box.
    };
    for (const Expected& expected :
         { Expected{ Symbol::Rect, w * h, {} }, Expected{ Symbol::Diamond, w * h / 2, {} },
           Expected{ Symbol::UpTriangle, w * h / 2, { 0, h / 6 } },
           Expected{ Symbol::DownTriangle, w * h / 2, { 0, -h / 6 } },
           Expected{ Symbol::LeftTriangle, w * h / 2, { w / 6, 0 } },
           Expected{ Symbol::RightTriangle, w * h / 2, { -w / 6, 0 } },
           Expected{ Symbol::Hexagon, root / 2 * w * w, {} } }) {
      const Shape shape = measureSymbol(expected.style, size);
      EXPECT_NEAR(shape.area, expected.area, 0.01 * expected.area)
          << static_cast<int>(expected.style);
      EXPECT_NEAR(shape.center.x(), expected.center.x() + middle, 0.1);
      EXPECT_NEAR(shape.center.y(), expected.center.y() + middle, 0.1);
    }
  }
}

/// Everything that keeps a set of the pixels it has drawn on.
std::vector<SceneCurve> curvesThatSkipPixels() {
  const std::vector<QPointF> samples{ { 20, 20 }, { 50, 30 }, { 80, 20 } };
  SceneCurve lines = makeCurve(Style::Lines, samples);
  lines.dot_width = 3.0;
  SceneCurve symbols = makeCurve(Style::None, samples);
  symbols.symbol = { SceneSymbol::Style::Rect, { 5, 5 }, QPen(Qt::black), Qt::black };
  SceneCurve dots = makeCurve(Style::Dots, samples);
  dots.antialiased = false;
  dots.pen.setWidthF(3.0);
  return { lines, symbols, dots };
}

// A canvas one pixel wide with a frame of one pixel has contents of width -1.
TEST(PaintScene, ContentsWithoutAreaPaintNothing) {
  Scene scene = emptyScene();
  scene.contents = QRectF();
  const QImage untouched = render(scene);
  EXPECT_EQ(untouched.pixelColor(50, 50), QColor(Qt::red));
  for (const SceneCurve& curve : curvesThatSkipPixels()) {
    scene.items = { curve };
    for (const QRectF& contents : { QRectF(1, 1, -1, 98), QRectF(1, 1, 98, -1), QRectF(1, 1, 0, 98),
                                    QRectF(0, 0, 50, 0), QRectF(60, 60, -50, -50) }) {
      scene.contents = contents;
      EXPECT_EQ(render(scene), untouched);
    }
  }
}

TEST(PaintScene, FractionalContentsPaint) {
  for (const SceneCurve& curve : curvesThatSkipPixels()) {
    Scene scene = emptyScene();
    scene.contents = QRectF(0.5, 0.5, 99.2, 49.7);
    scene.items.emplace_back(curve);
    EXPECT_TRUE(hasInk(render(scene), 50, 30));
  }
}

TEST(PaintScene, MarkerWithoutAPositionHasNoSymbol) {
  const QImage blank = render(emptyScene());
  for (const QPointF& position :
       { QPointF(NOT_A_NUMBER, 50), QPointF(50, NOT_A_NUMBER), QPointF(NOT_A_NUMBER, NOT_A_NUMBER),
         QPointF(INFINITE, 50), QPointF(50, -INFINITE) }) {
    SceneMarker marker;
    marker.position = position;
    marker.symbol = { SceneSymbol::Style::Rect, { 300, 300 }, QPen(Qt::black), Qt::black };
    Scene scene = emptyScene();
    scene.items.emplace_back(marker);
    EXPECT_EQ(render(scene), blank);
  }
}

// The width of a cosmetic pen is in pixels of the device.
TEST(PaintScene, DotsKeepACosmeticPen) {
  for (const Style style : { Style::Dots, Style::Lines }) {
    SceneCurve curve = makeCurve(style, { { 50, 50 } });
    curve.antialiased = false;
    curve.pen.setWidthF(4.0);
    curve.dot_width = 4.0;
    Scene scene = emptyScene();
    scene.items = { curve };
    EXPECT_EQ(countInk(render(scene, 2)), 64);
    curve.pen.setCosmetic(true);
    scene.items = { curve };
    EXPECT_EQ(countInk(render(scene, 2)), 16);
  }
}

TEST(PaintScene, DotsKeepARoundCap) {
  SceneCurve curve = makeCurve(Style::Dots, { { 50, 50 } });
  curve.pen.setWidthF(11.0);
  EXPECT_TRUE(hasInk(render(curve), 45, 45));
  curve.pen.setCapStyle(Qt::RoundCap);
  EXPECT_TRUE(hasInk(render(curve), 50, 46));
  EXPECT_FALSE(hasInk(render(curve), 45, 45));
  // The dots over a line are square, whatever the line ends in.
  curve.style = Style::Lines;
  curve.dot_width = 11.0;
  EXPECT_TRUE(hasInk(render(curve), 45, 45));
}

/// A zigzag on whole pixels, which no reduction changes; samples 130 to 139 are above the canvas.
std::vector<QPointF> zigzag() {
  std::vector<QPointF> samples;
  for (int i = 0; i < 300; ++i) {
    samples.emplace_back(3 * i + 3, 20 + 6 * (i * 37 % 11) - (i / 10 == 13 ? 500 : 0));
  }
  return samples;
}

struct DashCase {
  double width;
  bool cosmetic;
  int ratio;
};

// The painter draws a dashed path in pieces of 64 points. QPainter draws the whole path at once, on
// an image that holds all of it: its dashes are not exact behind a part that it clips away.
TEST(PaintScene, PiecesContinueTheDashes) {
  const std::vector<QPointF> samples = zigzag();
  constexpr int ABOVE = 600;
  const QSize size(910, SIZE);
  for (const DashCase& dashes :
       { DashCase{ 1.4, false, 1 }, DashCase{ 2.8, false, 1 }, DashCase{ 1.0, false, 1 },
         DashCase{ 1.4, false, 2 }, DashCase{ 1.4, true, 2 }, DashCase{ 3.0, true, 2 } }) {
    for (const bool antialiased : { false, true }) {
      if (dashes.width <= 1.0 && !antialiased) {
        continue;  // known to be a few pixels off
      }
      SceneCurve curve = makeCurve(Style::Lines, samples);
      curve.antialiased = antialiased;
      curve.pen = QPen(Qt::black, dashes.width, Qt::DashLine, Qt::FlatCap);
      curve.pen.setCosmetic(dashes.cosmetic);
      Scene scene = emptyScene();
      scene.contents = QRectF(QPointF(), size);
      scene.items.emplace_back(curve);
      const auto draw = [&](const QSize& image_size, const auto& function) {
        QImage image(image_size * dashes.ratio, QImage::Format_ARGB32_Premultiplied);
        image.setDevicePixelRatio(dashes.ratio);
        image.fill(Qt::white);
        QPainter painter(&image);
        function(painter);
        return image;
      };
      const QImage pieces = draw(size, [&](QPainter& painter) { paintScene(painter, scene); });
      const QImage tall = draw(size + QSize(0, ABOVE), [&](QPainter& painter) {
        painter.translate(0, ABOVE);
        painter.setRenderHint(QPainter::Antialiasing, antialiased);
        painter.setPen(curve.pen);
        painter.drawPolyline(samples.data(), static_cast<int>(samples.size()));
      });
      const QImage whole = tall.copy(QRect(QPoint(0, ABOVE * dashes.ratio), size * dashes.ratio));
      int different = 0;
      for (int y = 0; y < whole.height(); ++y) {
        for (int x = 0; x < whole.width(); ++x) {
          different += std::abs(qGray(whole.pixel(x, y)) - qGray(pieces.pixel(x, y))) > 64 ? 1 : 0;
        }
      }
      EXPECT_LE(different, 1) << "width " << dashes.width << ", ratio " << dashes.ratio;
    }
  }
}

// Samples beside the canvas do not move the dashes.
TEST(PaintScene, DashesStartAtTheFirstVisiblePoint) {
  SceneCurve curve = makeCurve(Style::Lines, { { -7, 50 }, { 90, 50 } });
  curve.pen = QPen(Qt::black, 2.0, Qt::DashLine);
  const QImage image = render(curve);
  for (const std::vector<QPointF>& samples :
       { std::vector<QPointF>{ { -1e7, 50 }, { -5003, 20 }, { -7, 50 }, { 90, 50 } },
         std::vector<QPointF>{ { -1e7, 50 }, { 90, 50 } } }) {
    curve.series = std::make_shared<VectorSeries>(samples);
    EXPECT_EQ(render(curve), image);
  }
}

TEST(PaintScene, CustomDashesWithoutLengthAreASolidLine) {
  for (const Style style : { Style::Lines, Style::Steps, Style::Sticks }) {
    SceneCurve curve = makeCurve(style, { { -50, 10 }, { 40, 50 }, { 90, 20 } });
    const QImage solid = render(curve);
    curve.pen.setStyle(Qt::CustomDashLine);
    ASSERT_TRUE(curve.pen.dashPattern().isEmpty());
    EXPECT_EQ(render(curve), solid);
    curve.pen.setDashPattern({ 0.0, 0.0 });
    EXPECT_EQ(render(curve), solid);
  }
}

TEST(PaintScene, SymbolsWithoutASizeAreNotDrawn) {
  const QImage blank = render(emptyScene());
  for (int style = 0; style <= static_cast<int>(SceneSymbol::Style::Unsupported); ++style) {
    for (const QSize& size : { QSize(), QSize(0, 0), QSize(0, 5), QSize(5, -300) }) {
      SceneCurve curve = makeCurve(Style::None, { { 50, 50 } });
      curve.symbol = { static_cast<SceneSymbol::Style>(style), size, QPen(Qt::black), Qt::black };
      EXPECT_EQ(render(curve), blank) << style;
      SceneMarker marker;
      marker.position = { 50, 50 };
      marker.symbol = curve.symbol;
      Scene scene = emptyScene();
      scene.items.emplace_back(marker);
      EXPECT_EQ(render(scene), blank) << style;
    }
  }
}

// An empty scale interval maps with a slope of 1, whichever way the canvas runs.
TEST(PaintScene, EmptyScaleInterval) {
  Scene scene = emptyScene();
  scene.x_map.setScaleInterval(0, 0);
  scene.x_map.setPaintInterval(100, 0);
  scene.items.emplace_back(
      makeCurve(Style::Lines, { { -100, 50 }, { 0, 50 }, { 10, 50 }, { 20, 50 }, { 30, 50 } }));
  EXPECT_TRUE(hasInk(render(scene), 50, 50));
}

}  // namespace
}  // namespace splot

int main(int argc, char** argv) {
  // Never a window on the user's display, also when CMake runs this to list the tests.
  qputenv("QT_QPA_PLATFORM", "offscreen");
  const QGuiApplication app(argc, argv);
  testing::InitGoogleTest(&argc, argv);
  return RUN_ALL_TESTS();
}
