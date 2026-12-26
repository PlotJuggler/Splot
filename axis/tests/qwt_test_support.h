// SPDX-License-Identifier: Apache-2.0
// Shared by the tests that compare with Qwt.
#pragma once

#include <qwt_date_scale_engine.h>

#include <QDateTime>
#include <QList>
#include <QLocale>
#include <QString>

#include <algorithm>
#include <cmath>
#include <cstdint>
#include <limits>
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

/// PlotJuggler's PlotScaleDraw::label(). This and the functions below are copies of PlotJuggler's
/// code, on purpose not calls into Splot: the reference must not change together with the library.
inline QString referenceValueLabel(double value) {
  const QLocale locale;
  QString str = locale.toString(value, 'f', 6);
  const QString zero = locale.zeroDigit();
  const QString point = locale.decimalPoint();
  while (str.endsWith(zero)) {
    str.chop(zero.size());
  }
  if (str.endsWith(point)) {
    str.chop(point.size());
  }
  return str;
}

/// PlotJuggler's clockDecimalsForStep().
inline int referenceDecimalsForStep(double step_seconds) {
  if (!(step_seconds > 0.0) || !std::isfinite(step_seconds)) {
    return 3;
  }
  int digits = 0;
  while (step_seconds < 1.0 - 1e-6 && digits < 6) {
    step_seconds *= 10.0;
    ++digits;
  }
  return digits;
}

/// PlotJuggler's formatTimeLabel(), without the date.
inline QString referenceFormatTime(double seconds, TimeLabelFormat format, int decimals) {
  decimals = std::clamp(decimals, 0, 6);
  const bool duration = format != TimeLabelFormat::SECONDS && std::abs(seconds) < 365.0 * 86400.0;
  qint64 scale = 1;
  for (int i = 0; i < decimals; ++i) {
    scale *= 10;
  }
  const double scaled_value = seconds * static_cast<double>(scale);
  if (format == TimeLabelFormat::SECONDS || !std::isfinite(scaled_value) ||
      std::abs(scaled_value) >= 9007199254740992.0) {
    return QString::number(seconds, 'f', decimals);
  }
  const qint64 scaled = std::llround(scaled_value);
  const bool negative = duration && scaled < 0;
  const qint64 magnitude = negative ? -scaled : scaled;
  qint64 whole = magnitude / scale;
  qint64 frac = magnitude % scale;
  if (frac < 0) {
    frac += scale;
    --whole;
  }
  QString text;
  if (duration) {
    text = QStringLiteral("%1%2:%3:%4")
               .arg(negative ? QStringLiteral("-") : QString())
               .arg(whole / 3600)
               .arg((whole / 60) % 60, 2, 10, QChar('0'))
               .arg(whole % 60, 2, 10, QChar('0'));
  } else {
    // Not PlotJuggler's QTimeZone(QTimeZone::LocalTime), which needs Qt 6.5.
    const QDateTime local = QDateTime::fromSecsSinceEpoch(whole);
    text = (format == TimeLabelFormat::UTC_CLOCK ? local.toUTC() : local)
               .toString(QStringLiteral("HH:mm:ss"));
  }
  if (decimals > 0) {
    text += QChar('.') + QStringLiteral("%1").arg(frac, decimals, 10, QChar('0'));
  }
  return text;
}

/// The label PlotJuggler's scale draw for `format` gives a value: PlotScaleDraw for SECONDS,
/// PlotTimeScaleDraw for the others.
inline QString referenceLabel(double value, const QwtScaleDiv& div, TimeLabelFormat format) {
  if (format == TimeLabelFormat::SECONDS) {
    return referenceValueLabel(value);
  }
  const QList<double> ticks = div.ticks(QwtScaleDiv::MajorTick);
  double step = std::numeric_limits<double>::infinity();
  for (qsizetype i = 1; i < ticks.size(); ++i) {
    step = std::min(step, std::abs(ticks[i] - ticks[i - 1]));
  }
  if (!std::isfinite(step)) {
    step = div.range();
  }
  return referenceFormatTime(value, format, referenceDecimalsForStep(step));
}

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
