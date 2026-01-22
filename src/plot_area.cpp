/**
 * @file plot_area.cpp
 * @brief Implementation of PlotArea canvas and coordinate management
 */

#include <splot/plot_area.h>

namespace splot {

PlotArea::PlotArea() {
  // Initialize with Y-axis inverted by default (0 at bottom in screen coordinates)
  y_scale_.setInverted(true);
  updateScaleMapRanges();
}

void PlotArea::setCanvasSize(int width, int height) {
  canvas_width_ = width;
  canvas_height_ = height;
  updateScaleMapRanges();
}

void PlotArea::setMargins(int left, int right, int top, int bottom) {
  margin_left_ = left;
  margin_right_ = right;
  margin_top_ = top;
  margin_bottom_ = bottom;
  updateScaleMapRanges();
}

int PlotArea::width() const {
  return canvas_width_ - margin_left_ - margin_right_;
}

int PlotArea::height() const {
  return canvas_height_ - margin_top_ - margin_bottom_;
}

void PlotArea::setXRange(double min, double max) {
  x_scale_.setDataRange(min, max);
}

void PlotArea::setYRange(double min, double max) {
  y_scale_.setDataRange(min, max);
}

void PlotArea::autoScale(double x_min, double x_max, double y_min, double y_max, double padding) {
  // Apply padding to both X and Y ranges
  double x_range = x_max - x_min;
  double y_range = y_max - y_min;

  double x_padding = x_range * padding;
  double y_padding = y_range * padding;

  x_scale_.setDataRange(x_min - x_padding, x_max + x_padding);
  y_scale_.setDataRange(y_min - y_padding, y_max + y_padding);
}

void PlotArea::setYAxisInverted(bool inverted) {
  y_scale_.setInverted(inverted);
}

double PlotArea::dataToPixelX(double data) const {
  return x_scale_.transform(data);
}

double PlotArea::dataToPixelY(double data) const {
  return y_scale_.transform(data);
}

double PlotArea::pixelToDataX(double pixel) const {
  return x_scale_.invTransform(pixel);
}

double PlotArea::pixelToDataY(double pixel) const {
  return y_scale_.invTransform(pixel);
}

bool PlotArea::contains(int x, int y) const {
  return x >= left() && x <= right() && y >= top() && y <= bottom();
}

void PlotArea::updateScaleMapRanges() {
  // X: left edge to right edge
  x_scale_.setPixelRange(static_cast<double>(left()), static_cast<double>(right()));

  // Y: top edge to bottom edge
  y_scale_.setPixelRange(static_cast<double>(top()), static_cast<double>(bottom()));
}

// =============================================================================
// Zoom Base Implementation
// =============================================================================

void PlotArea::setZoomBase(const RectF& bounds) {
  zoom_base_ = bounds;
  has_zoom_base_ = bounds.isValid();
}

void PlotArea::clearZoomBase() {
  zoom_base_ = RectF();
  has_zoom_base_ = false;
}

bool PlotArea::hasZoomBase() const {
  return has_zoom_base_;
}

const RectF& PlotArea::zoomBase() const {
  return zoom_base_;
}

void PlotArea::constrainToZoomBase(RectF& rect) const {
  if (!has_zoom_base_ || !rect.isValid()) {
    return;
  }

  // Constrain width/height to not exceed zoom base
  double max_width = zoom_base_.width();
  double max_height = zoom_base_.height();

  if (rect.width() > max_width) {
    rect.setWidth(max_width);
  }
  if (rect.height() > max_height) {
    rect.setHeight(max_height);
  }

  // Constrain position to stay within zoom base
  if (rect.xMin() < zoom_base_.xMin()) {
    rect.setX(zoom_base_.xMin());
  }
  if (rect.xMax() > zoom_base_.xMax()) {
    rect.setX(zoom_base_.xMax() - rect.width());
  }

  if (rect.yMin() < zoom_base_.yMin()) {
    rect.setY(zoom_base_.yMin());
  }
  if (rect.yMax() > zoom_base_.yMax()) {
    rect.setY(zoom_base_.yMax() - rect.height());
  }
}

}  // namespace splot
