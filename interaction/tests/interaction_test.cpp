// SPDX-License-Identifier: Apache-2.0
#include <gtest/gtest.h>

#include <QApplication>
#include <QCursor>
#include <QKeyEvent>
#include <QMouseEvent>
#include <QPainter>
#include <QWheelEvent>
#include <QWidget>

#include <cmath>
#include <utility>
#include <vector>

#include "splot/interaction/magnifier.h"
#include "splot/interaction/panner.h"
#include "splot/interaction/zoomer.h"

namespace splot {
namespace {

/// 100 x 100 pixels that show X 0..100 and Y 0..100, Y upwards: one unit per pixel.
class FakeView : public PlotView {
public:
  FakeView() {
    canvas_->resize(100, 100);
    canvas_->show();
    replot();
    replots = 0;
  }
  ~FakeView() override {
    delete canvas_;
  }

  QWidget* canvas() const override {
    return canvas_;
  }
  ScaleMap scaleMap(Axis axis) const override {
    return axis == X_AXIS ? x_ : y_;
  }
  void setRange(Axis axis, double v1, double v2) override {
    pending_[axis] = { v1, v2 };
    if (auto_replot_) {
      replot();
    }
  }
  bool autoReplot() const override {
    return auto_replot_;
  }
  void setAutoReplot(bool on) override {
    auto_replot_ = on;
  }
  void replot() override {
    ++replots;
    x_.setScaleInterval(pending_[X_AXIS].first, pending_[X_AXIS].second);
    x_.setPaintInterval(0.0, canvas_->width());
    y_.setScaleInterval(pending_[Y_AXIS].first, pending_[Y_AXIS].second);
    y_.setPaintInterval(canvas_->height(), 0.0);
  }

  void show(double x1, double x2, double y1, double y2) {
    pending_[X_AXIS] = { x1, x2 };
    pending_[Y_AXIS] = { y1, y2 };
    replot();
    replots = 0;
  }
  QRectF rect() const {
    return { QPointF(x_.s1(), y_.s1()), QPointF(x_.s2(), y_.s2()) };
  }
  /// The canvas the tools move to when it is replaced.
  void setCanvas(QWidget* canvas) {
    delete canvas_;
    canvas_ = canvas;
    canvas_->resize(100, 100);
    canvas_->show();
  }

  int replots = 0;

private:
  QWidget* canvas_ = new QWidget();
  std::pair<double, double> pending_[2] = { { 0.0, 100.0 }, { 0.0, 100.0 } };
  ScaleMap x_;
  ScaleMap y_;
  bool auto_replot_ = false;
};

class InteractionTest : public testing::Test {
protected:
  void mouse(QEvent::Type type, QPoint pos, Qt::MouseButton button = Qt::NoButton,
             Qt::KeyboardModifiers modifiers = Qt::NoModifier) {
    QMouseEvent event(type, pos, view.canvas()->mapToGlobal(pos), button, button, modifiers);
    QCoreApplication::sendEvent(view.canvas(), &event);
  }
  void press(QPoint pos, Qt::MouseButton button = Qt::LeftButton,
             Qt::KeyboardModifiers modifiers = Qt::NoModifier) {
    mouse(QEvent::MouseButtonPress, pos, button, modifiers);
  }
  void move(QPoint pos) {
    mouse(QEvent::MouseMove, pos);
  }
  void release(QPoint pos, Qt::MouseButton button = Qt::LeftButton,
               Qt::KeyboardModifiers modifiers = Qt::NoModifier) {
    mouse(QEvent::MouseButtonRelease, pos, button, modifiers);
  }
  void drag(QPoint from, QPoint to, Qt::MouseButton button = Qt::LeftButton,
            Qt::KeyboardModifiers modifiers = Qt::NoModifier) {
    press(from, button, modifiers);
    move(to);
    release(to, button, modifiers);
  }
  void wheel(QPoint delta, Qt::KeyboardModifiers modifiers = Qt::NoModifier) {
    const QPoint pos(50, 50);
    QWheelEvent event(pos, view.canvas()->mapToGlobal(pos), {}, delta, Qt::NoButton, modifiers,
                      Qt::NoScrollPhase, false);
    QCoreApplication::sendEvent(view.canvas(), &event);
  }
  void key(int code, Qt::KeyboardModifiers modifiers = Qt::NoModifier) {
    QKeyEvent event(QEvent::KeyPress, code, modifiers);
    QCoreApplication::sendEvent(view.canvas(), &event);
  }
  void interrupt() {
    for (const QEvent::Type type : { QEvent::Leave, QEvent::WindowDeactivate }) {
      QEvent event(type);
      QCoreApplication::sendEvent(view.canvas(), &event);
    }
    QFocusEvent focus_out(QEvent::FocusOut);
    QCoreApplication::sendEvent(view.canvas(), &focus_out);
  }
  int overlays() const {
    int count = 0;
    for (const QObject* child : view.canvas()->children()) {
      count += child->isWidgetType() ? 1 : 0;
    }
    return count;
  }
  void expectRect(double x1, double x2, double y1, double y2) const {
    const QRectF rect = view.rect();
    EXPECT_NEAR(rect.left(), x1, 1e-9);
    EXPECT_NEAR(rect.right(), x2, 1e-9);
    EXPECT_NEAR(rect.top(), y1, 1e-9);
    EXPECT_NEAR(rect.bottom(), y2, 1e-9);
  }

