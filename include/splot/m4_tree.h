/**
 * @file m4_tree.h
 * @brief Array-based M4 segment tree for error-free range queries
 *
 * M4 algorithm stores 4 values per range (first, min, max, last) instead of
 * 2 (min, max), eliminating false pixel artifacts in line visualization.
 *
 * Research basis: Jugel et al., 2014 VLDB - M4 produces 0 false pixels
 * vs ~30 for min-max only.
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

#ifndef SPLOT_M4_TREE_H
#define SPLOT_M4_TREE_H

#include <cstddef>
#include <vector>
#include <limits>
#include <algorithm>
#include <cmath>

namespace splot {

/**
 * @brief Node storing first, min, max, last values for a range
 *
 * The M4 algorithm preserves temporal ordering by tracking:
 * - first: First value entering the range (from left boundary)
 * - min: Minimum value in the range
 * - max: Maximum value in the range
 * - last: Last value exiting the range (from right boundary)
 */
struct M4Node {
  float first;  ///< First Y value in range (left boundary)
  float min;    ///< Minimum Y value in range
  float max;    ///< Maximum Y value in range
  float last;   ///< Last Y value in range (right boundary)

  /**
   * @brief Identity element for combine operation
   * @return Node with first=+INF, min=+INF, max=-INF, last=-INF
   *
   * The identity element is designed so that:
   * - combine(identity, x) == x
   * - combine(x, identity) == x
   */
  static M4Node identity() {
    return {
      std::numeric_limits<float>::infinity(),   // first
      std::numeric_limits<float>::infinity(),   // min
      -std::numeric_limits<float>::infinity(),  // max
      -std::numeric_limits<float>::infinity()   // last
    };
  }

  /**
   * @brief Combine two nodes (asymmetric operation)
   *
   * Key difference from MinMax: combine is NOT commutative.
   * - first comes from left subtree (preserves entry point)
   * - last comes from right subtree (preserves exit point)
   * - min/max are symmetric as usual
   *
   * Special handling for identity nodes to make combine associative:
   * - combine(identity, x) == x
   * - combine(x, identity) == x
   */
  static M4Node combine(const M4Node& left, const M4Node& right) {
    // Handle identity cases - identity should be neutral
    bool left_is_identity = left.min > left.max;  // min=+INF, max=-INF
    bool right_is_identity = right.min > right.max;

    if (left_is_identity && right_is_identity) {
      return identity();
    }
    if (left_is_identity) {
      return right;
    }
    if (right_is_identity) {
      return left;
    }

    return {
      left.first,                          // First from left subtree
      std::min(left.min, right.min),       // Min of both
      std::max(left.max, right.max),       // Max of both
      right.last                           // Last from right subtree
    };
  }

  /**
   * @brief Create a leaf node from a single value
   * @param y The Y value
   * @return Node with first=min=max=last=y
   */
  static M4Node leaf(float y) {
    return { y, y, y, y };
  }

  /**
   * @brief Check if this is an identity (empty) node
   */
  bool isIdentity() const {
    return min > max;  // Identity has min=+INF, max=-INF
  }
};

/**
 * @brief Array-based M4 segment tree for O(log n) range queries
 *
 * Designed for error-free time series decimation: reduce millions of points
 * to ~1000 M4 records (first, min, max, last per pixel column).
 *
 * Memory usage: 16 bytes per leaf (4 floats) vs 8 bytes for MinMaxTree.
 * Total overhead: ~5x raw data (vs ~2.5x for MinMaxTree).
 */
class M4Tree {
public:
  /**
   * @brief Construct tree with given initial capacity
   * @param initial_capacity Minimum number of elements (rounded up to power of 2)
   */
  explicit M4Tree(size_t initial_capacity = 16);

  /**
   * @brief Query M4 values over range [left, right)
   * @param left Start index (inclusive)
   * @param right End index (exclusive)
   * @return M4Node with first, min, max, last of range
   */
  M4Node query(size_t left, size_t right) const;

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
   * @return Value at index (the first/min/max/last are all equal for leaves)
   */
  float operator[](size_t index) const;

private:
  std::vector<M4Node> nodes_;  ///< Tree nodes: index 0 unused, 1=root, [N,2N-1]=leaves
  size_t capacity_;            ///< Number of leaf slots (power of 2)
  size_t size_;                ///< Actual number of elements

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

#endif  // SPLOT_M4_TREE_H
