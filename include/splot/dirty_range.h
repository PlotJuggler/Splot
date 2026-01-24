/**
 * @file dirty_range.h
 * @brief Dirty tracking utility for partial GPU buffer updates
 *
 * Based on Datoviz's DvzDual pattern. Tracks which portions of a
 * buffer have been modified to minimize GPU upload bandwidth.
 */

#ifndef SPLOT_DIRTY_RANGE_H
#define SPLOT_DIRTY_RANGE_H

#include <algorithm>
#include <cstddef>
#include <cstdint>
#include <limits>

namespace splot {

/**
 * @brief Tracks dirty (modified) ranges for efficient partial updates
 *
 * Usage:
 *   DirtyRange dirty;
 *   dirty.markDirty(10, 5);  // Items 10-14 modified
 *   dirty.markDirty(20, 3);  // Items 20-22 modified
 *   // Dirty range is now [10, 23) - contiguous range covering both
 *
 *   if (dirty.isDirty()) {
 *       uploadPartial(dirty.first(), dirty.count(), data + dirty.first());
 *       dirty.clear();
 *   }
 */
class DirtyRange {
public:
  /**
   * @brief Mark a range of items as dirty
   * @param first Index of first dirty item
   * @param count Number of dirty items (must be > 0)
   *
   * Multiple calls accumulate into the smallest contiguous range
   * that covers all dirty regions.
   */
  void markDirty(size_t first, size_t count) {
    if (count == 0) {
      return;
    }
    // Saturate to prevent unsigned overflow
    size_t last = (count > std::numeric_limits<size_t>::max() - first) ?
                      std::numeric_limits<size_t>::max() :
                      first + count;
    dirty_first_ = std::min(dirty_first_, first);
    dirty_last_ = std::max(dirty_last_, last);
  }

  /**
   * @brief Mark entire range as dirty
   * @param total_count Total number of items
   */
  void markAllDirty(size_t total_count) {
    dirty_first_ = 0;
    dirty_last_ = total_count;
  }

  /**
   * @brief Clear dirty state (call after upload)
   */
  void clear() {
    dirty_first_ = std::numeric_limits<size_t>::max();
    dirty_last_ = 0;
  }

  /**
   * @brief Check if any data is dirty
   */
  [[nodiscard]] bool isDirty() const {
    return dirty_first_ < dirty_last_;
  }

  /**
   * @brief Get index of first dirty item
   */
  [[nodiscard]] size_t first() const {
    return dirty_first_;
  }

  /**
   * @brief Get index one past the last dirty item
   */
  [[nodiscard]] size_t last() const {
    return dirty_last_;
  }

  /**
   * @brief Get number of dirty items
   */
  [[nodiscard]] size_t count() const {
    return isDirty() ? (dirty_last_ - dirty_first_) : 0;
  }

private:
  size_t dirty_first_ = std::numeric_limits<size_t>::max();
  size_t dirty_last_ = 0;
};

}  // namespace splot

#endif  // SPLOT_DIRTY_RANGE_H
