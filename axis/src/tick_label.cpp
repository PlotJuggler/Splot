// SPDX-License-Identifier: Apache-2.0
#include "splot/axis/tick_label.h"

#include <QDateTime>
#include <QLocale>

#include <algorithm>
#include <cmath>
#include <limits>

namespace splot {

namespace {

constexpr int MAX_DECIMALS = 6;
constexpr double DURATION_LIMIT_SECONDS = 365.0 * 86400.0;
// 2^53: up to here a double holds every integer exactly.
constexpr double MAX_EXACT_INTEGER = 9007199254740992.0;

}  // namespace

bool readsAsDuration(double seconds) {
  return std::abs(seconds) < DURATION_LIMIT_SECONDS;
}

QString valueLabel(double value) {
  const QLocale locale;
  QString text = locale.toString(value, 'f', MAX_DECIMALS);
  // The locale's own digits and separator, so that decimal-comma locales are trimmed too. The
  // separator is always present and protects the zeros of the integer part.
  const QString zero = locale.zeroDigit();
  const QString point = locale.decimalPoint();
  while (text.endsWith(zero)) {
    text.chop(zero.size());
  }
  if (text.endsWith(point)) {
    text.chop(point.size());
  }
  return text;
}

QString timeTickLabel(double seconds, const ScaleDiv& div, TimeLabelFormat format) {
  if (format == TimeLabelFormat::SECONDS) {
    return valueLabel(seconds);
  }
  double step = std::numeric_limits<double>::infinity();
  for (std::size_t i = 1; i < div.major.size(); ++i) {
    step = std::min(step, std::abs(div.major[i] - div.major[i - 1]));
  }
  if (!std::isfinite(step)) {
    step = div.upper - div.lower;
  }
  return formatTimeLabel(seconds, format, clockDecimalsForStep(step));
}

QString formatTimeLabel(double seconds, TimeLabelFormat format, int decimals) {
  decimals = std::clamp(decimals, 0, MAX_DECIMALS);
  qint64 scale = 1;
  for (int i = 0; i < decimals; ++i) {
    scale *= 10;
  }
  const double scaled_value = seconds * static_cast<double>(scale);
  if (format == TimeLabelFormat::SECONDS || !std::isfinite(scaled_value) ||
      std::abs(scaled_value) >= MAX_EXACT_INTEGER) {
    return QString::number(seconds, 'f', decimals);
  }
  // Round once, in units of the last digit: rounding the fraction alone would print 59.9996 as
  // ":59.1000" instead of carrying.
  const qint64 scaled = std::llround(scaled_value);
  const bool duration = readsAsDuration(seconds);
  const bool negative = duration && scaled < 0;
  // A duration prints a sign and a magnitude; an instant floors to its second.
  const qint64 magnitude = negative ? -scaled : scaled;
  qint64 whole = magnitude / scale;
  qint64 fraction = magnitude % scale;
  if (fraction < 0) {
    fraction += scale;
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
    const QDateTime local = QDateTime::fromSecsSinceEpoch(whole);
    text = (format == TimeLabelFormat::UTC_CLOCK ? local.toUTC() : local)
               .toString(QStringLiteral("HH:mm:ss"));
  }
  if (decimals > 0) {
    text += QChar('.') + QStringLiteral("%1").arg(fraction, decimals, 10, QChar('0'));
  }
  return text;
}

int clockDecimalsForStep(double step_seconds) {
  if (!(step_seconds > 0.0) || !std::isfinite(step_seconds)) {
    return 3;
  }
  int decimals = 0;
  // The slack absorbs the rounding of a step computed as the difference of two ticks.
  while (step_seconds < 1.0 - 1e-6 && decimals < MAX_DECIMALS) {
    step_seconds *= 10.0;
    ++decimals;
  }
  return decimals;
}

}  // namespace splot
