// SPDX-License-Identifier: Apache-2.0
// Compares the scale engines with Qwt 6.3.0 on random intervals. Qwt is linked into this test only.

#include <gtest/gtest.h>
#include <qwt_date_scale_engine.h>
#include <qwt_scale_engine.h>

#include <QDateTime>
#include <QLocale>
#include <QTimeZone>

#include <algorithm>
#include <cmath>
#include <functional>
#include <iomanip>
#include <iostream>
#include <random>
#include <sstream>

#include "splot/axis/linear_scale_engine.h"
#include "splot/axis/time_scale_engine.h"

namespace splot {
namespace {

// Before the first use of the local time zone by Qt.
const bool TIME_ZONE_SET = qputenv("TZ", "Europe/Rome");

// The defaults of QwtPlot; PlotJuggler does not change them.
constexpr int DEFAULT_MAX_MAJOR = 8;
constexpr int DEFAULT_MAX_MINOR = 5;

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

struct Case {
  double x1 = 0.0;
  double x2 = 0.0;
  int max_major = DEFAULT_MAX_MAJOR;
  int max_minor = DEFAULT_MAX_MINOR;
  double step = 0.0;
};

double ulp(double value) {
  value = std::abs(value);
  return std::nextafter(value, std::numeric_limits<double>::infinity()) - value;
}

/// Largest accepted distance between two ticks: rounding only, far below what a plot can show.
double tolerance(const Case& c, const QList<double>& major) {
  double step = std::abs(c.x2 - c.x1);
  for (qsizetype i = 1; i < major.size(); ++i) {
    step = std::min(step, std::abs(major[i] - major[i - 1]));
  }
  return 1e-12 * step + 2.0 * ulp(std::max(std::abs(c.x1), std::abs(c.x2)));
}

bool sameTicks(const std::vector<double>& actual, const QList<double>& expected, double tol) {
  return std::equal(actual.begin(), actual.end(), expected.begin(), expected.end(),
                    [tol](double a, double b) { return std::abs(a - b) <= tol; });
}

enum class Match {
  STRICT,     ///< Every tick within tolerance().
  QWT_DRIFT,  ///< Strict bounds and major ticks; minor ticks apart by no more than Qwt's own error.
  NONE,
};

/// Qwt adds the minor step repeatedly to a major tick, up to max_minor times, and every addition
/// can round by up to one ULP of the value. Splot multiplies instead.
bool sameButForDrift(const Case& c, const std::vector<double>& actual,
                     const QList<double>& expected) {
  const double low = std::min(c.x1, c.x2);
  const double high = std::max(c.x1, c.x2);
  const double drift = (c.max_minor + 2) * ulp(std::max(std::abs(low), std::abs(high)));
  // Next to the limits where ticks are dropped, the drift also decides whether a tick survives:
  // only there one side may have a tick without a counterpart.
  const double eps = 1e-6 * (high - low);
  const auto may_be_alone = [&](double tick) {
    return tick <= low - eps + drift || tick >= high + eps - drift;
  };
  auto a = actual.begin();
  auto e = expected.begin();
  while (a != actual.end() || e != expected.end()) {
    if (a != actual.end() && e != expected.end() && std::abs(*a - *e) <= drift) {
      ++a;
      ++e;
    } else if (a != actual.end() && may_be_alone(*a)) {
      ++a;
    } else if (e != expected.end() && may_be_alone(*e)) {
      ++e;
    } else {
      return false;
    }
  }
  return true;
}

Match compare(const Case& c, const ScaleDiv& actual, const QwtScaleDiv& expected) {
  const QList<double> major = expected.ticks(QwtScaleDiv::MajorTick);
  const QList<double> medium = expected.ticks(QwtScaleDiv::MediumTick);
  const QList<double> minor = expected.ticks(QwtScaleDiv::MinorTick);
  const double tol = tolerance(c, major);
  if (actual.lower != expected.lowerBound() || actual.upper != expected.upperBound() ||
      !sameTicks(actual.major, major, tol)) {
    return Match::NONE;
  }
  if (sameTicks(actual.medium, medium, tol) && sameTicks(actual.minor, minor, tol)) {
    return Match::STRICT;
  }
  return sameButForDrift(c, actual.medium, medium) && sameButForDrift(c, actual.minor, minor) ?
             Match::QWT_DRIFT :
             Match::NONE;
}

template <typename Ticks>
void print(std::ostream& out, const char* name, const Ticks& ticks) {
  out << "\n    " << name << " (" << ticks.size() << "):";
  for (decltype(ticks.size()) i = 0; i < ticks.size() && i < 12; ++i) {
    out << ' ' << ticks[i];
  }
}

std::string describe(const Case& c) {
  std::ostringstream out;
  out << std::setprecision(17) << "[" << c.x1 << ", " << c.x2 << "] max " << c.max_major << "/"
      << c.max_minor << " step " << c.step;
  return out.str();
}

std::string describe(const Case& c, const ScaleDiv& actual, const QwtScaleDiv& expected) {
  std::ostringstream out;
  out << describe(c) << std::setprecision(17);
  print(out, "splot major ", actual.major);
  print(out, "qwt   major ", expected.ticks(QwtScaleDiv::MajorTick));
  print(out, "splot medium", actual.medium);
  print(out, "qwt   medium", expected.ticks(QwtScaleDiv::MediumTick));
  print(out, "splot minor ", actual.minor);
  print(out, "qwt   minor ", expected.ticks(QwtScaleDiv::MinorTick));
  return out.str();
}

/// Counts the cases of one family. Every case without a match fails the test, and the first ones
/// are printed; the drift cases are reported apart from the strict matches.
class Tally {
public:
  explicit Tally(const char* family) : family_(family) {
  }

