// SPDX-License-Identifier: Apache-2.0
#pragma once

#include "splot/scene/scene.h"

class QPainter;

namespace splot {

/// Fills the background of `scene.contents` and draws every item in order, clipped to it. The
/// painter's coordinates are the canvas coordinates of the scene; its state is restored. A clip it
/// already has stays in force. Nothing is painted when `scene.contents` has no area.
///
/// The painter must not be scaled: what is cut off beside the canvas, and the length of dashes, are
/// counted in logical pixels. A device pixel ratio of the paint device is fine.
///
/// Curves, grid lines and markers are placed on whole logical pixels, as Qwt does on a raster
/// device. A curve's area brush, its fitting and an Unsupported
/// style are not drawn; an Unsupported symbol becomes a filled square. Each is logged once.
///
/// The dashes of a curve start at its first point on the canvas, and anew after a gap.
///
/// Positions are doubles. A segment between two samples that are both further than about 1e15
/// pixels from the canvas can be drawn beside its place: neighbouring doubles are 0.125 pixels
/// apart there, and 2 pixels at 1e16. A segment with one end near the canvas keeps its slope up to
/// 1e300 pixels, where positions are cut off.
///
/// Whether a series is sorted in X is asked with sortedInX(). If that is not known, all samples are
/// read, and the result is remembered by contentRevision(). A series without a revision is checked
/// again on every call.
void paintScene(QPainter& painter, const Scene& scene);

}  // namespace splot
