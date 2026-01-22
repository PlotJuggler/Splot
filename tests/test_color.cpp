#include <gtest/gtest.h>
#include <splot/color.h>

using namespace splot;

// Test rgb8() constructor
TEST(ColorTest, Rgb8Constructor) {
  Color white = Color::rgb8(255, 255, 255);
  EXPECT_FLOAT_EQ(white.r, 1.0f);
  EXPECT_FLOAT_EQ(white.g, 1.0f);
  EXPECT_FLOAT_EQ(white.b, 1.0f);
  EXPECT_FLOAT_EQ(white.a, 1.0f);

  Color black = Color::rgb8(0, 0, 0);
  EXPECT_FLOAT_EQ(black.r, 0.0f);
  EXPECT_FLOAT_EQ(black.g, 0.0f);
  EXPECT_FLOAT_EQ(black.b, 0.0f);
  EXPECT_FLOAT_EQ(black.a, 1.0f);

  Color red = Color::rgb8(255, 0, 0);
  EXPECT_FLOAT_EQ(red.r, 1.0f);
  EXPECT_FLOAT_EQ(red.g, 0.0f);
  EXPECT_FLOAT_EQ(red.b, 0.0f);
  EXPECT_FLOAT_EQ(red.a, 1.0f);

  Color gray = Color::rgb8(128, 128, 128);
  EXPECT_NEAR(gray.r, 0.502f, 0.01f);  // 128/255 ≈ 0.502
  EXPECT_NEAR(gray.g, 0.502f, 0.01f);
  EXPECT_NEAR(gray.b, 0.502f, 0.01f);
  EXPECT_FLOAT_EQ(gray.a, 1.0f);
}

// Test rgba8() constructor
TEST(ColorTest, Rgba8Constructor) {
  Color semi_transparent = Color::rgba8(255, 0, 0, 128);
  EXPECT_FLOAT_EQ(semi_transparent.r, 1.0f);
  EXPECT_FLOAT_EQ(semi_transparent.g, 0.0f);
  EXPECT_FLOAT_EQ(semi_transparent.b, 0.0f);
  EXPECT_NEAR(semi_transparent.a, 0.502f, 0.01f);  // 128/255 ≈ 0.502

  Color transparent = Color::rgba8(0, 0, 0, 0);
  EXPECT_FLOAT_EQ(transparent.r, 0.0f);
  EXPECT_FLOAT_EQ(transparent.g, 0.0f);
  EXPECT_FLOAT_EQ(transparent.b, 0.0f);
  EXPECT_FLOAT_EQ(transparent.a, 0.0f);
}

// Test fromHex() with 6-digit format
TEST(ColorTest, FromHex6Digits) {
  Color white = Color::fromHex("#ffffff");
  EXPECT_FLOAT_EQ(white.r, 1.0f);
  EXPECT_FLOAT_EQ(white.g, 1.0f);
  EXPECT_FLOAT_EQ(white.b, 1.0f);
  EXPECT_FLOAT_EQ(white.a, 1.0f);

  Color red = Color::fromHex("#ff0000");
  EXPECT_FLOAT_EQ(red.r, 1.0f);
  EXPECT_FLOAT_EQ(red.g, 0.0f);
  EXPECT_FLOAT_EQ(red.b, 0.0f);

  Color green = Color::fromHex("#00ff00");
  EXPECT_FLOAT_EQ(green.r, 0.0f);
  EXPECT_FLOAT_EQ(green.g, 1.0f);
  EXPECT_FLOAT_EQ(green.b, 0.0f);

  Color blue = Color::fromHex("#0000ff");
  EXPECT_FLOAT_EQ(blue.r, 0.0f);
  EXPECT_FLOAT_EQ(blue.g, 0.0f);
  EXPECT_FLOAT_EQ(blue.b, 1.0f);
}

// Test fromHex() without '#' prefix
TEST(ColorTest, FromHexNoPrefix) {
  Color white = Color::fromHex("ffffff");
  EXPECT_FLOAT_EQ(white.r, 1.0f);
  EXPECT_FLOAT_EQ(white.g, 1.0f);
  EXPECT_FLOAT_EQ(white.b, 1.0f);

  Color red = Color::fromHex("ff0000");
  EXPECT_FLOAT_EQ(red.r, 1.0f);
  EXPECT_FLOAT_EQ(red.g, 0.0f);
  EXPECT_FLOAT_EQ(red.b, 0.0f);
}

