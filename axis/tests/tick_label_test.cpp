// SPDX-License-Identifier: Apache-2.0
#include <gtest/gtest.h>

#include <QDateTime>
#include <QLocale>

#include <limits>

#include "splot/axis/tick_label.h"

namespace splot {
namespace {

constexpr double EPOCH = 1794066683.0;  // 2026-11-07 15:51:23 UTC

class ValueLabel : public ::testing::Test {
protected:
  void TearDown() override {
    QLocale::setDefault(QLocale::system());
  }
};

TEST_F(ValueLabel, CLocale) {
  QLocale::setDefault(QLocale::c());
  const struct {
    double value;
    const char* text;
  } cases[] = {
    { 0.0, "0" },
    { 100.0, "100" },
    { -42.0, "-42" },
    { 1.5, "1.5" },
    { 0.25, "0.25" },
    { -1.5, "-1.5" },
    { 20.0, "20" },
    { 200.0, "200" },
    { 1.05, "1.05" },
    { 1e-9, "0" },
    { 1e-6, "0.000001" },
    { 0.123456789, "0.123457" },
    { 1794066683.0, "1794066683" },
    { 1794066683.25, "1794066683.25" },
    { -1794066680.0, "-1794066680" },
    { 1794066683.000001, "1794066683.000001" },
  };
  for (const auto& test_case : cases) {
    EXPECT_EQ(valueLabel(test_case.value).toStdString(), test_case.text);
  }
}

TEST_F(ValueLabel, DecimalCommaLocale) {
  QLocale::setDefault(QLocale(QLocale::German, QLocale::Germany));
  EXPECT_EQ(valueLabel(1.5).toStdString(), "1,5");
  EXPECT_EQ(valueLabel(20.0).toStdString(), "20");
  EXPECT_EQ(valueLabel(1000.0).toStdString(), "1.000");
}

TEST(TimeLabel, Formats) {
  const auto UTC = TimeLabelFormat::UTC_CLOCK;
  const auto LOCAL = TimeLabelFormat::LOCAL_CLOCK;
  const struct {
    double seconds;
    TimeLabelFormat format;
    int decimals;
    const char* text;
  } cases[] = {
    { 12.3456, TimeLabelFormat::SECONDS, 3, "12.346" },
    { EPOCH, UTC, 0, "15:51:23" },
    { EPOCH + 0.25, UTC, 3, "15:51:23.250" },
    { EPOCH + 0.9996, UTC, 3, "15:51:24.000" },
    { -EPOCH + 0.25, UTC, 2, "08:08:37.25" },
    // Durations: signed, in no time zone, never wrapping at a day.
    { 3723.5, UTC, 1, "1:02:03.5" },
    { -1.5, UTC, 3, "-0:00:01.500" },
    { 0.0, UTC, 0, "0:00:00" },
    { 360000.0, UTC, 0, "100:00:00" },
    { 566.676, LOCAL, 3, "0:09:26.676" },
    // Too large to round exactly.
    { 1e16, UTC, 0, "10000000000000000" },
    { std::numeric_limits<double>::infinity(), UTC, 0, "inf" },
  };
  for (const auto& test_case : cases) {
    EXPECT_EQ(
        formatTimeLabel(test_case.seconds, test_case.format, test_case.decimals).toStdString(),
        test_case.text);
  }
}

TEST(TimeLabel, LocalClockIsTheSystemZone) {
  const QString expected = QDateTime::fromSecsSinceEpoch(1794066683).toString("HH:mm:ss");
  EXPECT_EQ(formatTimeLabel(EPOCH, TimeLabelFormat::LOCAL_CLOCK, 0), expected);
}

TEST(TimeLabel, DecimalsForStep) {
  EXPECT_EQ(clockDecimalsForStep(60.0), 0);
  EXPECT_EQ(clockDecimalsForStep(1.0), 0);
  EXPECT_EQ(clockDecimalsForStep(0.5), 1);
  EXPECT_EQ(clockDecimalsForStep(0.0999999999), 1);
  EXPECT_EQ(clockDecimalsForStep(0.002), 3);
  EXPECT_EQ(clockDecimalsForStep(1e-9), 6);
  EXPECT_EQ(clockDecimalsForStep(0.0), 3);
}

TEST_F(ValueLabel, TimeTicksInSecondsAreValues) {
  QLocale::setDefault(QLocale::c());
  ScaleDiv div;
  div.major = { 0.0, 200.0, 400.0 };
  div.upper = 400.0;
  EXPECT_EQ(timeTickLabel(200.0, div, TimeLabelFormat::SECONDS).toStdString(), "200");
  div.major = { EPOCH, EPOCH + 0.5 };
  EXPECT_EQ(timeTickLabel(EPOCH, div, TimeLabelFormat::SECONDS).toStdString(), "1794066683");
  EXPECT_EQ(timeTickLabel(EPOCH + 0.5, div, TimeLabelFormat::SECONDS).toStdString(),
            "1794066683.5");
}

TEST(TimeLabel, DecimalsFollowTheMajorTicks) {
  ScaleDiv div;
  div.lower = EPOCH;
  div.upper = EPOCH + 0.05;
  const auto format = TimeLabelFormat::UTC_CLOCK;
  // With fewer than two major ticks the width of the axis decides.
  EXPECT_EQ(timeTickLabel(EPOCH, div, format).toStdString(), "15:51:23.00");
  div.major = { EPOCH, EPOCH + 0.5, EPOCH + 1.0 };
  EXPECT_EQ(timeTickLabel(EPOCH, div, format).toStdString(), "15:51:23.0");
  div.major = { EPOCH, EPOCH + 60.0 };
  EXPECT_EQ(timeTickLabel(EPOCH, div, format).toStdString(), "15:51:23");
}

}  // namespace
}  // namespace splot
