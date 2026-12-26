// SPDX-License-Identifier: Apache-2.0
#include <gtest/gtest.h>

#include <QApplication>
#include <QImage>
#include <QPainter>
#include <QPointer>
#include <QSignalSpy>
#include <QTest>
#include <QWheelEvent>

#include <memory>
#include <vector>

#include "splot/interaction/magnifier.h"
#include "splot/interaction/panner.h"
#include "splot/interaction/zoomer.h"
#include "splot/plot/plot.h"
#include "splot/plot/raster_canvas.h"

namespace splot {
namespace {

constexpr auto X = PlotView::X_AXIS;
constexpr auto Y = PlotView::Y_AXIS;

void processEvents() {
  for (int i = 0; i < 5; ++i) {
    QCoreApplication::sendPostedEvents();
    QCoreApplication::processEvents();
  }
}

/// A canvas that is not a RasterCanvas, as PlotJuggler's GPU canvas.
class SlotCanvas : public QWidget {
  Q_OBJECT

public:
  int replots = 0;

public slots:
  void replot() {
    ++replots;
  }
};

class LoggingPlot : public Plot {
public:
  QStringList log;

protected:
  void beforeCanvasPaint() override {
    log << QStringLiteral("hook, canvas ") + QString::number(canvas()->width());
  }
};

/// 640 x 400, on the offscreen platform, with a range on each axis.
template <typename PlotType = Plot>
std::unique_ptr<PlotType> shownPlot() {
  auto plot = std::make_unique<PlotType>();
  plot->resize(640, 400);
  plot->setRange(X, 0.0, 100.0);
  plot->setRange(Y, -1.0, 1.0);
  plot->show();
  plot->replot();
  processEvents();
  return plot;
}

TEST(Plot, RangeIsPendingUntilUpdateAxes) {
  const auto plot = shownPlot();
  plot->setRange(X, 5.0, 7.0);
  EXPECT_EQ(plot->division(X).upper, 100.0);
  EXPECT_EQ(plot->scaleMap(X).s2(), 100.0);
  plot->updateAxes();
  EXPECT_EQ(plot->division(X).lower, 5.0);
  EXPECT_EQ(plot->division(X).upper, 7.0);
  EXPECT_EQ(plot->scaleMap(X).s2(), 7.0);
}

TEST(Plot, StepHintPlacesTheMajorTicks) {
  const auto plot = shownPlot();
  plot->setRange(Y, 0.0, 10.0, 5.0);
  plot->replot();
  EXPECT_EQ(plot->division(Y).major, (std::vector<double>{ 0.0, 5.0, 10.0 }));
}

TEST(Plot, NotifiesOnlyChangedDivisions) {
  const auto plot = shownPlot();
  const QSignalSpy spy(plot.get(), &Plot::divisionChanged);
  plot->setRange(X, 0.0, 100.0);
  plot->replot();
  EXPECT_EQ(spy.size(), 0);
  plot->setRange(X, 0.0, 50.0);
  EXPECT_EQ(spy.size(), 0);
  plot->replot();
  plot->replot();
  EXPECT_EQ(spy.size(), 1);
}

TEST(Plot, AutoReplotAppliesARangeAtOnce) {
  const auto plot = shownPlot();
  EXPECT_FALSE(plot->autoReplot());
  plot->setAutoReplot(true);
  plot->setRange(X, 1.0, 2.0);
  EXPECT_EQ(plot->division(X).upper, 2.0);
  EXPECT_TRUE(plot->autoReplot());
}

TEST(Plot, ReplotOrder) {
  const auto plot = shownPlot<LoggingPlot>();
  int paints = 0;
  auto* canvas = qobject_cast<RasterCanvas*>(plot->canvas());
  ASSERT_NE(canvas, nullptr);
  canvas->setSceneSource([&] {
    ++paints;
    plot->log << QStringLiteral("paint");
    Scene scene;
    scene.contents = canvas->contentsRect();
    return scene;
  });
  processEvents();
  plot->log.clear();
  paints = 0;
  const int old_width = canvas->width();
  QObject::connect(plot.get(), &Plot::divisionChanged, plot.get(), [&](PlotView::Axis axis) {
    plot->log << QStringLiteral("%1 y %2 x %3 canvas %4")
                     .arg(axis == X ? QStringLiteral("X") : QStringLiteral("Y"))
                     .arg(plot->division(Y).upper)
                     .arg(plot->division(X).upper)
                     .arg(canvas->width());
  });
  plot->setRange(X, 0.0, 200.0);
  plot->setRange(Y, 0.0, 5000000.0);  // wide labels: another canvas
  plot->replot();
  EXPECT_EQ(paints, 0);
  processEvents();
  const int new_width = canvas->width();
  EXPECT_NE(new_width, old_width);
  const QStringList expected{
    QStringLiteral("Y y 5e+06 x 100 canvas %1").arg(old_width),
    QStringLiteral("X y 5e+06 x 200 canvas %1").arg(old_width),
    QStringLiteral("hook, canvas %1").arg(new_width),
    QStringLiteral("paint"),
  };
  EXPECT_EQ(plot->log, expected) << plot->log.join(QStringLiteral(" | ")).toStdString();
}

TEST(Plot, SetCanvas) {
  const auto plot = shownPlot();
  const QPointer<QWidget> old = plot->canvas();
  const QRect place = old->geometry();
  auto* canvas = new SlotCanvas;
  canvas->setContentsMargins(1, 1, 1, 1);
  plot->setCanvas(canvas);
  EXPECT_TRUE(old.isNull());
  EXPECT_EQ(plot->canvas(), canvas);
  EXPECT_EQ(canvas->parentWidget(), plot.get());
  EXPECT_TRUE(canvas->isVisible());
  EXPECT_EQ(canvas->geometry(), place);
  canvas->replots = 0;
  plot->replot();
  EXPECT_EQ(canvas->replots, 1);

  plot->setCanvas(canvas);
  EXPECT_EQ(plot->canvas(), canvas);
  plot->setCanvas(new QWidget);  // without the slot
  plot->replot();
  EXPECT_EQ(plot->canvas()->geometry().left(), place.left());
}

TEST(Plot, FrameOfTheCanvasMovesTheScale) {
  const auto plot = shownPlot();
  EXPECT_EQ(plot->scaleMap(X).p1(), 1.0);
  qobject_cast<RasterCanvas*>(plot->canvas())->setFrameVisible(false);
  processEvents();
  EXPECT_EQ(plot->scaleMap(X).p1(), 0.0);
}

// A font, label or title set on the axis needs no other call.
TEST(Plot, AxisWidgetChangesTheLayout) {
  const auto plot = shownPlot();
  AxisWidget* axis = plot->axisWidget(Y);
  const int width = axis->width();
  axis->setTitle(QStringLiteral("speed"));
  processEvents();
  const int titled = axis->width();
  EXPECT_GT(titled, width);
  axis->setTitle(QString());
  processEvents();
  EXPECT_EQ(axis->width(), width);
  axis->setLabels([](double value, const ScaleDiv& div) {
    return QStringLiteral("%1 of %2 metres").arg(value).arg(div.upper);
  });
  processEvents();
  EXPECT_GT(axis->width(), width);
  axis->setLabels({});
  processEvents();
  EXPECT_EQ(axis->width(), width);
  QFont font = axis->font();
  font.setPointSize(20);
  axis->setFont(font);
  processEvents();
  EXPECT_GT(axis->width(), width);
}

TEST(Plot, HiddenAxisLeavesItsRoomToTheCanvas) {
  const auto plot = shownPlot();
  plot->setAxisVisible(Y, false);
  EXPECT_TRUE(plot->axisWidget(Y)->isHidden());
  plot->setAxisVisible(X, false);
  EXPECT_EQ(plot->canvas()->geometry(), plot->rect());
  EXPECT_EQ(plot->scaleMap(X).p1(), 1.0);
  EXPECT_EQ(plot->scaleMap(X).p2(), 638.0);
}

TEST(Plot, IsCompleteWithoutAReplot) {
  Plot plot;
  plot.setRange(X, 3.0, 4.0);
  plot.show();
  processEvents();
  EXPECT_EQ(plot.division(X).upper, 4.0);
}

struct CountedCanvas : RasterCanvas {
  CountedCanvas() {
    setSceneSource([this] {
      ++scenes;
      Scene scene;
      scene.contents = contentsRect();
      scene.background = Qt::darkGreen;
      return scene;
    });
    resize(200, 100);
    show();
    processEvents();
    scenes = 0;
  }
  int scenes = 0;
};

TEST(RasterCanvas, AsksForTheSceneOnlyWhenTheContentChanges) {
  CountedCanvas canvas;
  canvas.repaint();
  canvas.repaint(QRect(10, 10, 20, 20));
  canvas.hide();
  canvas.show();
  processEvents();
  EXPECT_EQ(canvas.scenes, 0);
  canvas.replot();
  canvas.replot();
  EXPECT_EQ(canvas.scenes, 0);  // not before the paint event
  processEvents();
  EXPECT_EQ(canvas.scenes, 1);
  canvas.resize(210, 100);
  processEvents();
  EXPECT_EQ(canvas.scenes, 2);
}

TEST(RasterCanvas, FrameAndBackground) {
  CountedCanvas canvas;
  QPalette palette = canvas.palette();
  palette.setColor(QPalette::WindowText, Qt::red);
  canvas.setPalette(palette);
  QImage image = canvas.grab().toImage();
  EXPECT_EQ(image.pixelColor(0, 50), QColor(Qt::red));
  EXPECT_EQ(image.pixelColor(199, 99), QColor(Qt::red));
  EXPECT_EQ(image.pixelColor(1, 1), QColor(Qt::darkGreen));
  EXPECT_EQ(image.pixelColor(198, 98), QColor(Qt::darkGreen));
  canvas.setFrameVisible(false);
  image = canvas.grab().toImage();
  EXPECT_EQ(image.pixelColor(0, 50), QColor(Qt::darkGreen));
}

TEST(PlotInteraction, Zoomer) {
  const auto plot = shownPlot();
  QWidget* canvas = plot->canvas();
  auto* zoomer = new Zoomer(plot.get());
  const ScaleMap x = plot->scaleMap(X);
  const ScaleMap y = plot->scaleMap(Y);
  QTest::mousePress(canvas, Qt::LeftButton, {}, { 100, 80 });
  QTest::mouseMove(canvas, { 250, 200 });
  QTest::mouseRelease(canvas, Qt::LeftButton, {}, { 250, 200 });
  EXPECT_NEAR(plot->division(X).lower, x.invTransform(100), 1e-9);
  EXPECT_NEAR(plot->division(X).upper, x.invTransform(250), 1e-9);
  EXPECT_NEAR(plot->division(Y).lower, y.invTransform(200), 1e-9);
  EXPECT_NEAR(plot->division(Y).upper, y.invTransform(80), 1e-9);
  zoomer->zoom(0);
  EXPECT_EQ(plot->division(X).upper, 100.0);
}

TEST(PlotInteraction, Panner) {
  const auto plot = shownPlot();
  QWidget* canvas = plot->canvas();
  new Panner(plot.get());
  const double shift = plot->scaleMap(X).invTransform(50) - plot->scaleMap(X).invTransform(0);
  QTest::mousePress(canvas, Qt::LeftButton, {}, { 150, 100 });
  QTest::mouseMove(canvas, { 100, 100 });
  QTest::mouseRelease(canvas, Qt::LeftButton, {}, { 100, 100 });
  EXPECT_NEAR(plot->division(X).lower, shift, 1e-9);
  EXPECT_NEAR(plot->division(X).upper, 100.0 + shift, 1e-9);
  EXPECT_EQ(plot->division(Y).upper, 1.0);
}

TEST(PlotInteraction, Magnifier) {
  const auto plot = shownPlot();
  new Magnifier(plot.get());
  QWheelEvent wheel({ 100, 100 }, plot->canvas()->mapToGlobal(QPointF(100, 100)), {}, { 0, -120 },
                    Qt::NoButton, Qt::NoModifier, Qt::NoScrollPhase, false);
  QCoreApplication::sendEvent(plot->canvas(), &wheel);
  EXPECT_NEAR(plot->division(X).lower, 5.0, 1e-9);
  EXPECT_NEAR(plot->division(X).upper, 95.0, 1e-9);
  EXPECT_NEAR(plot->division(Y).upper, 0.9, 1e-9);
}

// The tools are children of the canvas and use the plot in their destructors.
TEST(PlotInteraction, ToolsMayOutliveNothing) {
  auto plot = shownPlot();
  const QPointer<Zoomer> zoomer = new Zoomer(plot.get());
  QTest::mousePress(plot->canvas(), Qt::LeftButton, {}, { 100, 80 });
  QTest::mouseMove(plot->canvas(), { 150, 100 });
  plot.reset();
  EXPECT_TRUE(zoomer.isNull());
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

#include "plot_test.moc"
