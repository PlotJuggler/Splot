// SPDX-License-Identifier: Apache-2.0
#pragma once

#include <QBrush>
#include <QColor>
#include <QFont>
#include <QPen>
#include <QPointF>
#include <QRectF>
#include <QSize>
#include <QString>
#include <Qt>
#include <cstdint>
#include <functional>
#include <memory>
#include <optional>
#include <variant>
#include <vector>

#include "splot/axis/scale_div.h"
#include "splot/axis/scale_map.h"
#include "splot/scene/series_data.h"

class QPainter;

namespace splot {

// What a painter reads to draw one plot canvas: plain values, taken from the plot for one frame.
//
// The `id` of an item is opaque and never dereferenced. It is the same in every scene as long as
// the plot holds the same item: painters key retained geometry on it, so it must not be null when a
// painter retains geometry. An id that is not null is unique among ALL items of one scene, whatever
// their types.
//
// `antialiased` is what QPainter::Antialiasing is while the item is drawn. Never antialiased, also
// when it is set: the lines of Sticks, and the symbols Rect, Cross, HLine and VLine.

struct SceneSymbol {
  enum class Style {
    None,
    Ellipse,
    Rect,
    Diamond,
    UpTriangle,
    DownTriangle,
    LeftTriangle,
    RightTriangle,
    Hexagon,
    Cross,   ///< A plus sign.
    XCross,  ///< A diagonal cross.
    HLine,
    VLine,
    Star,         ///< Cross and XCross together.
    Unsupported,  ///< A style the scene cannot describe.
  };

  Style style = Style::None;
  QSize size;  ///< Nothing is drawn unless both sides are positive.
  QPen pen = QPen(Qt::NoPen);
  QBrush brush;
};

struct SceneCurve {
  enum class Style {
    None,  ///< Symbols only.
    Lines,
    Sticks,
    Steps,
    Dots,
    Unsupported,  ///< A style the scene cannot describe: its symbols can still be drawn.
  };

  const void* id = nullptr;
  bool antialiased = false;                  ///< Of the curve and of its symbols.
  QString name;                              ///< For diagnostics.
  std::shared_ptr<const SeriesData> series;  ///< May be null: nothing to draw.
  Style style = Style::Lines;
  bool steps_inverted = false;
  Qt::Orientation orientation = Qt::Vertical;
  QPen pen;
  double baseline = 0.0;   ///< Where sticks start, in scale units.
  double dot_width = 0.0;  ///< With Lines, a square dot this wide on every sample; <= 0: none.
  SceneSymbol symbol;
  // Asked of the curve, for a painter to draw or to report as missing.
  QBrush area_brush;    ///< Fills the area down to the baseline.
  bool fitted = false;  ///< A smooth curve through the samples.
};

struct SceneGrid {
  const void* id = nullptr;
  bool antialiased = false;
  bool x_major = true;
  bool y_major = true;
  bool x_minor = false;  ///< Medium and minor ticks; needs x_major.
  bool y_minor = false;  ///< Medium and minor ticks; needs y_major.
  QPen major_pen;
  QPen minor_pen;
};

/// Lines across the canvas and a symbol at one position. Its label is a ScenePaintedItem.
struct SceneMarker {
  enum class LineStyle { None, HLine, VLine, Cross };

  const void* id = nullptr;
  bool antialiased = false;
  LineStyle line_style = LineStyle::None;
  QPen line_pen;
  QPointF position;  ///< In scale units.
  SceneSymbol symbol;
};

/// Anything that draws itself with QPainter. The functions may read the plot the scene was taken
/// from: they are valid until it changes.
///
/// A painter calls draw() with its state saved before and restored after, and with
/// - the clip: Scene::contents, inside the clip that the caller had set;
/// - the font: Scene::font;
/// - the pen: QPen(), black and one pixel wide, and no brush;
/// - QPainter::Antialiasing: `antialiased`;
/// - the opacity and the transformation: as the caller left them.
struct ScenePaintedItem {
  enum class Kind { Legend, Marker, Item };

  const void* id = nullptr;
  bool antialiased = false;
  Kind kind = Kind::Item;
  std::function<void(QPainter*)> draw;  ///< In canvas coordinates. Never empty.
  std::function<QRectF()> bounds;  ///< The rectangle draw() fills; empty when not known beforehand.
};

using SceneItem = std::variant<SceneGrid, SceneCurve, SceneMarker, ScenePaintedItem>;

struct Scene {
  QRectF contents;  ///< The canvas without its margins, in canvas coordinates.
  QFont font;
  QColor background;
  ScaleMap x_map;
  ScaleMap y_map;
  ScaleDiv x_div;
  ScaleDiv y_div;
  /// Tells apart two mappings from the plot's data to scale units that may give the same maps and
  /// ticks. nullopt: unknown, retained geometry is never safe to reuse.
  std::optional<std::uint64_t> mapping_key = 0;
  std::vector<SceneItem> items;  ///< The visible items in paint order.
};

}  // namespace splot
