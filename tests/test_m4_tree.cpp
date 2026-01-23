/**
 * @file test_m4_tree.cpp
 * @brief Unit tests for M4Tree data structure
 *
 * Tests cover:
 * - Empty tree behavior
 * - Single element operations
 * - Range queries (including first/last correctness)
 * - Append with propagation
 * - Batch append
 * - Grow/capacity handling
 * - Edge cases (NaN, Inf, boundaries)
 * - Asymmetric combine behavior (first from left, last from right)
 */

#include <gtest/gtest.h>
#include <splot/m4_tree.h>
#include <cmath>
#include <vector>
#include <limits>

using namespace splot;

// =============================================================================
// M4Node Tests
// =============================================================================

TEST(M4Node, IdentityValues) {
  M4Node identity = M4Node::identity();
  EXPECT_EQ(identity.first, std::numeric_limits<float>::infinity());
  EXPECT_EQ(identity.min, std::numeric_limits<float>::infinity());
  EXPECT_EQ(identity.max, -std::numeric_limits<float>::infinity());
  EXPECT_EQ(identity.last, -std::numeric_limits<float>::infinity());
}

TEST(M4Node, LeafCreation) {
  M4Node leaf = M4Node::leaf(5.0f);
  EXPECT_EQ(leaf.first, 5.0f);
  EXPECT_EQ(leaf.min, 5.0f);
  EXPECT_EQ(leaf.max, 5.0f);
  EXPECT_EQ(leaf.last, 5.0f);
}

TEST(M4Node, CombineTwoNodes) {
  M4Node a{ 1.0f, 1.0f, 5.0f, 3.0f };  // first=1, min=1, max=5, last=3
  M4Node b{ 4.0f, 2.0f, 8.0f, 6.0f };  // first=4, min=2, max=8, last=6
  M4Node combined = M4Node::combine(a, b);

  // first from left, last from right
  EXPECT_EQ(combined.first, 1.0f);
  EXPECT_EQ(combined.min, 1.0f);
  EXPECT_EQ(combined.max, 8.0f);
  EXPECT_EQ(combined.last, 6.0f);
}

TEST(M4Node, CombineWithLeftIdentity) {
  M4Node identity = M4Node::identity();
  M4Node b{ 4.0f, 2.0f, 8.0f, 6.0f };
  M4Node combined = M4Node::combine(identity, b);

  // combine(identity, x) should equal x (identity is neutral)
  EXPECT_EQ(combined.first, 4.0f);
  EXPECT_EQ(combined.min, 2.0f);
  EXPECT_EQ(combined.max, 8.0f);
  EXPECT_EQ(combined.last, 6.0f);
}

TEST(M4Node, CombineWithRightIdentity) {
  M4Node a{ 1.0f, 1.0f, 5.0f, 3.0f };
  M4Node identity = M4Node::identity();
  M4Node combined = M4Node::combine(a, identity);

  // combine(x, identity) should equal x (identity is neutral)
  EXPECT_EQ(combined.first, 1.0f);
  EXPECT_EQ(combined.min, 1.0f);
  EXPECT_EQ(combined.max, 5.0f);
  EXPECT_EQ(combined.last, 3.0f);
}

TEST(M4Node, IsIdentity) {
  M4Node identity = M4Node::identity();
  EXPECT_TRUE(identity.isIdentity());

  M4Node leaf = M4Node::leaf(5.0f);
  EXPECT_FALSE(leaf.isIdentity());
}

TEST(M4Node, CombineIsNotCommutative) {
  M4Node a{ 1.0f, 1.0f, 5.0f, 3.0f };
  M4Node b{ 4.0f, 2.0f, 8.0f, 6.0f };

  M4Node ab = M4Node::combine(a, b);
  M4Node ba = M4Node::combine(b, a);

  // first and last should differ
  EXPECT_NE(ab.first, ba.first);  // 1 vs 4
  EXPECT_NE(ab.last, ba.last);    // 6 vs 3

  // min and max should be the same (symmetric)
  EXPECT_EQ(ab.min, ba.min);
  EXPECT_EQ(ab.max, ba.max);
}

// =============================================================================
// Empty Tree Tests
// =============================================================================

