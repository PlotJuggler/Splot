/**
 * @file test_minmax_tree.cpp
 * @brief Unit tests for MinMaxTree data structure
 *
 * Tests cover:
 * - Empty tree behavior
 * - Single element operations
 * - Range queries
 * - Append with propagation
 * - Batch append
 * - Grow/capacity handling
 * - Edge cases (NaN, Inf, boundaries)
 */

#include <gtest/gtest.h>
#include <splot/minmax_tree.h>
#include <cmath>
#include <vector>
#include <limits>

using namespace splot;

// =============================================================================
// MinMaxNode Tests
// =============================================================================

TEST(MinMaxNode, IdentityValues) {
  MinMaxNode identity = MinMaxNode::identity();
  EXPECT_EQ(identity.min, std::numeric_limits<float>::infinity());
  EXPECT_EQ(identity.max, -std::numeric_limits<float>::infinity());
}

TEST(MinMaxNode, CombineTwoNodes) {
  MinMaxNode a{ 1.0f, 5.0f };
  MinMaxNode b{ 2.0f, 8.0f };
  MinMaxNode combined = MinMaxNode::combine(a, b);
  EXPECT_EQ(combined.min, 1.0f);
  EXPECT_EQ(combined.max, 8.0f);
}

TEST(MinMaxNode, CombineWithIdentity) {
  MinMaxNode a{ 3.0f, 7.0f };
  MinMaxNode identity = MinMaxNode::identity();
  MinMaxNode combined = MinMaxNode::combine(a, identity);
  EXPECT_EQ(combined.min, 3.0f);
  EXPECT_EQ(combined.max, 7.0f);
}

// =============================================================================
// Empty Tree Tests
// =============================================================================

TEST(MinMaxTree, EmptyTreeSize) {
  MinMaxTree tree;
  EXPECT_EQ(tree.size(), 0u);
}

TEST(MinMaxTree, EmptyTreeQueryReturnsIdentity) {
  MinMaxTree tree;
  MinMaxNode result = tree.query(0, 0);
  EXPECT_EQ(result.min, std::numeric_limits<float>::infinity());
  EXPECT_EQ(result.max, -std::numeric_limits<float>::infinity());
}

TEST(MinMaxTree, EmptyTreeCapacity) {
  MinMaxTree tree;
  EXPECT_GE(tree.capacity(), 1u);  // Should have some initial capacity
}

// =============================================================================
// Single Element Tests
// =============================================================================

TEST(MinMaxTree, AppendSingleElement) {
  MinMaxTree tree;
  tree.append(5.0f);
  EXPECT_EQ(tree.size(), 1u);
}

TEST(MinMaxTree, QuerySingleElement) {
  MinMaxTree tree;
  tree.append(5.0f);
  MinMaxNode result = tree.query(0, 1);
  EXPECT_EQ(result.min, 5.0f);
  EXPECT_EQ(result.max, 5.0f);
}

TEST(MinMaxTree, DirectAccessSingleElement) {
  MinMaxTree tree;
  tree.append(5.0f);
  EXPECT_EQ(tree[0], 5.0f);
}

// =============================================================================
// Multiple Element Range Queries
// =============================================================================

TEST(MinMaxTree, QueryFullRange) {
  MinMaxTree tree;
  tree.append(3.0f);
  tree.append(1.0f);
  tree.append(4.0f);
  tree.append(1.0f);
  tree.append(5.0f);

  MinMaxNode result = tree.query(0, 5);
  EXPECT_EQ(result.min, 1.0f);
  EXPECT_EQ(result.max, 5.0f);
}

TEST(MinMaxTree, QueryPartialRange) {
  MinMaxTree tree;
  tree.append(3.0f);  // index 0
  tree.append(1.0f);  // index 1
  tree.append(4.0f);  // index 2
  tree.append(1.0f);  // index 3
  tree.append(5.0f);  // index 4

  // Query [1, 4) should give min=1, max=4
  MinMaxNode result = tree.query(1, 4);
  EXPECT_EQ(result.min, 1.0f);
  EXPECT_EQ(result.max, 4.0f);
}

TEST(MinMaxTree, QuerySingleElementInMiddle) {
  MinMaxTree tree;
  tree.append(3.0f);
  tree.append(7.0f);
  tree.append(2.0f);

  MinMaxNode result = tree.query(1, 2);
  EXPECT_EQ(result.min, 7.0f);
  EXPECT_EQ(result.max, 7.0f);
}

