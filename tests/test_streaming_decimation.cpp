#include "splot/plot_curve.h"
#include "splot/plot_area.h"
#include "splot/plot_series_data.h"
#include "splot/line_renderer.h"
#include "splot/marker_renderer.h"

#include <gtest/gtest.h>
#include <cmath>
#include <memory>

namespace {

// Streaming config matching qwt_splot_comparison.cpp
constexpr double X_STEP = 1.0 / 1000.0;
constexpr size_t NUM_POINTS = 10000;
constexpr size_t POINTS_PER_FRAME = 100;

// Helper: create data series with known x range [0, num_points * x_step]
std::unique_ptr<splot::VectorSeriesData> makeStreamingData(size_t num_points, double x_step) {
  auto data = std::make_unique<splot::VectorSeriesData>();
  for (size_t i = 0; i < num_points; ++i) {
    double x = static_cast<double>(i) * x_step;
    data->pushBack(x, std::sin(x));
  }
  return data;
}

// Helper: simulate streaming by pushing new points and popping old ones
void streamData(splot::VectorSeriesData* data, size_t num_frames, double& next_x) {
  for (size_t frame = 0; frame < num_frames; ++frame) {
    for (size_t i = 0; i < POINTS_PER_FRAME; ++i) {
      data->pushBack(next_x, std::sin(next_x));
      next_x += X_STEP;
    }
    data->popFront(POINTS_PER_FRAME);
  }
}

}  // namespace

// --- VectorSeriesData bounds correctness after streaming ---

TEST(StreamingDecimationTest, BoundsUpdateAfterPushBack) {
  auto data = makeStreamingData(NUM_POINTS, X_STEP);

  double initial_x_max = static_cast<double>(NUM_POINTS - 1) * X_STEP;
  EXPECT_NEAR(data->bounds().xMax(), initial_x_max, 0.001);

  // Push a point beyond the initial range
  double new_x = initial_x_max + 1.0;
  data->pushBack(new_x, 0.0);

  EXPECT_NEAR(data->bounds().xMax(), new_x, 0.001);
}

TEST(StreamingDecimationTest, BoundsUpdateAfterPopFront) {
  auto data = makeStreamingData(NUM_POINTS, X_STEP);

  EXPECT_NEAR(data->bounds().xMin(), 0.0, 0.001);

  // Pop enough points to shift xMin
  data->popFront(1000);

  // After popping, xMin should update to reflect the new front
  double expected_xmin = 1000.0 * X_STEP;
  EXPECT_NEAR(data->bounds().xMin(), expected_xmin, 0.001);
}

TEST(StreamingDecimationTest, BoundsCorrectAfterStreaming) {
  auto data = makeStreamingData(NUM_POINTS, X_STEP);
  double next_x = static_cast<double>(NUM_POINTS) * X_STEP;

  // Stream 500 frames (50,000 points pushed/popped, shifting window by 50 x-units)
  streamData(data.get(), 500, next_x);

  // Data should now span [50*X_STEP*POINTS_PER_FRAME, next_x - X_STEP]
  // = [50, ~60] approximately... let me compute:
  // After 500 frames, 50000 new points pushed, 50000 old popped
  // x_min should be 50000 * X_STEP = 50.0
  // x_max should be (10000 + 50000 - 1) * X_STEP ≈ 59.999
  double expected_xmin = static_cast<double>(500 * POINTS_PER_FRAME) * X_STEP;
  double expected_xmax = next_x - X_STEP;

  EXPECT_EQ(data->size(), NUM_POINTS);
  EXPECT_NEAR(data->bounds().xMin(), expected_xmin, 0.01);
  EXPECT_NEAR(data->bounds().xMax(), expected_xmax, 0.01);
}

// --- PlotCurve M4 cache invalidation after external data mutation ---

