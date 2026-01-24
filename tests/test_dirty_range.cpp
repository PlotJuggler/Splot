/**
 * @file test_dirty_range.cpp
 * @brief Unit tests for DirtyRange utility
 */

#include <gtest/gtest.h>
#include <splot/dirty_range.h>

#include <limits>

using namespace splot;

TEST(DirtyRange, InitiallyClean) {
  DirtyRange range;
  EXPECT_FALSE(range.isDirty());
  EXPECT_EQ(range.count(), 0U);
}

TEST(DirtyRange, MarkDirtyBasic) {
  DirtyRange range;
  range.markDirty(10, 5);
  EXPECT_TRUE(range.isDirty());
  EXPECT_EQ(range.first(), 10U);
  EXPECT_EQ(range.last(), 15U);
  EXPECT_EQ(range.count(), 5U);
}

TEST(DirtyRange, MarkDirtyMergesRanges) {
  DirtyRange range;
  range.markDirty(10, 5);  // [10, 15)
  range.markDirty(20, 3);  // [20, 23)
  EXPECT_EQ(range.first(), 10U);
  EXPECT_EQ(range.last(), 23U);
  EXPECT_EQ(range.count(), 13U);
}

TEST(DirtyRange, MarkDirtyZeroCount) {
  DirtyRange range;
  range.markDirty(10, 0);
  EXPECT_FALSE(range.isDirty());
}

TEST(DirtyRange, ClearResets) {
  DirtyRange range;
  range.markDirty(10, 5);
  range.clear();
  EXPECT_FALSE(range.isDirty());
  EXPECT_EQ(range.count(), 0U);
}

TEST(DirtyRange, OverflowProtection) {
  DirtyRange range;
  // first + count would overflow size_t
  size_t first = std::numeric_limits<size_t>::max() - 5;
  size_t count = 100;

  range.markDirty(first, count);

  // Must not produce an inverted range (last < first) due to overflow
  if (range.isDirty()) {
    EXPECT_GE(range.last(), range.first())
        << "Overflow produced inverted range: first=" << range.first() << " last=" << range.last();
  }
  // The dirty range must not wrap around to a small value
  EXPECT_GT(range.last(), first) << "last() wrapped around due to overflow";
}

TEST(DirtyRange, MaxSizeOverflow) {
  DirtyRange range;
  size_t first = std::numeric_limits<size_t>::max();
  size_t count = 1;

  range.markDirty(first, count);

  // first + count = SIZE_MAX + 1 = 0 (overflow!)
  // The range must handle this safely
  if (range.isDirty()) {
    EXPECT_GE(range.last(), range.first())
        << "Overflow: last=" << range.last() << " < first=" << range.first();
  }
}
