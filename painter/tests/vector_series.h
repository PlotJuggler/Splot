// SPDX-License-Identifier: Apache-2.0
#pragma once

#include <QPointF>
#include <QRectF>

#include <atomic>
#include <cstddef>
#include <cstdint>
#include <optional>
#include <utility>
#include <vector>

#include "splot/scene/series_data.h"

namespace splot {

/// Samples in memory. Counts how often they are read.
class VectorSeries : public SeriesData {
public:
  explicit VectorSeries(std::vector<QPointF> samples) : samples_(std::move(samples)) {
    static std::atomic<std::uint64_t> counter{ 0 };
    revision_ = ++counter;
  }

  std::size_t size() const override {
    return samples_.size();
  }
  QPointF sample(std::size_t index) const override {
    ++reads;
    return samples_[index];
  }
  QRectF boundingRect() const override {
    return {};
  }
  std::optional<std::uint64_t> contentRevision() const override {
    return revision_;
  }

  const std::vector<QPointF>& samples() const {
    return samples_;
  }

  std::optional<bool> sortedInX() const override {
    return sorted;
  }

  mutable std::size_t reads = 0;
  std::optional<bool> sorted;  ///< What the series says of itself.

private:
  std::vector<QPointF> samples_;
  std::uint64_t revision_ = 0;
};

}  // namespace splot