TEST(StreamingDecimationTest, PlotCurveCacheStaleAfterStreamingPartialOverlap) {
  // Reproduces the actual visual bug from qwt_splot_comparison:
  // When data streams from [0, 10) to [5, 15), the stale M4 cache
  // only covers [0, 10). M4 binary search for visible range [5, 15)
  // finds data only in [5, 10) (partial overlap), rendering just half the curve.
  //
  // The fix is verified by comparing segment counts before/after invalidate():
  // if the cache was stale, invalidating it and re-rendering should produce
  // more segments (covering the full range).

  auto data = std::make_unique<splot::VectorSeriesData>();
  for (size_t i = 0; i < NUM_POINTS; ++i) {
    double x = static_cast<double>(i) * X_STEP;
    data->pushBack(x, std::sin(x));
  }
  double initial_xmax = static_cast<double>(NUM_POINTS - 1) * X_STEP;  // ~9.999

  splot::VectorSeriesData* raw_data = data.get();
  auto curve = std::make_unique<splot::PlotCurve<>>(std::move(data));
  curve->setLineWidth(2.0F);

  // Plot width = 600 - 100 = 500px. 10000 points > 500*2 → decimation triggers.
  splot::PlotArea area;
  area.setCanvasSize(600, 400);
  area.setMargins(splot::Margins{ 50, 50, 50, 50 });
  area.setXRange(splot::RangeD(0.0, initial_xmax));
  area.setYRange(splot::RangeD(-1.5, 1.5));

  splot::LineRenderer line_renderer;
  splot::MarkerRenderer marker_renderer;
  line_renderer.init();
  marker_renderer.init();

  // First render: builds the M4 float cache covering [0, 10)
  line_renderer.beginBatch();
  curve->render(area, line_renderer, marker_renderer);
  uint32_t initial_segments = line_renderer.segmentCount();
  EXPECT_GT(initial_segments, 0u) << "Initial render should produce segments";

  // Stream 50 frames: push 5000 new points, pop 5000 old.
  // Data shifts from [0, 10) to [5, 15). Size stays 10000.
  double next_x = static_cast<double>(NUM_POINTS) * X_STEP;
  streamData(raw_data, 50, next_x);  // 50 frames * 100 points = 5000 shift

  double new_xmin = raw_data->sample(0).x;
  double new_xmax = raw_data->sample(raw_data->size() - 1).x;
  EXPECT_NEAR(new_xmin, 5.0, 0.01);
  EXPECT_NEAR(new_xmax, 14.999, 0.01);

  // Update PlotArea to show the full new data range [5, 15)
  area.setXRange(splot::RangeD(new_xmin, new_xmax));

  // Render with potentially stale cache
  line_renderer.beginBatch();
  curve->render(area, line_renderer, marker_renderer);
  uint32_t stale_segments = line_renderer.segmentCount();

  // Now invalidate the cache and render again (this should produce fresh results)
  curve->invalidate();
  line_renderer.beginBatch();
  curve->render(area, line_renderer, marker_renderer);
  uint32_t fresh_segments = line_renderer.segmentCount();

  // Both renders cover the same x_range [5, 15) with the same data.
  // If the cache was stale, stale_segments covers only [5, 10) ≈ half the range,
  // while fresh_segments covers [5, 15) ≈ full range.
  // They should be equal (both render the full range).
  EXPECT_EQ(stale_segments, fresh_segments)
      << "Stale M4 cache produces " << stale_segments << " segments but fresh cache produces "
      << fresh_segments << ". This means the cache wasn't auto-invalidated after data mutation.";
}

