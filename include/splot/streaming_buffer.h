/**
 * @file streaming_buffer.h
 * @brief GPU buffer with dirty tracking for efficient streaming updates
 *
 * StreamingBuffer wraps a Sokol GPU buffer with CPU staging and dirty
 * tracking. Only modified portions are uploaded to the GPU.
 */

#ifndef SPLOT_STREAMING_BUFFER_H
#define SPLOT_STREAMING_BUFFER_H

#include "splot/dirty_range.h"

#include <algorithm>
#include <cassert>
#include <cstddef>
#include <cstdint>
#include <cstring>
#include <vector>

// Forward declaration for Sokol types
struct sg_buffer;

namespace splot {

/**
 * @brief GPU buffer type for StreamingBuffer
 */
enum class BufferType {
  VERTEX,  ///< Vertex buffer
  INDEX    ///< Index buffer
};

/**
 * @brief GPU buffer with dirty tracking for efficient partial updates
 *
 * @tparam T Element type (must be trivially copyable)
 *
 * Features:
 * - CPU-side staging buffer with dirty tracking
 * - Geometric growth (power-of-two) to minimize reallocations
 * - Only uploads dirty ranges to GPU
 * - Not thread-safe: all access must be from a single thread (typically the render thread)
 *
 * Usage:
 *   StreamingBuffer<Vertex> buffer(BufferType::VERTEX);
 *   buffer.init(1024);  // Initial capacity
 *
 *   // Modify data
 *   buffer.set(0, vertex1);
 *   buffer.append(vertex2);
 *
 *   // Upload to GPU (only dirty portions)
 *   buffer.flush();
 *   buffer.bind(0);  // Bind to slot 0
 */
template <typename T>
class StreamingBuffer {
public:
  explicit StreamingBuffer(BufferType type) : type_(type) {
  }

  ~StreamingBuffer() {
    shutdown();
  }

  // Non-copyable, movable
  StreamingBuffer(const StreamingBuffer&) = delete;
  StreamingBuffer& operator=(const StreamingBuffer&) = delete;
  StreamingBuffer(StreamingBuffer&& other) noexcept;
  StreamingBuffer& operator=(StreamingBuffer&& other) noexcept;

  /**
   * @brief Initialize with initial capacity
   * @param initial_capacity Number of elements
   */
  void init(size_t initial_capacity);

  /**
   * @brief Shutdown and release GPU resources
   */
  void shutdown();

  /**
   * @brief Check if initialized
   */
  [[nodiscard]] bool isInitialized() const {
    return initialized_;
  }

  /**
   * @brief Get current element count
   */
  [[nodiscard]] size_t size() const {
    return size_;
  }

  /**
   * @brief Get current capacity
   */
  [[nodiscard]] size_t capacity() const {
    return data_.size();
  }

  /**
   * @brief Clear all data (keeps capacity)
   */
  void clear();

  /**
   * @brief Set element at index (grows if needed)
   * @param index Element index
   * @param value Element value
   */
  void set(size_t index, const T& value);

  /**
   * @brief Append element to end
   * @param value Element value
   */
  void append(const T& value);

  /**
   * @brief Append multiple elements efficiently
   * @param values Pointer to elements
   * @param count Number of elements
   */
  void appendBatch(const T* values, size_t count);

  /**
   * @brief Set multiple elements starting at index
   * @param index Starting index
   * @param values Pointer to elements
   * @param count Number of elements
   */
  void setBatch(size_t index, const T* values, size_t count);

  /**
   * @brief Get element at index (const)
   */
  [[nodiscard]] const T& get(size_t index) const {
    assert(index < size_);
    return data_[index];
  }

  /**
   * @brief Get mutable reference (marks dirty)
   */
  T& getMutable(size_t index) {
    assert(index < size_);
    dirty_.markDirty(index, 1);
    return data_[index];
  }

  /**
   * @brief Get raw data pointer (const)
   */
  [[nodiscard]] const T* data() const {
    return data_.data();
  }

  /**
   * @brief Check if any data is dirty
   */
  [[nodiscard]] bool isDirty() const {
    return dirty_.isDirty();
  }

  /**
   * @brief Upload dirty data to GPU
   *
   * Only uploads the contiguous dirty range. Call this before drawing.
   */
  void flush();

  /**
   * @brief Force full upload to GPU
   *
   * Uploads entire buffer regardless of dirty state.
   */
  void flushAll();

  /**
   * @brief Get the Sokol buffer handle
   */
  [[nodiscard]] sg_buffer handle() const;

private:
  BufferType type_;
  bool initialized_ = false;
  size_t size_ = 0;

  std::vector<T> data_;
  DirtyRange dirty_;

  // Sokol buffer (stored as uint64_t to avoid header dependency)
  uint64_t buffer_id_ = 0;
  size_t gpu_capacity_ = 0;

  /**
   * @brief Ensure capacity for at least n elements
   */
  void ensureCapacity(size_t n);

  /**
   * @brief Recreate GPU buffer with new capacity
   */
  void recreateGpuBuffer(size_t new_capacity);
};

}  // namespace splot

#endif  // SPLOT_STREAMING_BUFFER_H
