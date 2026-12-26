// SPDX-License-Identifier: Apache-2.0
#include "splot/axis/time_scale_engine.h"

#include <QDate>
#include <QDateTime>
#include <QLocale>

#include <algorithm>
#include <cmath>
#include <initializer_list>
#include <limits>

#include "step_math.h"

namespace splot {

namespace {

// Instants are whole milliseconds since the epoch, in the zone the ticks are aligned to.

enum class Unit { MILLISECOND, SECOND, MINUTE, HOUR, DAY, WEEK, MONTH, YEAR };

constexpr qint64 MS_PER_SECOND = 1000;
constexpr qint64 MS_PER_MINUTE = 60 * MS_PER_SECOND;
constexpr qint64 MS_PER_HOUR = 60 * MS_PER_MINUTE;
constexpr qint64 MS_PER_DAY = 24 * MS_PER_HOUR;
constexpr qint64 MS_PER_WEEK = 7 * MS_PER_DAY;

// Largest bound in seconds. The arithmetic below reaches a few major steps, up to the width of the
// interval each, beyond the bounds: all of it stays far inside a qint64 of milliseconds, a QDate
// and an int of years.
constexpr double MAX_INSTANT = 2.0e14;

// Intervals of more weeks than this can be divided into months.
constexpr qint64 MAX_WEEKS = 4;

/// Length of the units up to a week, the ones with a fixed length.
constexpr qint64 unitLength(Unit unit) {
  switch (unit) {
    case Unit::SECOND:
      return MS_PER_SECOND;
    case Unit::MINUTE:
      return MS_PER_MINUTE;
    case Unit::HOUR:
      return MS_PER_HOUR;
    case Unit::DAY:
      return MS_PER_DAY;
    case Unit::WEEK:
      return MS_PER_WEEK;
    default:
      return 1;
  }
}

constexpr qint64 floorDiv(qint64 value, qint64 divisor) {
  return value / divisor - (value % divisor < 0 ? 1 : 0);
}

constexpr qint64 floorTo(qint64 value, qint64 step) {
  return floorDiv(value, step) * step;
}

QDate epochDate() {
  return { 1970, 1, 1 };
}

QDate dateOf(qint64 instant) {
  return epochDate().addDays(floorDiv(instant, MS_PER_DAY));
}

qint64 midnightOf(const QDate& date) {
  return epochDate().daysTo(date) * MS_PER_DAY;
}

/// Latest first day of a week that is not after `date`.
QDate weekStart(const QDate& date) {
  const int first_day = static_cast<int>(QLocale().firstDayOfWeek());
  return date.addDays(-((date.dayOfWeek() - first_day + 7) % 7));
}

/// Start of the week holding the first Thursday of the year (ISO 8601).
QDate firstWeekOfYear(int year) {
  const int first_day = static_cast<int>(QLocale().firstDayOfWeek());
  const QDate week = weekStart(QDate(year, 1, 1));
  const QDate thursday = week.addDays((static_cast<int>(Qt::Thursday) - first_day + 7) % 7);
  return thursday.year() < year ? week.addDays(7) : week;
}

qint64 floorToUnit(qint64 instant, Unit unit) {
  const QDate date = dateOf(instant);
  switch (unit) {
    case Unit::WEEK:
      return midnightOf(weekStart(date));
    case Unit::MONTH:
      return midnightOf(QDate(date.year(), date.month(), 1));
    case Unit::YEAR:
      return midnightOf(QDate(date.year(), 1, 1));
    default:
      return floorTo(instant, unitLength(unit));
  }
}

qint64 ceilToUnit(qint64 instant, Unit unit) {
  const qint64 floored = floorToUnit(instant, unit);
  if (floored == instant) {
    return instant;
  }
  switch (unit) {
    case Unit::MONTH:
      return midnightOf(dateOf(floored).addMonths(1));
    case Unit::YEAR:
      return midnightOf(dateOf(floored).addYears(1));
    default:
      return floored + unitLength(unit);
  }
}

/// Number of units between two instants that are both on a boundary of the unit.
qint64 unitsBetween(qint64 from, qint64 to, Unit unit) {
  const QDate first = dateOf(from);
  const QDate last = dateOf(to);
  const qint64 years = qint64{ last.year() } - first.year();
  switch (unit) {
    case Unit::MONTH:
      return 12 * years + last.month() - first.month();
    case Unit::YEAR:
      return years;
    default:
      return (to - from) / unitLength(unit);
  }
}

/// The unit whose multiples are the major steps of the interval.
Unit majorUnit(qint64 from, qint64 to, qint64 max_steps) {
  const auto touched = [from, to](Unit unit) {
    return unitsBetween(floorToUnit(from, unit), ceilToUnit(to, unit), unit);
  };
  const double days_apart = static_cast<double>(dateOf(from).daysTo(dateOf(to)));
  if (days_apart / 365.0 > static_cast<double>(max_steps) || touched(Unit::MONTH) > 6 * max_steps) {
    return Unit::YEAR;
  }
  const qint64 days = touched(Unit::DAY);
  if (days > 28 * max_steps && touched(Unit::WEEK) > MAX_WEEKS) {
    return Unit::MONTH;
  }
  if (days > 7 * max_steps) {
    return Unit::WEEK;
  }
  if (touched(Unit::HOUR) > 24 * max_steps) {
    return Unit::DAY;
  }
  const qint64 seconds = touched(Unit::SECOND);
  if (seconds >= 3600 * max_steps) {
    return Unit::HOUR;
  }
  if (seconds >= 60 * max_steps) {
    return Unit::MINUTE;
  }
  return seconds >= max_steps ? Unit::SECOND : Unit::MILLISECOND;
}

/// First of the ascending `sizes` that is not below `size`, or the last one.
qint64 roundUpTo(std::initializer_list<int> sizes, double size) {
  for (const int candidate : sizes) {
    if (size <= candidate) {
      return candidate;
    }
  }
  return *(sizes.end() - 1);
}

/// Major step, in units.
qint64 majorStep(qint64 width, int max_steps, Unit unit) {
  if (unit != Unit::DAY && width > max_steps && width <= 2 * qint64{ max_steps }) {
    return 2;
  }
  const double share = static_cast<double>(width) / max_steps;
  switch (unit) {
    case Unit::SECOND:
    case Unit::MINUTE:
      return roundUpTo({ 1, 2, 5, 10, 15, 20, 30, 60 }, share);
    case Unit::HOUR:
      return roundUpTo({ 1, 2, 3, 4, 6, 12, 24 }, share);
    case Unit::DAY:
      return std::llround(share <= 5.0 ? std::ceil(share) : std::ceil(share / 7.0) * 7.0);
    case Unit::WEEK:
      return roundUpTo({ 1, 2, 4, 8, 12, 26, 52 }, share);
    case Unit::MONTH:
      return roundUpTo({ 1, 2, 3, 4, 6, 12 }, share);
    default:
      return std::max(std::llround(detail::niceStep(static_cast<double>(width), max_steps)), 1LL);
  }
}

/// Number of parts, between 2 and `max_parts`, `total` splits into when each part is the smallest
/// possible one of the ascending `sizes`. 0 when no size fits.
qint64 partCount(qint64 total, int max_parts, std::initializer_list<int> sizes) {
  for (const int size : sizes) {
    const qint64 parts = total / size;
    if (parts > 1 && parts <= max_parts && parts * size == total) {
      return parts;
    }
  }
  return 0;
}

/// Minor step for major steps of whole seconds: the smallest 1, 2 or 5 times a power of ten that
/// divides the step, rounded to a whole second. The rounding turns a half second into one second,
/// so a major step of 1 s can end up without minor ticks.
double minorStepSeconds(qint64 step, int max_steps) {
  if (max_steps > 2) {
    for (int parts = max_steps; parts > 1; --parts) {
      const double size = static_cast<double>(step) / parts;
      const double decade = std::pow(10.0, std::floor(std::log10(size)));
      for (const double nice : { 10.0, 5.0, 2.0, 1.0 }) {
        if (qFuzzyCompare(size, nice * decade)) {
          const double rounded = std::round(size);
          return rounded > 0.0 ? rounded : 0.5 * static_cast<double>(step);
        }
      }
    }
  }
  return 0.5 * static_cast<double>(step);
}

/// Minor step in units, possibly a fraction of one. 0 for no minor ticks.
double minorStep(qint64 step, int max_steps, Unit unit) {
  const double major = static_cast<double>(step);
  qint64 parts = 0;
  switch (unit) {
    case Unit::SECOND:
      return minorStepSeconds(step, max_steps);
    case Unit::MINUTE:
      parts = partCount(step > max_steps ? step : 60 * step, max_steps,
                        { 1, 2, 5, 10, 15, 20, 30, 60 });
      break;
    case Unit::HOUR:
      parts = step > max_steps ? partCount(step, max_steps, { 1, 2, 3, 4, 6, 12, 24, 48, 72 }) :
                                 partCount(60 * step, max_steps, { 1, 2, 5, 10, 15, 20, 30, 60 });
      break;
    case Unit::DAY:
      parts = step > max_steps ? partCount(step, max_steps, { 1, 2, 3, 7, 14, 28 }) :
                                 partCount(24 * step, max_steps, { 1, 2, 3, 4, 6, 12, 24, 48, 72 });
      break;
    case Unit::WEEK:
      if (7 * step <= max_steps) {
        return 1.0 / 7.0;
      }
      return step <= max_steps ? 1.0 : detail::niceStep(major, max_steps);
    case Unit::MONTH:
      parts = partCount(step, static_cast<int>(std::min<qint64>(step, max_steps)),
                        { 1, 2, 3, 4, 6, 12 });
      return parts > 0 ? major / static_cast<double>(parts) : 0.0;
    default:
      if (step >= max_steps) {
        return detail::niceStep(major, max_steps);
      }
      parts = partCount(12 * step, max_steps, { 1, 2, 3, 4, 6, 12 });
      break;
  }
  return parts > 0 ? major / static_cast<double>(parts) : 0.5 * major;
}

/// Last instant not after `start` (a boundary of the unit) that is a multiple of the step, counted
/// from the start of the enclosing larger unit.
qint64 alignToStep(qint64 start, qint64 step, Unit unit) {
  const QDate date = dateOf(start);
  switch (unit) {
    case Unit::SECOND:
    case Unit::MINUTE:
    case Unit::HOUR: {
      const Unit parent = static_cast<Unit>(static_cast<int>(unit) + 1);
      const qint64 origin = floorToUnit(start, parent);
      return origin + floorTo(start - origin, step * unitLength(unit));
    }
    case Unit::DAY: {
      // January 1st is day 1, so the count starts on December 31st.
      const qint64 origin = midnightOf(QDate(date.year(), 1, 1)) - MS_PER_DAY;
      return origin + floorTo(start - origin, step * MS_PER_DAY);
    }
    case Unit::WEEK: {
      const qint64 origin = midnightOf(firstWeekOfYear(date.year()));
      return origin + floorTo(start - origin, step * MS_PER_WEEK);
    }
    case Unit::MONTH: {
      const int month = static_cast<int>(floorTo(date.month() - 1, step)) + 1;
      return midnightOf(QDate(date.year(), month, 1));
    }
    default: {
      const int year = static_cast<int>(floorTo(date.year(), step));
      return midnightOf(QDate(year == 0 ? -1 : year, 1, 1));  // the calendar has no year 0
    }
  }
}

/// Adds the ticks that lie in [min, max].
class TickCollector {
public:
  TickCollector(ScaleDiv& div, double min, double max) : div_(div), min_(min), max_(max) {
  }