TEST(StreamingDecimationTest, PlotCurveCacheStaleAfterAppend) {
  // Test that appending data beyond the initial cache range is rendered.
  // Simulates the partial-overlap scenario where initial cache covers [0, 10)
  // and new data extends to [0, 15). The x_range [0, 15) should produce
  // more M4 columns than [0, 10).

  auto data = std::make_unique<splot::VectorSeriesData>();
  for (size_t i = 0; i < NUM_POINTS; ++i) {
    double x = static_cast<double>(i) * X_STEP;
    data->pushBack(x, std::sin(x));
  }
  double initial_xmax = static_cast<double>(NUM_POINTS - 1) * X_STEP;

  splot::VectorSeriesData* raw_data = data.get();
  auto curve = std::make_unique<splot::PlotCurve<>>(std::move(data));
  curve->setLineWidth(2.0F);

  splot::PlotArea area;
  area.setCanvasSize(600, 400);
  area.setMargins(splot::Margins{ 50, 50, 50, 50 });
  area.setXRange(splot::RangeD(0.0, initial_xmax));
  area.setYRange(splot::RangeD(-1.5, 1.5));

  splot::LineRenderer line_renderer;
  splot::MarkerRenderer marker_renderer;
  line_renderer.init();
  marker_renderer.init();

  // First render to build cache covering [0, 10)
  line_renderer.beginBatch();
  curve->render(area, line_renderer, marker_renderer);
  EXPECT_GT(line_renderer.segmentCount(), 0u);

  // Append 5000 points: data grows from [0, 10) to [0, 15)
  double next_x = static_cast<double>(NUM_POINTS) * X_STEP;
  for (size_t i = 0; i < 5000; ++i) {
    raw_data->pushBack(next_x, std::sin(next_x));
    next_x += X_STEP;
  }

  // Show the full range [0, 15)
  area.setXRange(splot::RangeD(0.0, next_x));

  // Render with potentially stale cache (only covers [0, 10))
  line_renderer.beginBatch();
  curve->render(area, line_renderer, marker_renderer);
  uint32_t stale_segments = line_renderer.segmentCount();

  // Invalidate and re-render (cache rebuilt covering [0, 15))
  curve->invalidate();
  line_renderer.beginBatch();
  curve->render(area, line_renderer, marker_renderer);
  uint32_t fresh_segments = line_renderer.segmentCount();

  // With 50% more data visible, fresh render should produce more M4 columns.
  // If cache was correctly auto-invalidated, both would be equal.
  EXPECT_EQ(stale_segments, fresh_segments)
      << "Stale cache (" << stale_segments << " segments) vs fresh cache (" << fresh_segments
      << " segments). Cache wasn't invalidated after appending new data.";
}

TEST(StreamingDecimationTest, PlotCurveCacheStaleAfterSetDataSameEnds) {
  // The cache only checks first/last X values and count.
  // If setData() replaces data with same count, same first/last X,
  // but completely different middle values, the cache must still invalidate.

  auto data = std::make_unique<splot::VectorSeriesData>();
  std::deque<double> x_orig, y_orig;
  for (size_t i = 0; i < 2000; ++i) {
    x_orig.push_back(static_cast<double>(i));
    y_orig.push_back(std::sin(static_cast<double>(i) * 0.01));
  }
  data->setData(std::deque<double>(x_orig), std::deque<double>(y_orig));

  splot::VectorSeriesData* raw_data = data.get();
  auto curve = std::make_unique<splot::PlotCurve<>>(std::move(data));
  curve->setLineWidth(2.0F);

  splot::PlotArea area;
  area.setCanvasSize(600, 400);
  area.setMargins(splot::Margins{ 50, 50, 50, 50 });
  area.setXRange(splot::RangeD(0.0, 1999.0));
  area.setYRange(splot::RangeD(-100.0, 100.0));

  splot::LineRenderer line_renderer;
  splot::MarkerRenderer marker_renderer;
  line_renderer.init();
  marker_renderer.init();

  // First render to build cache
  line_renderer.beginBatch();
  curve->render(area, line_renderer, marker_renderer);
  uint32_t initial_segments = line_renderer.segmentCount();
  EXPECT_GT(initial_segments, 0u);

  // Replace data: same count, same first X (0) and last X (1999),
  // but completely different Y values (100x amplitude)
  std::deque<double> y_new;
  for (size_t i = 0; i < 2000; ++i) {
    y_new.push_back(std::sin(static_cast<double>(i) * 0.1) * 100.0);
  }
  raw_data->setData(std::deque<double>(x_orig), std::move(y_new));

  // Render with potentially stale cache
  line_renderer.beginBatch();
  curve->render(area, line_renderer, marker_renderer);
  uint32_t after_replace_segments = line_renderer.segmentCount();

  // Explicitly invalidate and re-render
  curve->invalidate();
  line_renderer.beginBatch();
  curve->render(area, line_renderer, marker_renderer);
  uint32_t fresh_segments = line_renderer.segmentCount();

  // If cache was properly invalidated, after_replace should equal fresh.
  // If stale, after_replace uses old Y values (amplitude ~1) while fresh
  // uses new Y values (amplitude ~100), producing different M4 lines.
  EXPECT_EQ(after_replace_segments, fresh_segments)
      << "Cache not invalidated after setData with same first/last X but different Y values";
}