TEST(M4Tree, EmptyTreeSize) {
  M4Tree tree;
  EXPECT_EQ(tree.size(), 0u);
}

TEST(M4Tree, EmptyTreeQueryReturnsIdentity) {
  M4Tree tree;
  M4Node result = tree.query(0, 0);
  EXPECT_EQ(result.first, std::numeric_limits<float>::infinity());
  EXPECT_EQ(result.min, std::numeric_limits<float>::infinity());
  EXPECT_EQ(result.max, -std::numeric_limits<float>::infinity());
  EXPECT_EQ(result.last, -std::numeric_limits<float>::infinity());
}

TEST(M4Tree, EmptyTreeCapacity) {
  M4Tree tree;
  EXPECT_GE(tree.capacity(), 1u);
}

// =============================================================================
// Single Element Tests
// =============================================================================

TEST(M4Tree, AppendSingleElement) {
  M4Tree tree;
  tree.append(5.0f);
  EXPECT_EQ(tree.size(), 1u);
}

TEST(M4Tree, QuerySingleElement) {
  M4Tree tree;
  tree.append(5.0f);
  M4Node result = tree.query(0, 1);
  EXPECT_EQ(result.first, 5.0f);
  EXPECT_EQ(result.min, 5.0f);
  EXPECT_EQ(result.max, 5.0f);
  EXPECT_EQ(result.last, 5.0f);
}

TEST(M4Tree, DirectAccessSingleElement) {
  M4Tree tree;
  tree.append(5.0f);
  EXPECT_EQ(tree[0], 5.0f);
}

// =============================================================================
// Multiple Element Range Queries - First/Last Correctness
// =============================================================================

TEST(M4Tree, QueryFullRangeFirstLast) {
  M4Tree tree;
  tree.append(3.0f);  // index 0 - FIRST
  tree.append(1.0f);  // index 1
  tree.append(4.0f);  // index 2
  tree.append(1.0f);  // index 3
  tree.append(5.0f);  // index 4 - LAST

  M4Node result = tree.query(0, 5);
  EXPECT_EQ(result.first, 3.0f);  // First value
  EXPECT_EQ(result.min, 1.0f);
  EXPECT_EQ(result.max, 5.0f);
  EXPECT_EQ(result.last, 5.0f);  // Last value
}

TEST(M4Tree, QueryPartialRangeFirstLast) {
  M4Tree tree;
  tree.append(3.0f);  // index 0
  tree.append(1.0f);  // index 1 - FIRST for [1,4)
  tree.append(4.0f);  // index 2
  tree.append(9.0f);  // index 3 - LAST for [1,4)
  tree.append(5.0f);  // index 4

  M4Node result = tree.query(1, 4);
  EXPECT_EQ(result.first, 1.0f);  // First value in range
  EXPECT_EQ(result.min, 1.0f);
  EXPECT_EQ(result.max, 9.0f);
  EXPECT_EQ(result.last, 9.0f);  // Last value in range
}

TEST(M4Tree, QuerySingleElementInMiddle) {
  M4Tree tree;
  tree.append(3.0f);
  tree.append(7.0f);
  tree.append(2.0f);

  M4Node result = tree.query(1, 2);
  EXPECT_EQ(result.first, 7.0f);
  EXPECT_EQ(result.min, 7.0f);
  EXPECT_EQ(result.max, 7.0f);
  EXPECT_EQ(result.last, 7.0f);
}

TEST(M4Tree, QueryEmptyRange) {
  M4Tree tree;
  tree.append(3.0f);
  tree.append(7.0f);

  M4Node result = tree.query(1, 1);  // Empty range
  EXPECT_TRUE(result.isIdentity());
}

TEST(M4Tree, QueryFirstLastOrdering) {
  // Test that first/last preserve temporal ordering
  M4Tree tree;
  for (int i = 0; i < 10; ++i) {
    tree.append(static_cast<float>(i * 10));  // 0, 10, 20, ..., 90
  }

  // Query various ranges and verify first/last
  M4Node r1 = tree.query(0, 10);
  EXPECT_EQ(r1.first, 0.0f);
  EXPECT_EQ(r1.last, 90.0f);

  M4Node r2 = tree.query(3, 7);
  EXPECT_EQ(r2.first, 30.0f);
  EXPECT_EQ(r2.last, 60.0f);

  M4Node r3 = tree.query(5, 6);
  EXPECT_EQ(r3.first, 50.0f);
  EXPECT_EQ(r3.last, 50.0f);
}

