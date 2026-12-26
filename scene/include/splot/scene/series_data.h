// SPDX-License-Identifier: Apache-2.0
#pragma once

#include <QPointF>
#include <QRectF>
#include <cstddef>
#include <cstdint>
#include <optional>

namespace splot {

/// The samples of one curve, indexed, in scale units. A sample may be NaN or infinite: the curve
/// has a gap there.
class SeriesData {
public:
  SeriesData() = default;
  SeriesData(const SeriesData&) = delete;
  SeriesData& operator=(const SeriesData&) = delete;
  virtual ~SeriesData() = default;

  [[nodiscard]] virtual std::size_t size() const = 0;
  [[nodiscard]] virtual QPointF sample(std::size_t index) const = 0;
  [[nodiscard]] virtual QRectF boundingRect() const = 0;

  /// Whether X never decreases and is never NaN, as far as the producer knows; nullopt: unknown,
  /// the painter reads all samples to find out, again for every new contentRevision(). A wrong
  /// `true` makes the painter leave out samples.
  [[nodiscard]] virtual std::optional<bool> sortedInX() const {
    return std::nullopt;
  }

  /// Changes whenever size() or what sample() returns changes, also when a wrapper applies another
  /// transformation to the same source samples. A painter keeps its geometry while the revision
  /// stands, and identifies the content by the revision alone, so two series of one process never
  /// share a value, even one after the other at the same address. nullopt: unknown, the samples may
  /// have changed in place and only a rebuild is safe.
  [[nodiscard]] virtual std::optional<std::uint64_t> contentRevision() const = 0;

  /// The object that holds the samples. An adapter made anew for every scene returns the object it
  /// reads, so that the same data is recognised in the next scene.
  [[nodiscard]] virtual const void* identity() const {
    return this;
  }
};

}  // namespace splot
