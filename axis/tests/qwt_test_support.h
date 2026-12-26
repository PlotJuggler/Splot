// SPDX-License-Identifier: Apache-2.0
// Shared by the tests that compare with Qwt.
#pragma once

#include <qwt_date_scale_engine.h>

#include <QDateTime>
#include <QList>

#include <cmath>
#include <cstdint>
#include <random>

#include "splot/axis/tick_label.h"

namespace splot {

/// PlotJuggler's PlotTimeScaleEngine: seconds on the outside, Qwt's UTC milliseconds inside.
class ReferenceTimeEngine : public QwtDateScaleEngine {
public:
  explicit ReferenceTimeEngine(TimeLabelFormat format)
    : QwtDateScaleEngine(Qt::UTC), local_(format == TimeLabelFormat::LOCAL_CLOCK) {
  }

  void autoScale(int max_steps, double& x1, double& x2, double& step) const override {
    QwtLinearScaleEngine::autoScale(max_steps, x1, x2, step);
  }

  QwtScaleDiv divideScale(double x1, double x2, int max_major, int max_minor,
                          double step) const override {
    double offset = 0.0;
    const double year = 365.0 * 86400.0;
    if (local_ && !(std::abs(x1) < year && std::abs(x2) < year)) {
      const qint64 middle = std::llround((x1 + x2) / 2.0);
      offset = QDateTime::fromSecsSinceEpoch(middle).offsetFromUtc();
    }
    const QwtScaleDiv ms_div = QwtDateScaleEngine::divideScale(
        (x1 + offset) * 1000.0, (x2 + offset) * 1000.0, max_major, max_minor, step * 1000.0);
    QList<double> ticks[QwtScaleDiv::NTickTypes];
    for (int type = 0; type < QwtScaleDiv::NTickTypes; ++type) {
      for (const double tick : ms_div.ticks(type)) {
        ticks[type].append(tick / 1000.0 - offset);
      }
    }
    return QwtScaleDiv(x1, x2, ticks);
  }

private:
  bool local_;
};

class Random {
public:
  explicit Random(std::uint64_t seed) : engine_(seed) {
  }

  /// In [low, high). Not std::uniform_real_distribution, whose values depend on the library.
  double uniform(double low, double high) {
    return low + (high - low) * static_cast<double>(engine_() >> 11U) * 0x1p-53;
  }

  double logUniform(double low, double high) {
    return std::exp(uniform(std::log(low), std::log(high)));
  }

  int integer(int low, int high) {
    return low + static_cast<int>(engine_() % static_cast<std::uint64_t>(high - low + 1));
  }

  bool chance(double probability) {
    return uniform(0.0, 1.0) < probability;
  }

private:
  std::mt19937_64 engine_;
};

}  // namespace splot