// =============================================================================
// Append and Tree Update Tests
// =============================================================================

TEST(M4Tree, AppendUpdatesQueries) {
  M4Tree tree;
  tree.append(5.0f);

  M4Node result1 = tree.query(0, 1);
  EXPECT_EQ(result1.max, 5.0f);

  tree.append(10.0f);
  M4Node result2 = tree.query(0, 2);
  EXPECT_EQ(result2.first, 5.0f);
  EXPECT_EQ(result2.max, 10.0f);
  EXPECT_EQ(result2.last, 10.0f);

  tree.append(2.0f);
  M4Node result3 = tree.query(0, 3);
  EXPECT_EQ(result3.first, 5.0f);
  EXPECT_EQ(result3.min, 2.0f);
  EXPECT_EQ(result3.max, 10.0f);
  EXPECT_EQ(result3.last, 2.0f);
}

TEST(M4Tree, SequentialAppendManyElements) {
  M4Tree tree;
  for (int i = 0; i < 100; ++i) {
    tree.append(static_cast<float>(i));
  }

  EXPECT_EQ(tree.size(), 100u);
  M4Node result = tree.query(0, 100);
  EXPECT_EQ(result.first, 0.0f);
  EXPECT_EQ(result.min, 0.0f);
  EXPECT_EQ(result.max, 99.0f);
  EXPECT_EQ(result.last, 99.0f);
}

// =============================================================================
// Batch Append Tests
// =============================================================================

TEST(M4Tree, BatchAppendEmpty) {
  M4Tree tree;
  std::vector<float> values;
  tree.appendBatch(values.data(), values.size());
  EXPECT_EQ(tree.size(), 0u);
}

TEST(M4Tree, BatchAppendSingle) {
  M4Tree tree;
  std::vector<float> values = { 42.0f };
  tree.appendBatch(values.data(), values.size());

  EXPECT_EQ(tree.size(), 1u);
  EXPECT_EQ(tree[0], 42.0f);
}

TEST(M4Tree, BatchAppendMultiple) {
  M4Tree tree;
  std::vector<float> values = { 3.0f, 1.0f, 4.0f, 1.0f, 5.0f, 9.0f };
  tree.appendBatch(values.data(), values.size());

  EXPECT_EQ(tree.size(), 6u);
  M4Node result = tree.query(0, 6);
  EXPECT_EQ(result.first, 3.0f);
  EXPECT_EQ(result.min, 1.0f);
  EXPECT_EQ(result.max, 9.0f);
  EXPECT_EQ(result.last, 9.0f);
}

TEST(M4Tree, BatchAppendAfterAppend) {
  M4Tree tree;
  tree.append(100.0f);

  std::vector<float> values = { 1.0f, 2.0f, 3.0f };
  tree.appendBatch(values.data(), values.size());

  EXPECT_EQ(tree.size(), 4u);
  M4Node result = tree.query(0, 4);
  EXPECT_EQ(result.first, 100.0f);
  EXPECT_EQ(result.min, 1.0f);
  EXPECT_EQ(result.max, 100.0f);
  EXPECT_EQ(result.last, 3.0f);
}

TEST(M4Tree, BatchAppendLarge) {
  M4Tree tree;
  std::vector<float> values(10000);
  for (size_t i = 0; i < values.size(); ++i) {
    values[i] = static_cast<float>(i);
  }
  tree.appendBatch(values.data(), values.size());

  EXPECT_EQ(tree.size(), 10000u);
  M4Node result = tree.query(0, 10000);
  EXPECT_EQ(result.first, 0.0f);
  EXPECT_EQ(result.min, 0.0f);
  EXPECT_EQ(result.max, 9999.0f);
  EXPECT_EQ(result.last, 9999.0f);
}

// =============================================================================
// Capacity and Grow Tests
// =============================================================================

