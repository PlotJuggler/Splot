// SPDX-License-Identifier: Apache-2.0
#include "pixel_path.h"

#include <gtest/gtest.h>

#include <limits>
#include <vector>

#include "vector_series.h"

namespace splot {
namespace {

constexpr double NOT_A_NUMBER = std::numeric_limits<double>::quiet_NaN();
constexpr double INFINITE = std::numeric_limits<double>::infinity();

using Points = std::vector<QPointF>;

struct Collector {
  std::vector<Points> runs{ {} };
  void add(const QPointF& point) {
    runs.back().push_back(point);
  }
  void finish() {
    runs.emplace_back();
  }
};

template <class Stage>
Points feed(Stage& stage, const Collector& out, const Points& points) {
  for (const QPointF& point : points) {
    stage.add(point);
  }
  stage.finish();
  return out.runs.front();
}

Points mergeColumns(const Points& points) {
  Collector out;
  RunMerger<Qt::Vertical, Collector> merger(out);
  return feed(merger, out, points);
}

template <Qt::Edge EDGE>
Points clip(const Points& points) {
  Collector out;
  EdgeClipper<EDGE, Collector> clipper(QRectF(0, 0, 100, 100), out);
  return feed(clipper, out, points);
}

TEST(RoundToPixel, HalvesGoAwayFromZeroAndNothingOverflows) {
  EXPECT_EQ(roundToPixel(2.5), 3.0);
  EXPECT_EQ(roundToPixel(-2.5), -3.0);
  EXPECT_EQ(roundToPixel(0.49), 0.0);
  EXPECT_EQ(roundToPixel(-6e9), -6e9);
  EXPECT_EQ(roundToPixel(3e20), 3e20);
  EXPECT_EQ(roundToPixel(-INFINITE), -1e300);
  EXPECT_TRUE(std::isnan(roundToPixel(NOT_A_NUMBER)));
}

TEST(RunMerger, KeepsFirstExtremesAndLastOfAColumn) {
  EXPECT_EQ(mergeColumns({}), Points());
  EXPECT_EQ(mergeColumns({ { 1, 5 } }), Points({ { 1, 5 } }));
  EXPECT_EQ(mergeColumns({ { 1, 5 }, { 1, 5 }, { 1, 5 } }), Points({ { 1, 5 } }));
  EXPECT_EQ(mergeColumns({ { 1, 5 }, { 1, 9 }, { 1, 2 }, { 1, 4 }, { 1, 6 }, { 2, 6 } }),
            Points({ { 1, 5 }, { 1, 2 }, { 1, 9 }, { 1, 6 }, { 2, 6 } }));
  EXPECT_EQ(mergeColumns({ { 1, 5 }, { 1, 2 }, { 1, 9 }, { 1, 4 } }),
            Points({ { 1, 5 }, { 1, 9 }, { 1, 2 }, { 1, 4 } }));
  EXPECT_EQ(mergeColumns({ { 1, 5 }, { 1, 7 }, { 1, 9 } }), Points({ { 1, 5 }, { 1, 9 } }));
}

// Unsorted X: the same column twice is two runs.
TEST(RunMerger, MergesOnlyNeighbours) {
  const Points zigzag{ { 1, 0 }, { 2, 0 }, { 1, 1 }, { 2, 1 } };
  EXPECT_EQ(mergeColumns(zigzag), zigzag);
}

TEST(RunMerger, FinishSeparatesTwoRunsOnOneColumn) {
  Collector out;
  RunMerger<Qt::Vertical, Collector> merger(out);
  merger.add({ 1, 1 });
  merger.finish();
  merger.finish();
  merger.add({ 1, 9 });
  merger.finish();
  EXPECT_EQ(out.runs, std::vector<Points>({ { { 1, 1 } }, {}, { { 1, 9 } }, {} }));
}

TEST(RunMerger, MergesRows) {
  Collector out;
  RunMerger<Qt::Horizontal, Collector> merger(out);
  EXPECT_EQ(feed(merger, out, { { 0, 3 }, { 1, 3 }, { 8, 3 }, { 9, 4 } }),
            Points({ { 0, 3 }, { 8, 3 }, { 9, 4 } }));
}

TEST(EdgeClipper, CutsAtEachEdge) {
  EXPECT_EQ(clip<Qt::LeftEdge>({ { -10, 0 }, { 10, 20 } }), Points({ { 0, 10 }, { 10, 20 } }));
  EXPECT_EQ(clip<Qt::RightEdge>({ { 90, 0 }, { 110, 20 } }), Points({ { 90, 0 }, { 100, 10 } }));
  EXPECT_EQ(clip<Qt::TopEdge>({ { 0, -10 }, { 20, 10 } }), Points({ { 10, 0 }, { 20, 10 } }));
  EXPECT_EQ(clip<Qt::BottomEdge>({ { 0, 90 }, { 20, 110 } }), Points({ { 0, 90 }, { 10, 100 } }));
  EXPECT_EQ(clip<Qt::LeftEdge>({ { -10, 0 }, { -5, 20 } }), Points());
}

TEST(EdgeClipper, KeepsTheSlopeOfASegmentToAFarSample) {
  const Points cut = clip<Qt::LeftEdge>({ { 50, 50 }, { -1e300, -1e300 } });
  ASSERT_EQ(cut.size(), 2U);
  EXPECT_NEAR(cut[1].y(), 0.0, 1e-9);
}

TEST(ClipSegment, GivesTheVisiblePart) {
  const auto clipped = [](const QPointF& from, const QPointF& to) {
    const auto segment = clipSegment(QRectF(0, 0, 100, 100), { from, to });
    return segment ? Points{ segment->from, segment->to } : Points();
  };
  EXPECT_EQ(clipped({ -100, 50 }, { 300, 50 }), Points({ { 0, 50 }, { 100, 50 } }));
  EXPECT_EQ(clipped({ 300, 50 }, { -100, 50 }), Points({ { 100, 50 }, { 0, 50 } }));
  EXPECT_EQ(clipped({ 50, -1e300 }, { 50, 1e300 }), Points({ { 50, 0 }, { 50, 100 } }));
  EXPECT_EQ(clipped({ 10, 10 }, { 20, 20 }), Points({ { 10, 10 }, { 20, 20 } }));
  EXPECT_EQ(clipped({ 10, 10 }, { 10, 10 }), Points({ { 10, 10 }, { 10, 10 } }));
  EXPECT_EQ(clipped({ -10, 20 }, { 10, -100 }), Points());
  EXPECT_EQ(clipped({ 10, -5 }, { 90, -5 }), Points());
}

TEST(PixelSet, TakesEachPixelOnce) {
  PixelSet pixels(QRect(1, 1, 10, 7));
  EXPECT_TRUE(pixels.insert({ 1, 1 }));
  EXPECT_FALSE(pixels.insert({ 1, 1 }));
  EXPECT_TRUE(pixels.insert({ 10, 7 }));
  for (const QPointF& outside :
       { QPointF(0, 1), QPointF(11, 1), QPointF(1, 8), QPointF(-6e9, 1), QPointF(1e300, 1) }) {
    EXPECT_FALSE(pixels.insert(outside));
  }
}

TEST(PixelSet, EmptyRectangleTakesNothing) {
  for (const QRect& rect : { QRect(1, 1, -1, 98), QRect(1, 1, 98, -1), QRect(1, 1, 0, 0) }) {
    EXPECT_FALSE(PixelSet(rect).insert({ 1, 1 }));
  }
}

TEST(IsSortedInX, AcceptsEqualValuesOnly) {
  EXPECT_TRUE(isSortedInX(VectorSeries({})));
  EXPECT_TRUE(isSortedInX(VectorSeries({ { 1, 0 }, { 1, NOT_A_NUMBER }, { 2, 0 } })));
  EXPECT_FALSE(isSortedInX(VectorSeries({ { 1, 0 }, { 0.5, 0 } })));
  EXPECT_FALSE(isSortedInX(VectorSeries({ { 1, 0 }, { NOT_A_NUMBER, 0 }, { 2, 0 } })));
}

TEST(VisibleRange, KeepsOneSampleBeyondEachBorder) {
  Points points;
  for (int i = 0; i < 100; ++i) {
    points.emplace_back(i, 0);
  }
  const VectorSeries series(points);
  ScaleMap map;
  map.setPaintInterval(0, 100);
  const auto range = [&](double s1, double s2) {
    map.setScaleInterval(s1, s2);
    const IndexRange found = visibleRange(series, map, 0, 100);
    return std::pair(found.begin, found.end);
  };
  using Range = std::pair<std::size_t, std::size_t>;
  EXPECT_EQ(range(19.5, 30.5), Range(19, 32));
  EXPECT_EQ(range(30.5, 19.5), Range(19, 32)) << "reversed axis";
  EXPECT_EQ(range(20, 30), Range(19, 32));
  EXPECT_EQ(range(-10, 200), Range(0, 100));
  EXPECT_EQ(range(20.2, 20.8), Range(20, 22)) << "a view between two samples";
  EXPECT_EQ(range(200, 300), Range(99, 100));
  EXPECT_EQ(range(-300, -200), Range(0, 1));
  map.setPaintInterval(100, 0);
  EXPECT_EQ(range(0, 0), Range(0, 2)) << "an empty interval maps with a slope of 1";
  EXPECT_EQ(range(150, 150), Range(49, 100));
  const VectorSeries empty(Points{});
  EXPECT_EQ(visibleRange(empty, map, 0, 100).end, 0U);
}

}  // namespace
}  // namespace splot
