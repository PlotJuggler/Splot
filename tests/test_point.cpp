#include <gtest/gtest.h>
#include <splot/point.h>

using namespace splot;

// Test default construction
TEST(PointTest, DefaultConstructor) {
  Point2D p;
  EXPECT_DOUBLE_EQ(p.x, 0.0);
  EXPECT_DOUBLE_EQ(p.y, 0.0);
  EXPECT_TRUE(p.isNull());

  Point2F pf;
  EXPECT_FLOAT_EQ(pf.x, 0.0f);
  EXPECT_FLOAT_EQ(pf.y, 0.0f);

  Point2I pi;
  EXPECT_EQ(pi.x, 0);
  EXPECT_EQ(pi.y, 0);
}

// Test value construction
TEST(PointTest, ValueConstructor) {
  Point2D p(3.5, 7.2);
  EXPECT_DOUBLE_EQ(p.x, 3.5);
  EXPECT_DOUBLE_EQ(p.y, 7.2);
  EXPECT_FALSE(p.isNull());

  Point2I pi(10, 20);
  EXPECT_EQ(pi.x, 10);
  EXPECT_EQ(pi.y, 20);
}

// Test addition
TEST(PointTest, Addition) {
  Point2D p1(1.0, 2.0);
  Point2D p2(3.0, 4.0);
  Point2D result = p1 + p2;

  EXPECT_DOUBLE_EQ(result.x, 4.0);
  EXPECT_DOUBLE_EQ(result.y, 6.0);

  // Test compound assignment
  p1 += p2;
  EXPECT_DOUBLE_EQ(p1.x, 4.0);
  EXPECT_DOUBLE_EQ(p1.y, 6.0);
}

// Test subtraction
TEST(PointTest, Subtraction) {
  Point2D p1(5.0, 8.0);
  Point2D p2(2.0, 3.0);
  Point2D result = p1 - p2;

  EXPECT_DOUBLE_EQ(result.x, 3.0);
  EXPECT_DOUBLE_EQ(result.y, 5.0);

  // Test compound assignment
  p1 -= p2;
  EXPECT_DOUBLE_EQ(p1.x, 3.0);
  EXPECT_DOUBLE_EQ(p1.y, 5.0);
}

// Test negation
TEST(PointTest, Negation) {
  Point2D p(3.0, -4.0);
  Point2D neg = -p;

  EXPECT_DOUBLE_EQ(neg.x, -3.0);
  EXPECT_DOUBLE_EQ(neg.y, 4.0);
}

// Test scalar multiplication
TEST(PointTest, ScalarMultiplication) {
  Point2D p(2.0, 3.0);
  Point2D scaled1 = p * 2.5;
  Point2D scaled2 = 2.5 * p;  // Test commutative property

  EXPECT_DOUBLE_EQ(scaled1.x, 5.0);
  EXPECT_DOUBLE_EQ(scaled1.y, 7.5);
  EXPECT_DOUBLE_EQ(scaled2.x, 5.0);
  EXPECT_DOUBLE_EQ(scaled2.y, 7.5);

  // Test compound assignment
  p *= 2.5;
  EXPECT_DOUBLE_EQ(p.x, 5.0);
  EXPECT_DOUBLE_EQ(p.y, 7.5);
}

// Test scalar division
TEST(PointTest, ScalarDivision) {
  Point2D p(10.0, 15.0);
  Point2D divided = p / 5.0;

  EXPECT_DOUBLE_EQ(divided.x, 2.0);
  EXPECT_DOUBLE_EQ(divided.y, 3.0);

  // Test compound assignment
  p /= 5.0;
  EXPECT_DOUBLE_EQ(p.x, 2.0);
  EXPECT_DOUBLE_EQ(p.y, 3.0);
}

// Test equality
TEST(PointTest, Equality) {
  Point2D p1(1.5, 2.5);
  Point2D p2(1.5, 2.5);
  Point2D p3(1.5, 3.0);

  EXPECT_TRUE(p1 == p2);
  EXPECT_FALSE(p1 == p3);
  EXPECT_TRUE(p1 != p3);
  EXPECT_FALSE(p1 != p2);
}

// Test distance calculations
TEST(PointTest, Distance) {
  Point2D p1(0.0, 0.0);
  Point2D p2(3.0, 4.0);

  // Pythagorean triple: 3-4-5
  EXPECT_DOUBLE_EQ(p1.distanceTo(p2), 5.0);
  EXPECT_DOUBLE_EQ(p2.distanceTo(p1), 5.0);
  EXPECT_DOUBLE_EQ(p1.distanceSquaredTo(p2), 25.0);

  // Distance to self should be zero
  EXPECT_DOUBLE_EQ(p1.distanceTo(p1), 0.0);
}

// Test length calculations
TEST(PointTest, Length) {
  Point2D p(3.0, 4.0);

  EXPECT_DOUBLE_EQ(p.length(), 5.0);
  EXPECT_DOUBLE_EQ(p.lengthSquared(), 25.0);

  Point2D zero(0.0, 0.0);
  EXPECT_DOUBLE_EQ(zero.length(), 0.0);
}

// Test normalization
TEST(PointTest, Normalization) {
  Point2D p(3.0, 4.0);
  Point2D normalized = p.normalized();

  EXPECT_NEAR(normalized.length(), 1.0, 1e-10);
  EXPECT_NEAR(normalized.x, 0.6, 1e-10);  // 3/5
  EXPECT_NEAR(normalized.y, 0.8, 1e-10);  // 4/5

  // Normalizing zero vector should return zero
  Point2D zero(0.0, 0.0);
  Point2D zeroNorm = zero.normalized();
  EXPECT_TRUE(zeroNorm.isNull());
}

// Test dot product
TEST(PointTest, DotProduct) {
  Point2D p1(2.0, 3.0);
  Point2D p2(4.0, 5.0);

  // 2*4 + 3*5 = 8 + 15 = 23
  EXPECT_DOUBLE_EQ(p1.dot(p2), 23.0);
  EXPECT_DOUBLE_EQ(p2.dot(p1), 23.0);  // Commutative

  // Perpendicular vectors have dot product of zero
  Point2D v1(1.0, 0.0);
  Point2D v2(0.0, 1.0);
  EXPECT_DOUBLE_EQ(v1.dot(v2), 0.0);
}

// Test with integer coordinates
TEST(PointTest, IntegerCoordinates) {
  Point2I p1(10, 20);
  Point2I p2(5, 8);

  Point2I sum = p1 + p2;
  EXPECT_EQ(sum.x, 15);
  EXPECT_EQ(sum.y, 28);

  Point2I diff = p1 - p2;
  EXPECT_EQ(diff.x, 5);
  EXPECT_EQ(diff.y, 12);

  Point2I scaled = p1 * 2;
  EXPECT_EQ(scaled.x, 20);
  EXPECT_EQ(scaled.y, 40);

  Point2I divided = p1 / 2;  // Integer division
  EXPECT_EQ(divided.x, 5);
  EXPECT_EQ(divided.y, 10);
}

// Test with float coordinates
TEST(PointTest, FloatCoordinates) {
  Point2F p1(1.5f, 2.5f);
  Point2F p2(0.5f, 1.5f);

  Point2F sum = p1 + p2;
  EXPECT_FLOAT_EQ(sum.x, 2.0f);
  EXPECT_FLOAT_EQ(sum.y, 4.0f);

  Point2F scaled = p1 * 2.0f;
  EXPECT_FLOAT_EQ(scaled.x, 3.0f);
  EXPECT_FLOAT_EQ(scaled.y, 5.0f);
}