  FakeView view;
};

class ZoomerTest : public InteractionTest {
protected:
  ZoomerTest() {
    QObject::connect(&zoomer, &Zoomer::zoomed,
                     [this](const QRectF& rect) { zoomed.push_back(rect); });
  }

  Zoomer& zoomer = *new Zoomer(&view);
  std::vector<QRectF> zoomed;
};

TEST_F(ZoomerTest, DragZoomsToTheRectangle) {
  press({ 20, 30 });
  move({ 60, 80 });
  EXPECT_EQ(overlays(), 2) << "the rubber band and the tracker";
  EXPECT_EQ(view.replots, 0);
  release({ 60, 80 });
  expectRect(20, 60, 20, 70);
  EXPECT_EQ(view.replots, 1);
  EXPECT_EQ(overlays(), 0);
  ASSERT_EQ(zoomed.size(), 1U);
  EXPECT_EQ(zoomed[0], QRectF(20, 20, 40, 50));
}

TEST_F(ZoomerTest, StackAndBase) {
  drag({ 10, 10 }, { 90, 90 });
  const QRectF first = zoomer.zoomStack().at(1);
  drag({ 20, 20 }, { 60, 60 });
  const QRectF second = zoomer.zoomStack().at(2);
  ASSERT_EQ(zoomer.zoomStack().size(), 3);
  EXPECT_EQ(zoomer.zoomBase(), QRectF(0, 0, 100, 100));

  release({ 5, 5 }, Qt::MiddleButton);
  EXPECT_EQ(view.rect(), first);
  release({ 5, 5 }, Qt::MiddleButton, Qt::ShiftModifier);
  EXPECT_EQ(view.rect(), second);
  zoomer.zoom(+7);
  EXPECT_EQ(zoomed.size(), 4U) << "zoomed() without a change";
  release({ 5, 5 }, Qt::RightButton);
  expectRect(0, 100, 0, 100);
  EXPECT_EQ(zoomer.zoomStack().size(), 3) << "walking the stack must keep it";
  key(Qt::Key_Plus);
  EXPECT_EQ(view.rect(), first);
  drag({ 30, 30 }, { 60, 70 });
  EXPECT_EQ(zoomer.zoomStack().size(), 3) << "a new zoom replaces the ones after it";
  EXPECT_EQ(zoomer.zoomRectIndex(), 2);
  key(Qt::Key_Minus);
  EXPECT_EQ(view.rect(), first);
  key(Qt::Key_Escape);
  EXPECT_EQ(zoomer.zoomRectIndex(), 0);

  view.setRange(PlotView::X_AXIS, -5, 5);
  zoomer.setZoomBase(false);
  EXPECT_EQ(zoomer.zoomBase(), QRectF(0, 0, 100, 100)) << "the new range is still pending";
  zoomer.setZoomBase(true);
  EXPECT_EQ(zoomer.zoomBase(), QRectF(-5, 0, 10, 100));
  EXPECT_EQ(zoomer.zoomStack().size(), 1);
}

TEST_F(ZoomerTest, ASlotMayResetTheBaseBeforeAnotherReadsTheRectangle) {
  drag(QPoint(20, 20), QPoint(60, 70));
  const QRectF base = zoomer.zoomStack().first();
  QRectF seen;
  QObject::connect(&zoomer, &Zoomer::zoomed, [this](const QRectF&) {
    view.show(1000.0, 2000.0, 0.0, 100.0);
    zoomer.setZoomBase(false);  // replaces the stack the signal was emitted from
  });
  QObject::connect(&zoomer, &Zoomer::zoomed, [&seen](const QRectF& rect) { seen = rect; });
  zoomer.zoom(0);
  EXPECT_EQ(seen, base);
}

TEST_F(ZoomerTest, SmallSelections) {
  drag({ 50, 50 }, { 50, 50 });
  EXPECT_TRUE(zoomed.empty()) << "a click";
  EXPECT_EQ(view.replots, 0);
  drag({ 50, 50 }, { 53, 52 });
  ASSERT_EQ(zoomed.size(), 1U);
  EXPECT_NEAR(zoomed[0].width(), 10.0, 1e-9) << "11 pixels, from the first to the last";
}

TEST_F(ZoomerTest, MinimumSizeGrowsTheSelectionAndThenStopsIt) {
  class Limited : public Zoomer {
  public:
    using Zoomer::Zoomer;
    QSizeF minZoomSize() const override {
      return { 40, 40 };
    }
  };
  zoomer.setEnabled(false);
  Limited limited(&view);
  drag({ 40, 40 }, { 60, 60 });
  expectRect(30, 70, 20 + 10, 60 + 10);
  press({ 10, 10 });
  move({ 90, 90 });
  EXPECT_EQ(overlays(), 0) << "the view is already as small as allowed";
  release({ 90, 90 });
  EXPECT_EQ(limited.zoomStack().size(), 2);
}

TEST_F(ZoomerTest, InvertedAxisStaysInverted) {
  view.show(100, 0, 0, 100);
  zoomer.setZoomBase(false);
  drag({ 20, 30 }, { 60, 80 });
  EXPECT_NEAR(view.scaleMap(PlotView::X_AXIS).s1(), 80, 1e-9);
  EXPECT_NEAR(view.scaleMap(PlotView::X_AXIS).s2(), 40, 1e-9);
}

TEST_F(ZoomerTest, ModifiersMustMatch) {
  drag({ 20, 30 }, { 60, 80 }, Qt::LeftButton, Qt::ControlModifier);
  EXPECT_TRUE(zoomed.empty());
  zoomer.setMousePattern(Zoomer::MouseSelect1, Qt::LeftButton, Qt::ControlModifier);
  drag({ 20, 30 }, { 60, 80 });
  EXPECT_TRUE(zoomed.empty());
  drag({ 20, 30 }, { 60, 80 }, Qt::LeftButton, Qt::ControlModifier);
  EXPECT_EQ(zoomed.size(), 1U);
}

TEST_F(ZoomerTest, ReleaseWithoutAPress) {
  release({ 60, 80 });
  move({ 10, 10 });
  release({ 10, 10 });
  EXPECT_TRUE(zoomed.empty());
  EXPECT_EQ(overlays(), 0);
}

TEST_F(ZoomerTest, EscapeAbandonsTheSelection) {
  press({ 20, 30 });
  move({ 60, 80 });
  key(Qt::Key_Escape);
  EXPECT_EQ(overlays(), 0);
  EXPECT_FALSE(view.canvas()->hasMouseTracking());
  release({ 60, 80 });
  EXPECT_TRUE(zoomed.empty());
}

TEST_F(ZoomerTest, LeaveAndFocusLossKeepTheSelection) {
  press({ 20, 30 });
  move({ 60, 80 });
  interrupt();
  EXPECT_EQ(overlays(), 1) << "the rubber band; the tracker needs the cursor";
  release({ 60, 80 });
  expectRect(20, 60, 20, 70);
}

TEST_F(ZoomerTest, ResizeKeepsThePlaceOfTheSelection) {
  press({ 20, 30 });
  move({ 60, 80 });
  view.canvas()->resize(200, 100);
  view.replot();
  release({ 120, 80 });
  ASSERT_EQ(zoomed.size(), 1U);
  EXPECT_NEAR(zoomed[0].left(), 20, 1e-9);
}

TEST_F(ZoomerTest, Disabled) {
  zoomer.setEnabled(false);
  EXPECT_FALSE(zoomer.isEnabled());
  drag({ 20, 30 }, { 60, 80 });
  EXPECT_TRUE(zoomed.empty());
  zoomer.setEnabled(true);
  press({ 20, 30 });
  zoomer.setEnabled(false);
  EXPECT_EQ(overlays(), 0);
}

TEST_F(ZoomerTest, FollowsAReplacedCanvas) {
  auto* canvas = new QWidget();
  zoomer.setEnabled(false);
  zoomer.setParent(canvas);
  view.setCanvas(canvas);
  zoomer.setEnabled(true);
  drag({ 20, 30 }, { 60, 80 });
  expectRect(20, 60, 20, 70);
}

class TrackerTest : public InteractionTest {
protected:
  class OpenZoomer : public Zoomer {
  public:
    using Zoomer::trackerRect;
    using Zoomer::trackerText;
    using Zoomer::Zoomer;
  };

