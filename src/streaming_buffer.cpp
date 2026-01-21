/**
 * @file streaming_buffer.cpp
 * @brief StreamingBuffer implementation
 */

#include "splot/streaming_buffer.h"
#include "sokol_gfx.h"

#include <cassert>
#include <cstring>

namespace splot {

// Helper to convert BufferType to Sokol buffer usage
static sg_buffer_desc makeBufferDesc(BufferType type, size_t capacity, size_t element_size) {
  sg_buffer_desc desc{};
  desc.size = capacity * element_size;
  desc.usage.stream_update = true;

  if (type == BufferType::VERTEX) {
    desc.usage.vertex_buffer = true;
    desc.label = "splot-streaming-vertex";
  } else {
    desc.usage.index_buffer = true;
    desc.label = "splot-streaming-index";
  }

  return desc;
}

// ============================================================================
// Template instantiations for common types
// ============================================================================

// We need explicit instantiation for the types we use
// LineVertex (44 bytes) and uint32_t (4 bytes) are the main ones

// Forward declaration of LineVertex from line_renderer.cpp
struct LineVertex {
  float p0_x, p0_y;
  float p1_x, p1_y;
  float r, g, b, a;
  float linewidth;
  float vertex_id;
};

// ============================================================================
// StreamingBuffer<float> implementation
// ============================================================================

template <>
void StreamingBuffer<float>::init(size_t initial_capacity) {
  if (initialized_) {
    return;
  }

  data_.reserve(initial_capacity);
  data_.resize(initial_capacity);
  size_ = 0;

  auto desc = makeBufferDesc(type_, initial_capacity, sizeof(float));
  sg_buffer buf = sg_make_buffer(&desc);
  buffer_id_ = buf.id;
  gpu_capacity_ = initial_capacity;

  initialized_ = true;
}

template <>
void StreamingBuffer<float>::shutdown() {
  if (!initialized_) {
    return;
  }

  sg_buffer buf;
  buf.id = static_cast<uint32_t>(buffer_id_);
  sg_destroy_buffer(buf);
  buffer_id_ = 0;

  data_.clear();
  size_ = 0;
  gpu_capacity_ = 0;
  initialized_ = false;
}

template <>
StreamingBuffer<float>::StreamingBuffer(StreamingBuffer&& other) noexcept : type_(other.type_) {
  initialized_ = other.initialized_;
  size_ = other.size_;
  data_ = std::move(other.data_);
  dirty_ = other.dirty_;
  buffer_id_ = other.buffer_id_;
  gpu_capacity_ = other.gpu_capacity_;

  other.initialized_ = false;
  other.buffer_id_ = 0;
}

template <>
StreamingBuffer<float>& StreamingBuffer<float>::operator=(StreamingBuffer&& other) noexcept {
  if (this != &other) {
    shutdown();
    type_ = other.type_;
    initialized_ = other.initialized_;
    size_ = other.size_;
    data_ = std::move(other.data_);
    dirty_ = other.dirty_;
    buffer_id_ = other.buffer_id_;
    gpu_capacity_ = other.gpu_capacity_;

    other.initialized_ = false;
    other.buffer_id_ = 0;
  }
  return *this;
}

template <>
void StreamingBuffer<float>::clear() {
  size_ = 0;
  dirty_.clear();
}

template <>
void StreamingBuffer<float>::ensureCapacity(size_t n) {
  if (n <= data_.size()) {
    return;
  }

  // Geometric growth (power-of-two)
  size_t new_capacity = data_.size() == 0 ? 256 : data_.size();
  while (new_capacity < n) {
    new_capacity *= 2;
  }

  data_.resize(new_capacity);

  // GPU buffer will be recreated on flush if needed
}

template <>
void StreamingBuffer<float>::recreateGpuBuffer(size_t new_capacity) {
  if (buffer_id_ != 0) {
    sg_buffer buf;
    buf.id = static_cast<uint32_t>(buffer_id_);
    sg_destroy_buffer(buf);
  }

  auto desc = makeBufferDesc(type_, new_capacity, sizeof(float));
  sg_buffer buf = sg_make_buffer(&desc);
  buffer_id_ = buf.id;
  gpu_capacity_ = new_capacity;

  // Mark all data as dirty so it gets uploaded
  if (size_ > 0) {
    dirty_.markAllDirty(size_);
  }
}

template <>
void StreamingBuffer<float>::set(size_t index, const float& value) {
  ensureCapacity(index + 1);
  data_[index] = value;
  if (index >= size_) {
    size_ = index + 1;
  }
  dirty_.markDirty(index, 1);
}

template <>
void StreamingBuffer<float>::append(const float& value) {
  ensureCapacity(size_ + 1);
  data_[size_] = value;
  dirty_.markDirty(size_, 1);
  ++size_;
}

template <>
void StreamingBuffer<float>::appendBatch(const float* values, size_t count) {
  if (count == 0) {
    return;
  }
  ensureCapacity(size_ + count);
  std::memcpy(&data_[size_], values, count * sizeof(float));
  dirty_.markDirty(size_, count);
  size_ += count;
}

template <>
void StreamingBuffer<float>::setBatch(size_t index, const float* values, size_t count) {
  if (count == 0) {
    return;
  }
  ensureCapacity(index + count);
  std::memcpy(&data_[index], values, count * sizeof(float));
  if (index + count > size_) {
    size_ = index + count;
  }
  dirty_.markDirty(index, count);
}

template <>
void StreamingBuffer<float>::flush() {
  if (!initialized_ || !dirty_.isDirty()) {
    return;
  }

  // Check if GPU buffer needs to grow
  if (size_ > gpu_capacity_) {
    recreateGpuBuffer(data_.size());
    return;  // recreateGpuBuffer already uploads all data
  }

  // Partial upload of dirty range
  size_t first = dirty_.first();
  size_t count = dirty_.count();

  sg_range range{};
  range.ptr = &data_[first];
  range.size = count * sizeof(float);

  sg_buffer buf;
  buf.id = static_cast<uint32_t>(buffer_id_);

  // Use sg_update_buffer for the dirty range
  // Note: Sokol's sg_update_buffer replaces the entire buffer content.
  // For true partial updates, we'd need a more sophisticated approach.
  // For now, we upload the full used range.
  range.ptr = data_.data();
  range.size = size_ * sizeof(float);
  sg_update_buffer(buf, &range);

  dirty_.clear();
}

template <>
void StreamingBuffer<float>::flushAll() {
  if (!initialized_ || size_ == 0) {
    return;
  }

  if (size_ > gpu_capacity_) {
    recreateGpuBuffer(data_.size());
    return;
  }

  sg_range range{};
  range.ptr = data_.data();
  range.size = size_ * sizeof(float);

  sg_buffer buf;
  buf.id = static_cast<uint32_t>(buffer_id_);
  sg_update_buffer(buf, &range);

  dirty_.clear();
}

template <>
sg_buffer StreamingBuffer<float>::handle() const {
  sg_buffer buf;
  buf.id = static_cast<uint32_t>(buffer_id_);
  return buf;
}

// ============================================================================
// StreamingBuffer<uint32_t> implementation
// ============================================================================

template <>
void StreamingBuffer<uint32_t>::init(size_t initial_capacity) {
  if (initialized_) {
    return;
  }

  data_.reserve(initial_capacity);
  data_.resize(initial_capacity);
  size_ = 0;

  auto desc = makeBufferDesc(type_, initial_capacity, sizeof(uint32_t));
  sg_buffer buf = sg_make_buffer(&desc);
  buffer_id_ = buf.id;
  gpu_capacity_ = initial_capacity;

  initialized_ = true;
}

template <>
void StreamingBuffer<uint32_t>::shutdown() {
  if (!initialized_) {
    return;
  }

  sg_buffer buf;
  buf.id = static_cast<uint32_t>(buffer_id_);
  sg_destroy_buffer(buf);
  buffer_id_ = 0;

  data_.clear();
  size_ = 0;
  gpu_capacity_ = 0;
  initialized_ = false;
}

template <>
StreamingBuffer<uint32_t>::StreamingBuffer(StreamingBuffer&& other) noexcept : type_(other.type_) {
  initialized_ = other.initialized_;
  size_ = other.size_;
  data_ = std::move(other.data_);
  dirty_ = other.dirty_;
  buffer_id_ = other.buffer_id_;
  gpu_capacity_ = other.gpu_capacity_;

  other.initialized_ = false;
  other.buffer_id_ = 0;
}

template <>
StreamingBuffer<uint32_t>& StreamingBuffer<uint32_t>::operator=(StreamingBuffer&& other) noexcept {
  if (this != &other) {
    shutdown();
    type_ = other.type_;
    initialized_ = other.initialized_;
    size_ = other.size_;
    data_ = std::move(other.data_);
    dirty_ = other.dirty_;
    buffer_id_ = other.buffer_id_;
    gpu_capacity_ = other.gpu_capacity_;

    other.initialized_ = false;
    other.buffer_id_ = 0;
  }
  return *this;
}

template <>
void StreamingBuffer<uint32_t>::clear() {
  size_ = 0;
  dirty_.clear();
}

template <>
void StreamingBuffer<uint32_t>::ensureCapacity(size_t n) {
  if (n <= data_.size()) {
    return;
  }

  size_t new_capacity = data_.size() == 0 ? 256 : data_.size();
  while (new_capacity < n) {
    new_capacity *= 2;
  }

  data_.resize(new_capacity);
}

template <>
void StreamingBuffer<uint32_t>::recreateGpuBuffer(size_t new_capacity) {
  if (buffer_id_ != 0) {
    sg_buffer buf;
    buf.id = static_cast<uint32_t>(buffer_id_);
    sg_destroy_buffer(buf);
  }

  auto desc = makeBufferDesc(type_, new_capacity, sizeof(uint32_t));
  sg_buffer buf = sg_make_buffer(&desc);
  buffer_id_ = buf.id;
  gpu_capacity_ = new_capacity;

  if (size_ > 0) {
    dirty_.markAllDirty(size_);
  }
}

template <>
void StreamingBuffer<uint32_t>::set(size_t index, const uint32_t& value) {
  ensureCapacity(index + 1);
  data_[index] = value;
  if (index >= size_) {
    size_ = index + 1;
  }
  dirty_.markDirty(index, 1);
}

template <>
void StreamingBuffer<uint32_t>::append(const uint32_t& value) {
  ensureCapacity(size_ + 1);
  data_[size_] = value;
  dirty_.markDirty(size_, 1);
  ++size_;
}

template <>
void StreamingBuffer<uint32_t>::appendBatch(const uint32_t* values, size_t count) {
  if (count == 0) {
    return;
  }
  ensureCapacity(size_ + count);
  std::memcpy(&data_[size_], values, count * sizeof(uint32_t));
  dirty_.markDirty(size_, count);
  size_ += count;
}

template <>
void StreamingBuffer<uint32_t>::setBatch(size_t index, const uint32_t* values, size_t count) {
  if (count == 0) {
    return;
  }
  ensureCapacity(index + count);
  std::memcpy(&data_[index], values, count * sizeof(uint32_t));
  if (index + count > size_) {
    size_ = index + count;
  }
  dirty_.markDirty(index, count);
}

template <>
void StreamingBuffer<uint32_t>::flush() {
  if (!initialized_ || !dirty_.isDirty()) {
    return;
  }

  if (size_ > gpu_capacity_) {
    recreateGpuBuffer(data_.size());
    return;
  }

  sg_range range{};
  range.ptr = data_.data();
  range.size = size_ * sizeof(uint32_t);

  sg_buffer buf;
  buf.id = static_cast<uint32_t>(buffer_id_);
  sg_update_buffer(buf, &range);

  dirty_.clear();
}

template <>
void StreamingBuffer<uint32_t>::flushAll() {
  if (!initialized_ || size_ == 0) {
    return;
  }

  if (size_ > gpu_capacity_) {
    recreateGpuBuffer(data_.size());
    return;
  }

  sg_range range{};
  range.ptr = data_.data();
  range.size = size_ * sizeof(uint32_t);

  sg_buffer buf;
  buf.id = static_cast<uint32_t>(buffer_id_);
  sg_update_buffer(buf, &range);

  dirty_.clear();
}

template <>
sg_buffer StreamingBuffer<uint32_t>::handle() const {
  sg_buffer buf;
  buf.id = static_cast<uint32_t>(buffer_id_);
  return buf;
}

}  // namespace splot