  void major(qint64 instant) {
    add(div_.major, instant);
  }

  void minor(qint64 instant, bool is_medium) {
    add(is_medium ? div_.medium : div_.minor, instant);
  }

private:
  void add(std::vector<double>& ticks, qint64 instant) const {
    const double value = static_cast<double>(instant);
    if (value >= min_ && value <= max_) {
      ticks.push_back(value);
    }
  }

  ScaleDiv& div_;
  double min_;
  double max_;
};

void addFixedTicks(TickCollector& ticks, qint64 first, qint64 last, qint64 step, int max_minor,
                   Unit unit) {
  const double unit_seconds = static_cast<double>(unitLength(unit) / MS_PER_SECOND);
  const double major_seconds = static_cast<double>(step) * unit_seconds;
  const double minor_seconds =
      max_minor > 1 ? minorStep(step, max_minor, unit) * unit_seconds : 0.0;
  const int parts =
      minor_seconds > 0.0 ? static_cast<int>(std::floor(major_seconds / minor_seconds)) : 0;

  for (int n = 0; n < MAX_MAJOR_TICKS; ++n) {
    const qint64 major = first + n * step * unitLength(unit);
    if (major > last) {
      break;
    }
    ticks.major(major);
    for (int i = 1; i < parts; ++i) {
      // Two halves have a minor tick, not a medium one, between them.
      ticks.minor(major + std::llround(i * minor_seconds * 1000.0), parts > 2 && 2 * i == parts);
    }
  }
}

void addMonthTicks(TickCollector& ticks, qint64 first, qint64 last, qint64 step, int max_minor) {
  // Single months are divided into days, longer steps into months.
  int day_step = 0;
  int month_step = 0;
  if (max_minor > 1 && step == 1) {
    day_step = max_minor >= 30 ? 1 : max_minor >= 6 ? 5 : max_minor >= 3 ? 10 : 15;
  } else if (max_minor > 1) {
    month_step = static_cast<int>(minorStep(step, max_minor, Unit::MONTH));
  }

  for (int n = 0; n < MAX_MAJOR_TICKS; ++n) {
    const QDate major = dateOf(first).addMonths(n * static_cast<int>(step));
    if (midnightOf(major) > last) {
      break;
    }
    ticks.major(midnightOf(major));
    for (int day = day_step; day > 0 && day < 30; day += day_step) {
      ticks.minor(midnightOf(major.addDays(day)), day == 15 && day_step != 15);
    }
    for (int month = month_step; month > 0 && month < step; month += month_step) {
      ticks.minor(midnightOf(major.addMonths(month)), 2 * month == step);
    }
  }
}

void addYearTicks(TickCollector& ticks, qint64 first, qint64 last, qint64 step, int max_minor) {
  const double minor_years = max_minor > 1 ? minorStep(step, max_minor, Unit::YEAR) : 0.0;
  const int parts =
      minor_years > 0.0 ? static_cast<int>(std::floor(static_cast<double>(step) / minor_years)) : 0;
  QDate major = dateOf(first);
  bool before_christ = major.year() < -1;
  for (int n = 0; n < MAX_MAJOR_TICKS; ++n) {
    if (before_christ && major.year() > 1) {
      major = major.addYears(-1);  // no year 0: stay on multiples of the step
      before_christ = false;
    }
    if (midnightOf(major) > last) {
      break;
    }
    ticks.major(midnightOf(major));
    for (int i = 1; i < parts; ++i) {
      // Whole years, as in Qwt: with a minor step of 3 or 6 months these ticks fall on the 1st of
      // January of this or a later year, on top of a major tick when the step is one year.
      const int years = static_cast<int>(std::lround(i * minor_years));
      ticks.minor(midnightOf(major.addYears(years)), parts > 2 && 2 * i == parts);
    }
    major = major.addYears(static_cast<int>(step));
  }
}

}  // namespace

TimeScaleEngine::TimeScaleEngine(TimeLabelFormat format) : format_(format) {
}

ScaleDiv TimeScaleEngine::divideScale(double x1, double x2, int max_major_steps,
                                      int max_minor_steps, double step_size) const {
  if (format_ == TimeLabelFormat::SECONDS) {
    return LinearScaleEngine::divideScale(x1, x2, max_major_steps, max_minor_steps, step_size);
  }
  constexpr double MS = 1000.0;
  const double step_ms = std::abs(step_size) * MS;
  ScaleDiv div;
  div.lower = x1;
  div.upper = x2;
  // Written to reject NaN too.
  if (!(std::abs(x1) <= MAX_INSTANT) || !(std::abs(x2) <= MAX_INSTANT) || !std::isfinite(step_ms)) {
    return div;
  }

  double offset = 0.0;
  if (format_ == TimeLabelFormat::LOCAL_CLOCK && !(readsAsDuration(x1) && readsAsDuration(x2))) {
    offset = QDateTime::fromSecsSinceEpoch(std::llround((x1 + x2) / 2.0)).offsetFromUtc();
  }
  const double min = (std::min(x1, x2) + offset) * MS;
  const double max = (std::max(x1, x2) + offset) * MS;
  const qint64 from = static_cast<qint64>(std::floor(min));
  const qint64 to = static_cast<qint64>(std::floor(max));
  if (from == to) {
    return div;
  }

  const int max_minor = std::min(max_minor_steps, MAX_MINOR_STEPS);
  int max_major = std::max(max_major_steps, 1);
  if (step_ms > 0.0) {
    // Calendar units have no fixed length, so the requested step only sets the number of steps.
    max_major = static_cast<int>(
        std::min(std::ceil((max - min) / step_ms), double{ std::numeric_limits<int>::max() }));
  }

  const Unit unit = majorUnit(from, to, max_major);
  if (unit == Unit::MILLISECOND) {
    const ScaleDiv ms_div = LinearScaleEngine::divideScale(min, max, max_major, max_minor, step_ms);
    div.minor = ms_div.minor;
    div.medium = ms_div.medium;
    div.major = ms_div.major;
  } else {
    const qint64 start = floorToUnit(from, unit);
    const qint64 last = ceilToUnit(to, unit);
    const qint64 step = majorStep(unitsBetween(start, last, unit), max_major, unit);
    const qint64 first = alignToStep(start, step, unit);
    TickCollector ticks(div, min, max);
    if (unit == Unit::YEAR) {
      addYearTicks(ticks, first, last, step, max_minor);
    } else if (unit == Unit::MONTH) {
      addMonthTicks(ticks, first, last, step, max_minor);
    } else {
      addFixedTicks(ticks, first, last, step, max_minor, unit);
    }
  }

  for (std::vector<double>* ticks : { &div.minor, &div.medium, &div.major }) {
    for (double& tick : *ticks) {
      tick = tick / MS - offset;
    }
  }
  if (x1 > x2) {
    div.invert();
  }
  // The exact arguments: x * 1000 / 1000 need not give x back.
  div.lower = x1;
  div.upper = x2;
  return div;
}

}  // namespace splot