  /// Two units per pixel in X, one in Y; the canvas has room for the text on every side.
  TrackerTest() {
    view.canvas()->resize(500, 400);
    view.show(0, 1000, 0, 400);
  }
  const QWidget* tracker() const {
    return view.canvas()->findChild<QWidget*>(QStringLiteral("splotTracker"));
  }

  OpenZoomer& zoomer = *new OpenZoomer(&view);
};

TEST_F(TrackerTest, TextFollowsTheCursorOutsideTheRubberBand) {
  EXPECT_TRUE(zoomer.isTrackerEnabled());
  move({ 200, 200 });
  EXPECT_EQ(tracker(), nullptr) << "no selection";
  press({ 200, 200 });
  ASSERT_NE(tracker(), nullptr);
  EXPECT_EQ(zoomer.trackerText(), "400.0000, 200.0000");
  EXPECT_EQ(zoomer.trackerRect().bottomLeft(), QPoint(205, 194)) << "above, to the right";

  move({ 250, 230 });
  EXPECT_EQ(zoomer.trackerText(), "500.0000, 170.0000");
  EXPECT_EQ(zoomer.trackerRect().topLeft(), QPoint(255, 235));
  move({ 170, 230 });
  EXPECT_EQ(zoomer.trackerRect().topRight(), QPoint(164, 235));
  move({ 170, 150 });
  EXPECT_EQ(zoomer.trackerRect().bottomRight(), QPoint(164, 144));
  move({ 250, 150 });
  EXPECT_EQ(zoomer.trackerRect().bottomLeft(), QPoint(255, 144));

  release({ 250, 150 });
  EXPECT_EQ(tracker(), nullptr);
  EXPECT_TRUE(zoomer.trackerRect().isEmpty());
}

TEST_F(TrackerTest, TextStaysInTheCanvas) {
  press({ 200, 200 });
  move({ 499, 399 });
  EXPECT_EQ(zoomer.trackerRect().bottomRight(), QPoint(494, 394));
  move({ 0, 0 });
  EXPECT_EQ(zoomer.trackerRect().topLeft(), QPoint(5, 5));
  move({ 500, 100 });
  EXPECT_EQ(tracker(), nullptr) << "the cursor is outside";
  move({ 300, 100 });
  EXPECT_NE(tracker(), nullptr);
  view.canvas()->resize(20, 10);
  EXPECT_EQ(zoomer.trackerRect().topLeft(), QPoint(5, 5)) << "too small: the text begins inside";
}

TEST_F(TrackerTest, SwitchedOff) {
  press({ 200, 200 });
  zoomer.setTrackerPen(Qt::NoPen);
  EXPECT_EQ(tracker(), nullptr);
  zoomer.setTrackerPen(QPen(Qt::red));
  EXPECT_NE(tracker(), nullptr);
  zoomer.setTrackerEnabled(false);
  EXPECT_EQ(tracker(), nullptr);
  zoomer.setTrackerEnabled(true);
  EXPECT_NE(tracker(), nullptr);
  key(Qt::Key_Escape);
  EXPECT_EQ(tracker(), nullptr);
}

TEST_F(TrackerTest, PaintsWithItsPenAndTheRangesOfNow) {
  const auto red_box = [this]() {
    const QImage image = view.canvas()->grab().toImage();
    QRect box;
    for (int y = 0; y < image.height(); ++y) {
      for (int x = 0; x < image.width(); ++x) {
        const QColor color = image.pixelColor(x, y);
        if (color.red() > color.green() + 60) {
          box |= QRect(x, y, 1, 1);
        }
      }
    }
    return box;
  };
  zoomer.setTrackerPen(QPen(Qt::red));
  press({ 200, 200 });
  move({ 250, 230 });
  const QRect before = red_box();
  EXPECT_FALSE(before.isEmpty());
  EXPECT_TRUE(zoomer.trackerRect().contains(before));
  view.show(1e6, 2e6, 0, 400);  // A longer text, without a mouse move.
  const QRect after = red_box();
  EXPECT_GT(after.width(), before.width());
  EXPECT_TRUE(zoomer.trackerRect().contains(after));
}

class PannerTest : public InteractionTest {
protected:
  class RecordingPanner : public Panner {
  public:
    using Panner::Panner;
    void moveCanvas(int dx, int dy) override {
      moves.emplace_back(dx, dy);
      Panner::moveCanvas(dx, dy);
    }
    QPixmap grab() const override {
      ++grabs;
      return Panner::grab();
    }
    std::vector<QPoint> moves;
    mutable int grabs = 0;
  };

