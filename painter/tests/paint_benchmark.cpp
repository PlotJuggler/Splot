// SPDX-License-Identifier: Apache-2.0
// Prints how long a curve takes to paint on a 1000 x 600 image: paintScene() and PlotJuggler's Qwt
// canvas. Run by hand: bench_painter [part of the names of the cases to run]
#include <QApplication>
#include <QElapsedTimer>

#include <cstdio>
#include <cstring>

#include "qwt_reference_plot.h"
#include "splot/painter/scene_painter.h"
#include "vector_series.h"

namespace splot {
namespace {

const char* name_filter = "";

/// The median of five runs, in milliseconds.
template <class Function>
double measure(const Function& function) {
  std::vector<double> times;
  for (int i = 0; i < 5; ++i) {
    QElapsedTimer timer;
    timer.start();
    function();
    times.push_back(static_cast<double>(timer.nsecsElapsed()) * 1e-6);
  }
  std::sort(times.begin(), times.end());
  return times[times.size() / 2U];
}

/// A new revision for every scene, as a curve that is being streamed to.
class StreamedSeries : public VectorSeries {
public:
  using VectorSeries::VectorSeries;
  std::optional<std::uint64_t> contentRevision() const override {
    return std::nullopt;
  }
};

template <class Series>
void run(const char* name, std::size_t count, SceneCurve::Style style, double view_begin,
         double view_end, Qt::PenStyle pen = Qt::SolidLine, const SceneSymbol& symbol = {}) {
  if (std::strstr(name, name_filter) == nullptr) {
    return;
  }
  std::vector<QPointF> samples;
  samples.reserve(count);
  std::uint32_t noise = 1;
  for (std::size_t i = 0; i < count; ++i) {
    noise = noise * 1664525U + 1013904223U;
    const double x = static_cast<double>(i) / static_cast<double>(count);
    samples.emplace_back(x, std::sin(x * 20.0) + static_cast<double>(noise >> 16U) / 65536.0);
  }
  SceneCurve curve;
  curve.series = std::make_shared<Series>(std::move(samples));
  curve.style = style;
  curve.antialiased = true;
  curve.pen = QPen(QColor(31, 119, 180), 1.4, pen);
  curve.symbol = symbol;
  Scene scene;
  scene.background = Qt::white;
  scene.x_map.setScaleInterval(view_begin, view_end);
  scene.y_map.setScaleInterval(-2, 3);
  scene.items.emplace_back(curve);
  ReferencePlot plot(scene, { 1060, 640 });
  // The splot side on exactly 1000 x 600; the Qwt canvas is as near as its axes leave it.
  const QSize size(1000, 600);
  scene.contents = QRectF(QPointF(), size);
  scene.x_map.setPaintInterval(0, size.width() - 1);
  scene.y_map.setPaintInterval(size.height() - 1, 0);
  const double splot = measure([&] {
    QImage image(size, QImage::Format_ARGB32_Premultiplied);
    QPainter painter(&image);
    paintScene(painter, scene);
  });
  const double qwt = measure([&] { plot.render(); });
  std::printf("%-28s %9zu samples   splot %8.2f ms   qwt %8.2f ms (%d x %d)\n", name, count, splot,
              qwt, plot.canvasSize().width(), plot.canvasSize().height());
  std::fflush(stdout);
}

}  // namespace
}  // namespace splot

int main(int argc, char** argv) {
  // Never a window on the user's display.
  qputenv("QT_QPA_PLATFORM", "offscreen");
  const QApplication app(argc, argv);
  using namespace splot;
  using Style = SceneCurve::Style;
  name_filter = argc > 1 ? argv[1] : "";
  for (const std::size_t count : { std::size_t{ 1000000 }, std::size_t{ 10000000 } }) {
    run<VectorSeries>("lines, all in view", count, Style::Lines, 0.0, 1.0);
    run<StreamedSeries>("lines, all, no revision", count, Style::Lines, 0.0, 1.0);
    run<VectorSeries>("lines, 1% in view", count, Style::Lines, 0.5, 0.51);
    run<VectorSeries>("dashed lines, all in view", count, Style::Lines, 0.0, 1.0, Qt::DashLine);
    run<VectorSeries>("dashed lines, 1% in view", count, Style::Lines, 0.5, 0.51, Qt::DashLine);
    run<VectorSeries>("steps, all in view", count, Style::Steps, 0.0, 1.0);
    run<VectorSeries>("sticks, all in view", count, Style::Sticks, 0.0, 1.0);
    run<VectorSeries>("dots, all in view", count, Style::Dots, 0.0, 1.0);
  }
  const QBrush fill(QColor(214, 39, 40));
  const SceneSymbol small{ SceneSymbol::Style::Ellipse, { 5, 5 }, QPen(Qt::black), fill };
  const SceneSymbol large{ SceneSymbol::Style::Diamond, { 15, 15 }, QPen(Qt::black), fill };
  for (const std::size_t count : { std::size_t{ 1000 }, std::size_t{ 100000 } }) {
    run<VectorSeries>("ellipses of 5", count, Style::None, 0.0, 1.0, Qt::SolidLine, small);
    run<VectorSeries>("diamonds of 15", count, Style::None, 0.0, 1.0, Qt::SolidLine, large);
  }
  return 0;
}