  ~Tally() {
    std::cout << "[ PARITY   ] " << family_ << ": " << strict_ << " of " << total_
              << " cases match, " << drift_ << " differ by Qwt's drift (widest interval "
              << widest_drift_ << " ULP), " << failed_ << " differ otherwise\n";
    EXPECT_EQ(failed_, 0) << family_;
  }

  Tally(const Tally&) = delete;
  Tally& operator=(const Tally&) = delete;

  void add(const Case& c, Match match, const std::function<std::string()>& details) {
    ++total_;
    if (match == Match::STRICT) {
      ++strict_;
    } else if (match == Match::QWT_DRIFT) {
      ++drift_;
      const double value = std::max(std::abs(c.x1), std::abs(c.x2));
      widest_drift_ = std::max(widest_drift_, std::abs(c.x2 - c.x1) / ulp(value));
    } else if (++failed_ <= 5) {
      ADD_FAILURE() << family_ << ": " << details();
    }
  }

private:
  const char* family_;
  int total_ = 0;
  int strict_ = 0;
  int drift_ = 0;
  int failed_ = 0;
  double widest_drift_ = 0.0;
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

Case linearCase(Random& random) {
  const double width = random.logUniform(2e-9, 1e12);
  double centre = 0.0;
  switch (random.integer(0, 3)) {
    case 0:
      break;
    case 1:
      centre = random.uniform(-width, width);
      break;
    case 2:
      centre = random.logUniform(1e-3, 1.7e9);
      break;
    default:
      centre = random.uniform(1.5e9, 1.7e9);
  }
  if (random.chance(0.3)) {
    centre = -centre;
  }
  Case c;
  c.x1 = centre - 0.5 * width;
  c.x2 = centre + 0.5 * width;
  if (random.chance(0.2)) {  // the round numbers a user types
    c.x1 = std::round(c.x1);
    c.x2 = std::round(c.x2);
  }
  if (random.chance(0.25)) {
    std::swap(c.x1, c.x2);
  }
  return c;
}

void randomizeLimits(Random& random, Case& c) {
  c.max_major = random.integer(0, 20);
  c.max_minor = random.integer(0, 35);
}

void compareLinear(Tally& tally, const Case& c) {
  const ScaleDiv actual =
      LinearScaleEngine().divideScale(c.x1, c.x2, c.max_major, c.max_minor, c.step);
  const QwtScaleDiv expected =
      QwtLinearScaleEngine().divideScale(c.x1, c.x2, c.max_major, c.max_minor, c.step);
  tally.add(c, compare(c, actual, expected), [&] { return describe(c, actual, expected); });
}

void compareTime(Tally& tally, const Case& c, TimeLabelFormat format) {
  const ScaleDiv actual =
      TimeScaleEngine(format).divideScale(c.x1, c.x2, c.max_major, c.max_minor, c.step);
  const QwtScaleDiv expected =
      ReferenceTimeEngine(format).divideScale(c.x1, c.x2, c.max_major, c.max_minor, c.step);
  tally.add(c, compare(c, actual, expected), [&] { return describe(c, actual, expected); });
}

TEST(QwtDifferential, LinearDivideScale) {
  Random random(1);
  Tally tally("linear, PlotJuggler's limits");
  for (int i = 0; i < 3000; ++i) {
    compareLinear(tally, linearCase(random));
  }
}

TEST(QwtDifferential, LinearDivideScaleOtherLimits) {
  Random random(2);
  Tally tally("linear, other limits");
  for (int i = 0; i < 1000; ++i) {
    Case c = linearCase(random);
    randomizeLimits(random, c);
    compareLinear(tally, c);
  }
}

TEST(QwtDifferential, LinearDivideScaleExplicitStep) {
  Random random(3);
  Tally tally("linear, explicit step");
  for (int i = 0; i < 1500; ++i) {
    Case c = linearCase(random);
    c.step = (c.x2 - c.x1) / random.logUniform(0.3, 300.0);
    if (random.chance(0.5)) {  // one significant digit
      const double decade = std::pow(10.0, std::floor(std::log10(std::abs(c.step))));
      c.step = decade * random.integer(1, 9);
    }
    compareLinear(tally, c);
  }
}

TEST(QwtDifferential, LinearAutoScale) {
  Random random(4);
  Tally tally("autoScale");
  for (int i = 0; i < 1500; ++i) {
    const Case c = linearCase(random);
    const bool floating = random.chance(0.5);
    const int max_steps = random.chance(0.7) ? DEFAULT_MAX_MAJOR : random.integer(0, 20);
    LinearScaleEngine engine;
    engine.setFloating(floating);
    QwtLinearScaleEngine reference;
    reference.setAttribute(QwtScaleEngine::Floating, floating);

    double x1 = c.x1;
    double x2 = random.chance(0.05) ? c.x1 : c.x2;
    double qwt_x1 = x1;
    double qwt_x2 = x2;
    double step = 0.0;
    double qwt_step = 0.0;
    engine.autoScale(max_steps, x1, x2, step);
    reference.autoScale(max_steps, qwt_x1, qwt_x2, qwt_step);
    const double tol = tolerance(c, {});
    const bool same = std::abs(x1 - qwt_x1) <= tol && std::abs(x2 - qwt_x2) <= tol &&
                      std::abs(step - qwt_step) <= 1e-12 * qwt_step;
    tally.add(c, same ? Match::STRICT : Match::NONE, [&] {
      std::ostringstream out;
      out << describe(c) << std::setprecision(17) << " floating " << floating << ": splot [" << x1
          << ", " << x2 << "] " << step << ", qwt [" << qwt_x1 << ", " << qwt_x2 << "] "
          << qwt_step;
      return out.str();
    });
  }
}

/// An interval of 1 ms to 10 years that contains or touches `anchor`.
Case timeCase(Random& random, double anchor) {
  const double width = random.logUniform(1e-3, 10.0 * 365.25 * 86400.0);
  Case c;
  c.x1 = anchor - width * random.uniform(0.0, 1.0);
  if (random.chance(0.2)) {
    c.x1 = std::round(c.x1);
  }
  c.x2 = c.x1 + width;
  if (random.chance(0.1)) {
    std::swap(c.x1, c.x2);
  }
  return c;
}

double anyEpoch(Random& random) {
  switch (random.integer(0, 4)) {
    case 0:
      return 0.0;  // durations
    case 1:
      return random.uniform(-2.0e9, 4.0e9);  // 1906 to 2096
    case 2:
      return 1704067200.0;  // 2024-01-01
    case 3:
      return 1582934400.0;  // 2020-02-29
    default:
      return random.uniform(1.6e9, 1.8e9);
  }
}

TEST(QwtDifferential, TimeUtc) {
  Random random(5);
  Tally tally("time, UTC");
  for (int i = 0; i < 1500; ++i) {
    compareTime(tally, timeCase(random, anyEpoch(random)), TimeLabelFormat::UTC_CLOCK);
  }
}

TEST(QwtDifferential, TimeLocal) {
  ASSERT_TRUE(TIME_ZONE_SET);
  ASSERT_EQ(QDateTime::fromSecsSinceEpoch(1719792000).offsetFromUtc(), 7200) << "not in Rome";
  Random random(6);
  Tally tally("time, Europe/Rome");
  for (int i = 0; i < 1000; ++i) {
    compareTime(tally, timeCase(random, anyEpoch(random)), TimeLabelFormat::LOCAL_CLOCK);
  }
}

TEST(QwtDifferential, TimeLocalAcrossDstChange) {
  ASSERT_EQ(QDateTime::fromSecsSinceEpoch(1711846799).offsetFromUtc(), 3600) << "not in Rome";
  ASSERT_EQ(QDateTime::fromSecsSinceEpoch(1711846800).offsetFromUtc(), 7200) << "not in Rome";
  Random random(7);
  Tally tally("time, Europe/Rome across a DST change");
  for (int i = 0; i < 1000; ++i) {
    const double change = random.chance(0.5) ? 1711846800.0  // 2024-03-31 01:00 UTC
                                               :
                                               1729990800.0;  // 2024-10-27 01:00 UTC
    compareTime(tally, timeCase(random, change), TimeLabelFormat::LOCAL_CLOCK);
  }
}

TEST(QwtDifferential, TimeOtherLimitsAndSteps) {
  Random random(8);
  Tally tally("time, other limits or explicit step");
  for (int i = 0; i < 1500; ++i) {
    Case c = timeCase(random, anyEpoch(random));
    if (random.chance(0.6)) {
      randomizeLimits(random, c);
    } else {
      c.step = (c.x2 - c.x1) / random.logUniform(0.5, 200.0);
    }
    compareTime(tally, c, TimeLabelFormat::UTC_CLOCK);
  }
}

// Data whose time is not in seconds since the epoch: centuries to millions of years.
TEST(QwtDifferential, TimeFarFromTheEpoch) {
  Random random(9);
  Tally tally("time, far from the epoch");
  for (int i = 0; i < 500; ++i) {
    const double width = random.logUniform(1e7, 1e13);
    const double centre = random.chance(0.5) ? random.uniform(-1e11, 1e11) : 10.0 * width;
    Case c;
    c.x1 = centre - 0.5 * width;
    c.x2 = centre + 0.5 * width;
    compareTime(tally, c, TimeLabelFormat::UTC_CLOCK);
  }
}

// The first day of the week comes from the locale: Monday above (C locale), Sunday here.
TEST(QwtDifferential, TimeWeeksStartOnSunday) {
  QLocale::setDefault(QLocale(QLocale::English, QLocale::UnitedStates));
  Random random(10);
  Tally tally("time, weeks starting on Sunday");
  for (int i = 0; i < 500; ++i) {
    Case c;
    c.x1 = random.uniform(0.0, 2.0e9);
    c.x2 = c.x1 + 86400.0 * random.logUniform(20.0, 300.0);
    compareTime(tally, c, TimeLabelFormat::UTC_CLOCK);
  }
  QLocale::setDefault(QLocale::c());
}

}  // namespace
}  // namespace splot