TEST(M4Tree, InitialCapacityRespected) {
  M4Tree tree(64);
  EXPECT_GE(tree.capacity(), 64u);
}

TEST(M4Tree, ReserveIncreasesCapacity) {
  M4Tree tree;
  tree.reserve(1000);
  EXPECT_GE(tree.capacity(), 1000u);
}

TEST(M4Tree, GrowOnOverflow) {
  M4Tree tree(4);
  size_t initialCapacity = tree.capacity();

  for (int i = 0; i < 100; ++i) {
    tree.append(static_cast<float>(i));
  }

  EXPECT_EQ(tree.size(), 100u);
  EXPECT_GT(tree.capacity(), initialCapacity);

  // Verify all queries still work
  M4Node result = tree.query(0, 100);
  EXPECT_EQ(result.first, 0.0f);
  EXPECT_EQ(result.min, 0.0f);
  EXPECT_EQ(result.max, 99.0f);
  EXPECT_EQ(result.last, 99.0f);
}

TEST(M4Tree, ClearResetsSize) {
  M4Tree tree;
  tree.append(1.0f);
  tree.append(2.0f);
  tree.append(3.0f);

  tree.clear();
  EXPECT_EQ(tree.size(), 0u);
  EXPECT_GE(tree.capacity(), 1u);
}

// =============================================================================
// Edge Cases
// =============================================================================

TEST(M4Tree, QueryBeyondSizeClampsToActualSize) {
  M4Tree tree;
  tree.append(5.0f);
  tree.append(10.0f);

  M4Node result = tree.query(0, 100);
  EXPECT_EQ(result.first, 5.0f);
  EXPECT_EQ(result.min, 5.0f);
  EXPECT_EQ(result.max, 10.0f);
  EXPECT_EQ(result.last, 10.0f);
}

TEST(M4Tree, QueryInvalidRangeReturnsIdentity) {
  M4Tree tree;
  tree.append(5.0f);

  M4Node result = tree.query(5, 2);
  EXPECT_TRUE(result.isIdentity());
}

TEST(M4Tree, NegativeValues) {
  M4Tree tree;
  tree.append(-5.0f);
  tree.append(-10.0f);
  tree.append(-1.0f);

  M4Node result = tree.query(0, 3);
  EXPECT_EQ(result.first, -5.0f);
  EXPECT_EQ(result.min, -10.0f);
  EXPECT_EQ(result.max, -1.0f);
  EXPECT_EQ(result.last, -1.0f);
}

TEST(M4Tree, MixedPositiveNegative) {
  M4Tree tree;
  tree.append(-100.0f);
  tree.append(0.0f);
  tree.append(100.0f);

  M4Node result = tree.query(0, 3);
  EXPECT_EQ(result.first, -100.0f);
  EXPECT_EQ(result.min, -100.0f);
  EXPECT_EQ(result.max, 100.0f);
  EXPECT_EQ(result.last, 100.0f);
}

TEST(M4Tree, InfinityValues) {
  M4Tree tree;
  tree.append(std::numeric_limits<float>::infinity());
  tree.append(-std::numeric_limits<float>::infinity());
  tree.append(5.0f);

  M4Node result = tree.query(0, 3);
  EXPECT_EQ(result.first, std::numeric_limits<float>::infinity());
  EXPECT_EQ(result.min, -std::numeric_limits<float>::infinity());
  EXPECT_EQ(result.max, std::numeric_limits<float>::infinity());
  EXPECT_EQ(result.last, 5.0f);
}

TEST(M4Tree, NaNValuesAreSkipped) {
  M4Tree tree;
  tree.append(5.0f);
  tree.append(std::numeric_limits<float>::quiet_NaN());
  tree.append(10.0f);

  M4Node result = tree.query(0, 3);
  // NaN should not affect first/min/max/last
  EXPECT_EQ(result.first, 5.0f);
  EXPECT_EQ(result.min, 5.0f);
  EXPECT_EQ(result.max, 10.0f);
  EXPECT_EQ(result.last, 10.0f);
}

// =============================================================================
// Power-of-2 Sizing Tests
// =============================================================================