  RecordingPanner& panner = *new RecordingPanner(&view);
};

TEST_F(PannerTest, DragMovesTheRangesOnRelease) {
  press({ 20, 30 });
  move({ 30, 60 });
  EXPECT_EQ(overlays(), 1);
  EXPECT_EQ(view.replots, 0);
  release({ 30, 60 });
  expectRect(-10, 90, 30, 130);
  EXPECT_EQ(view.replots, 1);
  EXPECT_EQ(panner.grabs, 1);
  EXPECT_EQ(overlays(), 0);
}

TEST_F(PannerTest, TriggerNeedsTheExactModifiers) {
  panner.setMouseButton(Qt::LeftButton, Qt::ControlModifier);
  drag({ 20, 30 }, { 30, 60 });
  drag({ 20, 30 }, { 30, 60 }, Qt::LeftButton, Qt::ControlModifier | Qt::ShiftModifier);
  drag({ 20, 30 }, { 30, 60 }, Qt::MiddleButton, Qt::ControlModifier);
  EXPECT_TRUE(panner.moves.empty());
  drag({ 20, 30 }, { 30, 60 }, Qt::LeftButton, Qt::ControlModifier);
  EXPECT_EQ(panner.moves, std::vector<QPoint>({ { 10, 30 } }));

  Qt::MouseButton button = Qt::NoButton;
  Qt::KeyboardModifiers modifiers;
  panner.getMouseButton(button, modifiers);
  EXPECT_EQ(button, Qt::LeftButton);
  EXPECT_EQ(modifiers, Qt::ControlModifier);
}

TEST_F(PannerTest, NothingMovesWithoutADrag) {
  release({ 60, 80 });
  drag({ 20, 30 }, { 20, 30 });
  EXPECT_TRUE(panner.moves.empty());
  EXPECT_EQ(view.replots, 0);
}

TEST_F(PannerTest, ReleaseOutsideTheCanvasCounts) {
  press({ 20, 30 });
  interrupt();
  release({ 220, 30 });
  EXPECT_EQ(panner.moves, std::vector<QPoint>({ { 200, 0 } }));
}

TEST_F(PannerTest, EscapeAndDisablingAbandonTheDrag) {
  press({ 20, 30 });
  key(Qt::Key_Escape);
  EXPECT_EQ(overlays(), 0);
  release({ 60, 80 });
  press({ 20, 30 });
  panner.setEnabled(false);
  EXPECT_EQ(overlays(), 0);
  panner.setEnabled(true);
  release({ 60, 80 });
  EXPECT_TRUE(panner.moves.empty());
}

class MagnifierTest : public InteractionTest {
protected:
  class RecordingMagnifier : public Magnifier {
  public:
    using Magnifier::Magnifier;
    void rescale(double factor) override {
      factors.push_back(factor);
      Magnifier::rescale(factor);
    }
    std::vector<double> factors;
  };

