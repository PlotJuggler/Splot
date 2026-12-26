// SPDX-License-Identifier: Apache-2.0
#pragma once

#include "splot/scene/scene.h"

class QPainter;

namespace splot {

/// Fills the background of `scene.contents` and draws every item in order, clipped to it. The
/// painter's coordinates are the canvas coordinates of the scene; its state is restored. A clip it
/// already has stays in force.
///
/// Curves, grid lines and markers are placed on whole logical pixels, as Qwt does on a raster
/// device. A curve's area brush, its fitting and an Unsupported
/// style are not drawn; an Unsupported symbol becomes a filled square. Each is logged once.
///
/// Whether a series is sorted in X is remembered by its contentRevision(). A series without one is
/// checked again on every call.
void paintScene(QPainter& painter, const Scene& scene);

}  // namespace splot