TEST(M4Tree, CapacityIsPowerOfTwo) {
  M4Tree tree(100);
  size_t cap = tree.capacity();
  EXPECT_EQ(cap & (cap - 1), 0u);
  EXPECT_GE(cap, 100u);
}

TEST(M4Tree, ExactPowerOfTwoCapacity) {
  M4Tree tree(64);
  EXPECT_EQ(tree.capacity(), 64u);
}

// =============================================================================
// Stress Tests
// =============================================================================

TEST(M4Tree, StressTestLargeDataset) {
  M4Tree tree;
  const size_t count = 100000;

  for (size_t i = 0; i < count; ++i) {
    float value = std::sin(static_cast<float>(i) * 0.01f);
    tree.append(value);
  }

  EXPECT_EQ(tree.size(), count);

  M4Node full = tree.query(0, count);
  EXPECT_GE(full.max, 0.99f);
  EXPECT_LE(full.min, -0.99f);

  // Verify first/last (sine starts at 0)
  EXPECT_NEAR(full.first, 0.0f, 0.001f);

  // Query middle range
  M4Node middle = tree.query(count / 4, count * 3 / 4);
  EXPECT_LE(middle.min, middle.max);

  // Verify first/last are correct for middle range
  float expected_first = std::sin(static_cast<float>(count / 4) * 0.01f);
  float expected_last = std::sin(static_cast<float>(count * 3 / 4 - 1) * 0.01f);
  EXPECT_NEAR(middle.first, expected_first, 0.001f);
  EXPECT_NEAR(middle.last, expected_last, 0.001f);
}

TEST(M4Tree, RandomAccessQueries) {
  M4Tree tree;
  std::vector<float> values = { 10.0f, 20.0f, 5.0f, 30.0f, 15.0f, 25.0f, 8.0f, 35.0f };
  tree.appendBatch(values.data(), values.size());

  // Test various query patterns
  M4Node r0 = tree.query(0, 1);
  EXPECT_EQ(r0.first, 10.0f);
  EXPECT_EQ(r0.max, 10.0f);

  M4Node r1 = tree.query(2, 3);
  EXPECT_EQ(r1.min, 5.0f);

  M4Node r2 = tree.query(3, 8);
  EXPECT_EQ(r2.first, 30.0f);
  EXPECT_EQ(r2.max, 35.0f);
  EXPECT_EQ(r2.last, 35.0f);

  M4Node r3 = tree.query(0, 8);
  EXPECT_EQ(r3.first, 10.0f);
  EXPECT_EQ(r3.min, 5.0f);
  EXPECT_EQ(r3.max, 35.0f);
  EXPECT_EQ(r3.last, 35.0f);
}

// =============================================================================
// Comparison with Sequential Verification
// =============================================================================

TEST(M4Tree, VerifyAgainstLinearScan) {
  // Verify M4Tree results match linear scan
  M4Tree tree;
  std::vector<float> values;

  // Generate test data
  for (int i = 0; i < 1000; ++i) {
    float v = std::sin(i * 0.1f) * 100.0f;
    values.push_back(v);
    tree.append(v);
  }

  // Test multiple ranges
  for (size_t start = 0; start < 100; start += 17) {
    for (size_t len = 1; len < 50; len += 7) {
      size_t end = std::min(start + len, values.size());
      if (start >= end) {
        continue;
      }

      // Linear scan
      float lin_first = values[start];
      float lin_last = values[end - 1];
      float lin_min = values[start];
      float lin_max = values[start];
      for (size_t i = start; i < end; ++i) {
        lin_min = std::min(lin_min, values[i]);
        lin_max = std::max(lin_max, values[i]);
      }

      // Tree query
      M4Node result = tree.query(start, end);

      EXPECT_EQ(result.first, lin_first) << "first mismatch at [" << start << ", " << end << ")";
      EXPECT_EQ(result.last, lin_last) << "last mismatch at [" << start << ", " << end << ")";
      EXPECT_EQ(result.min, lin_min) << "min mismatch at [" << start << ", " << end << ")";
      EXPECT_EQ(result.max, lin_max) << "max mismatch at [" << start << ", " << end << ")";
    }
  }
}