// Test fromHex() with 3-digit shorthand
TEST(ColorTest, FromHex3Digits) {
  Color white = Color::fromHex("#fff");
  EXPECT_FLOAT_EQ(white.r, 1.0f);
  EXPECT_FLOAT_EQ(white.g, 1.0f);
  EXPECT_FLOAT_EQ(white.b, 1.0f);

  Color red = Color::fromHex("#f00");
  EXPECT_FLOAT_EQ(red.r, 1.0f);
  EXPECT_FLOAT_EQ(red.g, 0.0f);
  EXPECT_FLOAT_EQ(red.b, 0.0f);

  Color cyan = Color::fromHex("#0ff");
  EXPECT_FLOAT_EQ(cyan.r, 0.0f);
  EXPECT_FLOAT_EQ(cyan.g, 1.0f);
  EXPECT_FLOAT_EQ(cyan.b, 1.0f);

  Color gray = Color::fromHex("#888");
  EXPECT_NEAR(gray.r, 0.533f, 0.01f);  // 0x88 / 255 ≈ 0.533
  EXPECT_NEAR(gray.g, 0.533f, 0.01f);
  EXPECT_NEAR(gray.b, 0.533f, 0.01f);
}

// Test fromHex() with 8-digit format (with alpha)
TEST(ColorTest, FromHex8Digits) {
  Color semi_red = Color::fromHex("#ff000080");
  EXPECT_FLOAT_EQ(semi_red.r, 1.0f);
  EXPECT_FLOAT_EQ(semi_red.g, 0.0f);
  EXPECT_FLOAT_EQ(semi_red.b, 0.0f);
  EXPECT_NEAR(semi_red.a, 0.502f, 0.01f);  // 0x80 / 255 ≈ 0.502

  Color transparent_white = Color::fromHex("#ffffff00");
  EXPECT_FLOAT_EQ(transparent_white.r, 1.0f);
  EXPECT_FLOAT_EQ(transparent_white.g, 1.0f);
  EXPECT_FLOAT_EQ(transparent_white.b, 1.0f);
  EXPECT_FLOAT_EQ(transparent_white.a, 0.0f);
}

// Test fromHex() case insensitivity
TEST(ColorTest, FromHexCaseInsensitive) {
  Color upper = Color::fromHex("#FFFFFF");
  Color lower = Color::fromHex("#ffffff");
  Color mixed = Color::fromHex("#FfFfFf");

  EXPECT_FLOAT_EQ(upper.r, lower.r);
  EXPECT_FLOAT_EQ(upper.g, lower.g);
  EXPECT_FLOAT_EQ(upper.b, lower.b);

  EXPECT_FLOAT_EQ(mixed.r, lower.r);
  EXPECT_FLOAT_EQ(mixed.g, lower.g);
  EXPECT_FLOAT_EQ(mixed.b, lower.b);
}

// Test fromHex() error handling
TEST(ColorTest, FromHexInvalidInput) {
  EXPECT_THROW(Color::fromHex(""), std::invalid_argument);
  EXPECT_THROW(Color::fromHex(nullptr), std::invalid_argument);
  EXPECT_THROW(Color::fromHex("ff"), std::invalid_argument);       // Too short
  EXPECT_THROW(Color::fromHex("fffff"), std::invalid_argument);    // Wrong length
  EXPECT_THROW(Color::fromHex("fffffff"), std::invalid_argument);  // Wrong length
  EXPECT_THROW(Color::fromHex("gggggg"), std::invalid_argument);   // Invalid hex
  EXPECT_THROW(Color::fromHex("#xyz"), std::invalid_argument);     // Invalid hex
}

// Test round-trip conversion: rgb8 -> toUint32 -> fromUint32
TEST(ColorTest, RoundTripRgb8) {
  Color original = Color::rgb8(123, 45, 67);
  uint32_t packed = original.toUint32();
  Color restored = Color::fromUint32(packed);

  EXPECT_NEAR(restored.r, original.r, 0.01f);
  EXPECT_NEAR(restored.g, original.g, 0.01f);
  EXPECT_NEAR(restored.b, original.b, 0.01f);
  EXPECT_NEAR(restored.a, original.a, 0.01f);
}

// Test round-trip conversion: fromHex -> toUint32 -> fromUint32
TEST(ColorTest, RoundTripFromHex) {
  Color original = Color::fromHex("#1a2b3c");
  uint32_t packed = original.toUint32();
  Color restored = Color::fromUint32(packed);

  EXPECT_NEAR(restored.r, original.r, 0.01f);
  EXPECT_NEAR(restored.g, original.g, 0.01f);
  EXPECT_NEAR(restored.b, original.b, 0.01f);
  EXPECT_NEAR(restored.a, original.a, 0.01f);
}