TEST(MinMaxTree, QueryEmptyRange) {
  MinMaxTree tree;
  tree.append(3.0f);
  tree.append(7.0f);

  MinMaxNode result = tree.query(1, 1);  // Empty range
  EXPECT_EQ(result.min, std::numeric_limits<float>::infinity());
  EXPECT_EQ(result.max, -std::numeric_limits<float>::infinity());
}

// =============================================================================
// Append and Tree Update Tests
// =============================================================================

TEST(MinMaxTree, AppendUpdatesQueries) {
  MinMaxTree tree;
  tree.append(5.0f);

  MinMaxNode result1 = tree.query(0, 1);
  EXPECT_EQ(result1.max, 5.0f);

  tree.append(10.0f);
  MinMaxNode result2 = tree.query(0, 2);
  EXPECT_EQ(result2.max, 10.0f);

  tree.append(2.0f);
  MinMaxNode result3 = tree.query(0, 3);
  EXPECT_EQ(result3.min, 2.0f);
  EXPECT_EQ(result3.max, 10.0f);
}

TEST(MinMaxTree, SequentialAppendManyElements) {
  MinMaxTree tree;
  for (int i = 0; i < 100; ++i) {
    tree.append(static_cast<float>(i));
  }

  EXPECT_EQ(tree.size(), 100u);
  MinMaxNode result = tree.query(0, 100);
  EXPECT_EQ(result.min, 0.0f);
  EXPECT_EQ(result.max, 99.0f);
}

// =============================================================================
// Batch Append Tests
// =============================================================================

TEST(MinMaxTree, BatchAppendEmpty) {
  MinMaxTree tree;
  std::vector<float> values;
  tree.appendBatch(values.data(), values.size());
  EXPECT_EQ(tree.size(), 0u);
}

TEST(MinMaxTree, BatchAppendSingle) {
  MinMaxTree tree;
  std::vector<float> values = { 42.0f };
  tree.appendBatch(values.data(), values.size());

  EXPECT_EQ(tree.size(), 1u);
  EXPECT_EQ(tree[0], 42.0f);
}

TEST(MinMaxTree, BatchAppendMultiple) {
  MinMaxTree tree;
  std::vector<float> values = { 3.0f, 1.0f, 4.0f, 1.0f, 5.0f, 9.0f };
  tree.appendBatch(values.data(), values.size());

  EXPECT_EQ(tree.size(), 6u);
  MinMaxNode result = tree.query(0, 6);
  EXPECT_EQ(result.min, 1.0f);
  EXPECT_EQ(result.max, 9.0f);
}

TEST(MinMaxTree, BatchAppendAfterAppend) {
  MinMaxTree tree;
  tree.append(100.0f);

  std::vector<float> values = { 1.0f, 2.0f, 3.0f };
  tree.appendBatch(values.data(), values.size());

  EXPECT_EQ(tree.size(), 4u);
  MinMaxNode result = tree.query(0, 4);
  EXPECT_EQ(result.min, 1.0f);
  EXPECT_EQ(result.max, 100.0f);
}

TEST(MinMaxTree, BatchAppendLarge) {
  MinMaxTree tree;
  std::vector<float> values(10000);
  for (size_t i = 0; i < values.size(); ++i) {
    values[i] = static_cast<float>(i);
  }
  tree.appendBatch(values.data(), values.size());

  EXPECT_EQ(tree.size(), 10000u);
  MinMaxNode result = tree.query(0, 10000);
  EXPECT_EQ(result.min, 0.0f);
  EXPECT_EQ(result.max, 9999.0f);
}

// =============================================================================
// Capacity and Grow Tests
// =============================================================================

TEST(MinMaxTree, InitialCapacityRespected) {
  MinMaxTree tree(64);
  EXPECT_GE(tree.capacity(), 64u);
}

TEST(MinMaxTree, ReserveIncreasesCapacity) {
  MinMaxTree tree;
  tree.reserve(1000);
  EXPECT_GE(tree.capacity(), 1000u);
}

TEST(MinMaxTree, GrowOnOverflow) {
  MinMaxTree tree(4);  // Small initial capacity
  size_t initialCapacity = tree.capacity();

  // Add more elements than initial capacity
  for (int i = 0; i < 100; ++i) {
    tree.append(static_cast<float>(i));
  }

  EXPECT_EQ(tree.size(), 100u);
  EXPECT_GT(tree.capacity(), initialCapacity);

  // Verify all queries still work
  MinMaxNode result = tree.query(0, 100);
  EXPECT_EQ(result.min, 0.0f);
  EXPECT_EQ(result.max, 99.0f);
}