  RecordingMagnifier& magnifier = *new RecordingMagnifier(&view);
};

TEST_F(MagnifierTest, WheelFactorAndDirection) {
  wheel({ 0, 120 });
  wheel({ 0, -120 });
  wheel({ 0, -240 });
  wheel({ 0, 60 });
  wheel({ -120, 60 });
  ASSERT_EQ(magnifier.factors.size(), 5U);
  EXPECT_DOUBLE_EQ(magnifier.factors[0], 1.0 / 0.9);
  EXPECT_DOUBLE_EQ(magnifier.factors[1], 0.9);
  EXPECT_DOUBLE_EQ(magnifier.factors[2], 0.9 * 0.9);
  EXPECT_DOUBLE_EQ(magnifier.factors[3], 1.0 / std::sqrt(0.9));
  EXPECT_DOUBLE_EQ(magnifier.factors[4], 0.9) << "the larger of the two directions counts";
}

TEST_F(MagnifierTest, RescalesAboutTheCentre) {
  magnifier.rescale(0.5);
  expectRect(25, 75, 25, 75);
  EXPECT_EQ(view.replots, 1);
  magnifier.rescale(1.0);
  magnifier.rescale(0.0);
  EXPECT_EQ(view.replots, 1);
  magnifier.rescale(-2.0);
  expectRect(0, 100, 0, 100);
}

TEST_F(MagnifierTest, ModifiersAndEnabled) {
  wheel({ 0, 120 }, Qt::ControlModifier);
  magnifier.setEnabled(false);
  wheel({ 0, 120 });
  EXPECT_TRUE(magnifier.factors.empty());
}

TEST_F(MagnifierTest, Keys) {
  magnifier.setZoomInKey(Qt::Key_Plus, Qt::ControlModifier);
  magnifier.setZoomOutKey(Qt::Key_Minus, Qt::ControlModifier);
  key(Qt::Key_Plus);
  EXPECT_TRUE(magnifier.factors.empty());
  key(Qt::Key_Plus, Qt::ControlModifier);
  key(Qt::Key_Minus, Qt::ControlModifier);
  EXPECT_EQ(magnifier.factors, std::vector<double>({ 0.9, 1.0 / 0.9 }));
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
