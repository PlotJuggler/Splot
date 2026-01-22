/**
 * @file m4_tree.cpp
 * @brief Implementation of M4Tree - array-based M4 segment tree
 *
 * Memory layout (bottom-up segment tree):
 *   Index: [0]   [1]   [2]   [3]   ...   [N-1]   [N]   [N+1] ... [2N-1]
 *         unused root   L1    R1   ... internal leaf0 leaf1 ... leafN-1
 *
 * Navigation: parent = i >> 1, left child = i << 1, right child = (i << 1) | 1
 */

#include <splot/m4_tree.h>
#include <stdexcept>

namespace splot {

size_t M4Tree::nextPowerOf2(size_t n) {
  if (n == 0) {
    return 1;
  }
  // If already a power of 2, return it
  if ((n & (n - 1)) == 0) {
    return n;
  }
  // Find next power of 2
  size_t power = 1;
  while (power < n) {
    power <<= 1;
  }
  return power;
}

M4Tree::M4Tree(size_t initial_capacity)
  : capacity_(nextPowerOf2(initial_capacity < 1 ? 1 : initial_capacity)), size_(0) {
  // Allocate 2*capacity nodes: indices 0..capacity-1 for internal, capacity..2*capacity-1 for
  // leaves. Index 0 is unused, 1 is root, etc.
  nodes_.resize(2 * capacity_, M4Node::identity());
}

M4Node M4Tree::query(size_t left, size_t right) const {
  // Handle edge cases
  if (left >= right) {
    return M4Node::identity();
  }

  // Clamp to actual size
  if (right > size_) {
    right = size_;
  }
  if (left >= right) {
    return M4Node::identity();
  }

  // Convert to leaf indices in the tree
  size_t l = left + capacity_;
  size_t r = right + capacity_;

  // Use raw pointer to avoid operator[] overhead in hot loop
  const M4Node* nodes = nodes_.data();

  // For M4, we need to track left and right results separately
  // because combine is NOT commutative (first from left, last from right)
  M4Node left_result = M4Node::identity();
  M4Node right_result = M4Node::identity();

  // Bottom-up query: process leaves and move up
  while (l < r) {
    // If l is a right child, include it and move to next subtree
    if ((l & 1) != 0) {
      left_result = M4Node::combine(left_result, nodes[l]);
      ++l;
    }
    // If r is a right child, include r-1 (the left sibling)
    if ((r & 1) != 0) {
      --r;
      right_result = M4Node::combine(nodes[r], right_result);
    }
    // Move up to parent level
    l >>= 1;
    r >>= 1;
  }

  // Combine left and right results (order matters!)
  return M4Node::combine(left_result, right_result);
}

void M4Tree::append(float y) {
  // Grow if needed
  if (size_ >= capacity_) {
    grow();
  }

  // Handle NaN: treat as identity (don't affect M4 values)
  M4Node node;
  if (std::isnan(y)) {
    node = M4Node::identity();
  } else {
    node = M4Node::leaf(y);
  }

  // Insert at leaf position
  size_t leaf_index = size_ + capacity_;
  nodes_[leaf_index] = node;
  ++size_;

  // Propagate up to update internal nodes
  propagateUp(leaf_index);
}

void M4Tree::appendBatch(const float* values, size_t count) {
  if (count == 0) {
    return;
  }

  // Ensure capacity
  while (size_ + count > capacity_) {
    grow();
  }

  // Insert all leaves using raw pointer for performance
  size_t start_leaf = size_ + capacity_;
  M4Node* nodes = nodes_.data() + start_leaf;
  for (size_t i = 0; i < count; ++i) {
    float y = values[i];
    if (std::isnan(y)) {
      nodes[i] = M4Node::identity();
    } else {
      nodes[i] = M4Node::leaf(y);
    }
  }

  size_t end_leaf = start_leaf + count;
  size_ += count;

  // Rebuild internal nodes for the affected range
  rebuildRange(start_leaf, end_leaf);
}

size_t M4Tree::size() const {
  return size_;
}

size_t M4Tree::capacity() const {
  return capacity_;
}

void M4Tree::reserve(size_t n) {
  size_t new_capacity = nextPowerOf2(n);
  if (new_capacity <= capacity_) {
    return;
  }

  // Create new tree with larger capacity
  std::vector<M4Node> new_nodes(2 * new_capacity, M4Node::identity());

  // Copy leaves to new positions using raw pointers
  const M4Node* src = nodes_.data() + capacity_;
  M4Node* dst = new_nodes.data() + new_capacity;
  for (size_t i = 0; i < size_; ++i) {
    dst[i] = src[i];
  }

  nodes_ = std::move(new_nodes);
  capacity_ = new_capacity;

  // Rebuild all internal nodes
  rebuildRange(capacity_, capacity_ + size_);
}

void M4Tree::clear() {
  size_ = 0;
  // Reset all nodes to identity
  std::fill(nodes_.begin(), nodes_.end(), M4Node::identity());
}

float M4Tree::operator[](size_t index) const {
  if (index >= size_) {
    return 0.0F;  // Or could throw
  }
  // Return the first value (which equals min=max=last for a single-element leaf)
  return nodes_[capacity_ + index].first;
}

void M4Tree::grow() {
  size_t new_capacity = capacity_ * 2;
  std::vector<M4Node> new_nodes(2 * new_capacity, M4Node::identity());

  // Copy leaves to new positions using raw pointers
  const M4Node* src = nodes_.data() + capacity_;
  M4Node* dst = new_nodes.data() + new_capacity;
  for (size_t i = 0; i < size_; ++i) {
    dst[i] = src[i];
  }

  nodes_ = std::move(new_nodes);
  capacity_ = new_capacity;

  // Rebuild internal nodes for existing data
  if (size_ > 0) {
    rebuildRange(capacity_, capacity_ + size_);
  }
}

void M4Tree::propagateUp(size_t leaf_index) {
  // Use raw pointer for performance
  M4Node* nodes = nodes_.data();

  size_t i = leaf_index >> 1;  // Start at parent
  while (i >= 1) {
    size_t left = i << 1;
    size_t right = left | 1;
    M4Node new_value = M4Node::combine(nodes[left], nodes[right]);

    // Early exit if no change (optimization)
    // Compare all four fields
    if (nodes[i].first == new_value.first &&
        nodes[i].min == new_value.min &&
        nodes[i].max == new_value.max &&
        nodes[i].last == new_value.last) {
      break;
    }

    nodes[i] = new_value;
    i >>= 1;
  }
}

void M4Tree::rebuildRange(size_t start_leaf, size_t end_leaf) {
  // Rebuild internal nodes level by level, from leaves up to root
  // This is more efficient than propagateUp for each leaf when doing batch inserts

  // Use raw pointer for performance in hot loop
  M4Node* nodes = nodes_.data();

  size_t left = start_leaf;
  size_t right = end_leaf;

  while (left > 1) {
    // Move to parent level
    left >>= 1;
    right = (right + 1) >> 1;  // Round up for right boundary

    // Update all parents in this range
    for (size_t i = left; i < right; ++i) {
      size_t left_child = i << 1;
      size_t right_child = left_child | 1;
      nodes[i] = M4Node::combine(nodes[left_child], nodes[right_child]);
    }
  }
}

}  // namespace splot