TEST(MinMaxTree, ClearResetsSize) {
  MinMaxTree tree;
  tree.append(1.0f);
  tree.append(2.0f);
  tree.append(3.0f);

  tree.clear();
  EXPECT_EQ(tree.size(), 0u);
  EXPECT_GE(tree.capacity(), 1u);  // Capacity may be retained
}

// =============================================================================
// Edge Cases
// =============================================================================

TEST(MinMaxTree, QueryBeyondSizeClampsToActualSize) {
  MinMaxTree tree;
  tree.append(5.0f);
  tree.append(10.0f);

  // Query [0, 100) should be clamped to [0, 2)
  MinMaxNode result = tree.query(0, 100);
  EXPECT_EQ(result.min, 5.0f);
  EXPECT_EQ(result.max, 10.0f);
}

TEST(MinMaxTree, QueryInvalidRangeReturnsIdentity) {
  MinMaxTree tree;
  tree.append(5.0f);

  // Invalid range where left > right
  MinMaxNode result = tree.query(5, 2);
  EXPECT_EQ(result.min, std::numeric_limits<float>::infinity());
  EXPECT_EQ(result.max, -std::numeric_limits<float>::infinity());
}

TEST(MinMaxTree, NegativeValues) {
  MinMaxTree tree;
  tree.append(-5.0f);
  tree.append(-10.0f);
  tree.append(-1.0f);

  MinMaxNode result = tree.query(0, 3);
  EXPECT_EQ(result.min, -10.0f);
  EXPECT_EQ(result.max, -1.0f);
}

TEST(MinMaxTree, MixedPositiveNegative) {
  MinMaxTree tree;
  tree.append(-100.0f);
  tree.append(0.0f);
  tree.append(100.0f);

  MinMaxNode result = tree.query(0, 3);
  EXPECT_EQ(result.min, -100.0f);
  EXPECT_EQ(result.max, 100.0f);
}

TEST(MinMaxTree, InfinityValues) {
  MinMaxTree tree;
  tree.append(std::numeric_limits<float>::infinity());
  tree.append(-std::numeric_limits<float>::infinity());
  tree.append(5.0f);

  MinMaxNode result = tree.query(0, 3);
  EXPECT_EQ(result.min, -std::numeric_limits<float>::infinity());
  EXPECT_EQ(result.max, std::numeric_limits<float>::infinity());
}

TEST(MinMaxTree, NaNValuesAreSkipped) {
  MinMaxTree tree;
  tree.append(5.0f);
  tree.append(std::numeric_limits<float>::quiet_NaN());
  tree.append(10.0f);

  MinMaxNode result = tree.query(0, 3);
  // NaN should not affect min/max
  EXPECT_EQ(result.min, 5.0f);
  EXPECT_EQ(result.max, 10.0f);
}

// =============================================================================
// Power-of-2 Sizing Tests
// =============================================================================

TEST(MinMaxTree, CapacityIsPowerOfTwo) {
  MinMaxTree tree(100);
  size_t cap = tree.capacity();
  // Check that capacity is a power of 2
  EXPECT_EQ(cap & (cap - 1), 0u);
  EXPECT_GE(cap, 100u);
}

TEST(MinMaxTree, ExactPowerOfTwoCapacity) {
  MinMaxTree tree(64);
  EXPECT_EQ(tree.capacity(), 64u);
}

// =============================================================================
// Stress Tests
// =============================================================================

TEST(MinMaxTree, StressTestLargeDataset) {
  MinMaxTree tree;
  const size_t count = 100000;

  for (size_t i = 0; i < count; ++i) {
    float value = std::sin(static_cast<float>(i) * 0.01f);
    tree.append(value);
  }

  EXPECT_EQ(tree.size(), count);

  // Query various ranges
  MinMaxNode full = tree.query(0, count);
  EXPECT_GE(full.max, 0.99f);   // sin reaches ~1
  EXPECT_LE(full.min, -0.99f);  // sin reaches ~-1

  // Query middle range
  MinMaxNode middle = tree.query(count / 4, count * 3 / 4);
  EXPECT_LE(middle.min, middle.max);
}

TEST(MinMaxTree, RandomAccessQueries) {
  MinMaxTree tree;
  std::vector<float> values = { 10.0f, 20.0f, 5.0f, 30.0f, 15.0f, 25.0f, 8.0f, 35.0f };
  tree.appendBatch(values.data(), values.size());

  // Test various query patterns
  EXPECT_EQ(tree.query(0, 1).max, 10.0f);
  EXPECT_EQ(tree.query(2, 3).min, 5.0f);
  EXPECT_EQ(tree.query(3, 8).max, 35.0f);
  EXPECT_EQ(tree.query(0, 8).min, 5.0f);
}
