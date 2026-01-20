/**
 * @file minmax_tree.h
 * @brief Array-based Min-Max segment tree for efficient range queries
 *
 * Memory layout (bottom-up segment tree):
 * Index: [0]   [1]   [2]   [3]   ...   [N-1]   [N]   [N+1] ... [2N-1]
 *       unused root   L1    R1   ... internal leaf0 leaf1 ... leafN-1
 *
 * - Leaves at indices [N, 2N-1] (N = capacity, power of 2)
 * - Internal nodes at [1, N-1]
 * - Index 0 unused (simplifies navigation math)
 * - Navigation: parent = i >> 1, left child = i << 1, right child = (i << 1) | 1
 */

#ifndef SPLOT_MINMAX_TREE_H
#define SPLOT_MINMAX_TREE_H

#include <cstddef>
#include <vector>
#include <limits>
#include <algorithm>
#include <cmath>

namespace splot {

/**
 * @brief Node storing min and max values for a range
 */
struct MinMaxNode {
  float min;
  float max;

  /**
   * @brief Identity element for combine operation
   * @return Node with min=+INF, max=-INF
   */
  static MinMaxNode identity() {
    return { std::numeric_limits<float>::infinity(), -std::numeric_limits<float>::infinity() };
  }

  /**
   * @brief Combine two nodes by taking min of mins and max of maxes
   */
  static MinMaxNode combine(const MinMaxNode& a, const MinMaxNode& b) {
    return { std::min(a.min, b.min), std::max(a.max, b.max) };
  }
};

/**
 * @brief Array-based Min-Max segment tree for O(log n) range queries
 *
 * Designed for time series decimation: reduce millions of points to
 * ~1000 vertical lines (one min-max pair per pixel column).
 */
class MinMaxTree {
public:
  /**
   * @brief Construct tree with given initial capacity
   * @param initial_capacity Minimum number of elements (rounded up to power of 2)
   */
  explicit MinMaxTree(size_t initial_capacity = 16);

  /**
   * @brief Query min/max over range [left, right)
   * @param left Start index (inclusive)
   * @param right End index (exclusive)
   * @return MinMaxNode with min and max of range
   */
  MinMaxNode query(size_t left, size_t right) const;

  /**
   * @brief Append a single value to the tree
   * @param y Value to append
   */
  void append(float y);

  /**
   * @brief Append multiple values efficiently
   * @param values Pointer to values array
   * @param count Number of values to append
   */
  void appendBatch(const float* values, size_t count);

  /**
   * @brief Get current number of elements
   */
  size_t size() const;

  /**
   * @brief Get current capacity (always power of 2)
   */
  size_t capacity() const;

  /**
   * @brief Reserve capacity for at least n elements
   * @param n Minimum capacity (rounded up to power of 2)
   */
  void reserve(size_t n);

  /**
   * @brief Clear all elements (may retain capacity)
   */
  void clear();

  /**
   * @brief Direct access to leaf value at index
   * @param index Element index (0 to size-1)
   * @return Value at index
   */
  float operator[](size_t index) const;

private:
  std::vector<MinMaxNode> nodes_;  // Tree nodes: index 0 unused, 1=root, [N,2N-1]=leaves
  size_t capacity_;                // Number of leaf slots (power of 2)
  size_t size_;                    // Actual number of elements

  /**
   * @brief Round up to next power of 2
   */
  static size_t nextPowerOf2(size_t n);

  /**
   * @brief Grow capacity to accommodate more elements
   */
  void grow();

  /**
   * @brief Update internal nodes after leaf modification
   * @param leaf_index Index in nodes_ array of modified leaf
   */
  void propagateUp(size_t leaf_index);

  /**
   * @brief Rebuild internal nodes for a range of leaves
   * @param start_leaf Start leaf index (in nodes_ array)
   * @param end_leaf End leaf index (exclusive, in nodes_ array)
   */
  void rebuildRange(size_t start_leaf, size_t end_leaf);
};

}  // namespace splot

#endif  // SPLOT_MINMAX_TREE_H
