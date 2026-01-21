/**
 * @file test_plot_exporter.cpp
 * @brief Unit tests for PlotExporter class
 *
 * Note: Full rendering tests require a Sokol context. See examples/18_export.cpp
 * for integration testing with visual verification.
 */

#include "splot/plot_exporter.h"

#include <gtest/gtest.h>

#include <filesystem>
#include <fstream>

namespace {

class PlotExporterTest : public ::testing::Test {
protected:
    void TearDown() override {
        // Clean up any test files created
        for (const auto& file : test_files_) {
            if (std::filesystem::exists(file)) {
                std::filesystem::remove(file);
            }
        }
    }

    void trackTestFile(const std::string& path) {
        test_files_.push_back(path);
    }

private:
    std::vector<std::string> test_files_;
};

// ============================================================================
// Construction and API tests
// ============================================================================

TEST_F(PlotExporterTest, DefaultConstruction) {
    splot::PlotExporter exporter;
    // Should construct without error
    SUCCEED();
}

TEST_F(PlotExporterTest, MoveConstruction) {
    splot::PlotExporter exporter1;
    exporter1.setBackgroundColor(splot::Color::red());

    splot::PlotExporter exporter2 = std::move(exporter1);
    EXPECT_FLOAT_EQ(exporter2.backgroundColor().r, 1.0F);
    EXPECT_FLOAT_EQ(exporter2.backgroundColor().g, 0.0F);
}

TEST_F(PlotExporterTest, MoveAssignment) {
    splot::PlotExporter exporter1;
    exporter1.setBackgroundColor(splot::Color::blue());

    splot::PlotExporter exporter2;
    exporter2 = std::move(exporter1);
    EXPECT_FLOAT_EQ(exporter2.backgroundColor().b, 1.0F);
}

// ============================================================================
// Background color tests
// ============================================================================

TEST_F(PlotExporterTest, DefaultBackgroundColor) {
    splot::PlotExporter exporter;
    splot::Color bg = exporter.backgroundColor();

    // Default should be white
    EXPECT_FLOAT_EQ(bg.r, 1.0F);
    EXPECT_FLOAT_EQ(bg.g, 1.0F);
    EXPECT_FLOAT_EQ(bg.b, 1.0F);
    EXPECT_FLOAT_EQ(bg.a, 1.0F);
}

TEST_F(PlotExporterTest, SetBackgroundColor) {
    splot::PlotExporter exporter;
    splot::Color custom = splot::Color::rgba(0.1F, 0.2F, 0.3F, 0.8F);
    exporter.setBackgroundColor(custom);

    splot::Color bg = exporter.backgroundColor();
    EXPECT_FLOAT_EQ(bg.r, 0.1F);
    EXPECT_FLOAT_EQ(bg.g, 0.2F);
    EXPECT_FLOAT_EQ(bg.b, 0.3F);
    EXPECT_FLOAT_EQ(bg.a, 0.8F);
}

TEST_F(PlotExporterTest, SetBackgroundColorMultipleTimes) {
    splot::PlotExporter exporter;

    exporter.setBackgroundColor(splot::Color::red());
    EXPECT_FLOAT_EQ(exporter.backgroundColor().r, 1.0F);

    exporter.setBackgroundColor(splot::Color::green());
    EXPECT_FLOAT_EQ(exporter.backgroundColor().g, 1.0F);

    exporter.setBackgroundColor(splot::Color::blue());
    EXPECT_FLOAT_EQ(exporter.backgroundColor().b, 1.0F);
}

// ============================================================================
// Export validation tests (without Sokol context - these should fail gracefully)
// ============================================================================

TEST_F(PlotExporterTest, ExportPNGWithNullCallback) {
    splot::PlotExporter exporter;
    trackTestFile("/tmp/test_null_callback.png");

    // Null callback should fail
    bool result = exporter.exportPNG("/tmp/test_null_callback.png", 100, 100, nullptr);
    EXPECT_FALSE(result);
}

TEST_F(PlotExporterTest, ExportJPEGWithNullCallback) {
    splot::PlotExporter exporter;
    trackTestFile("/tmp/test_null_callback.jpg");

    bool result = exporter.exportJPEG("/tmp/test_null_callback.jpg", 100, 100, nullptr, 90);
    EXPECT_FALSE(result);
}

TEST_F(PlotExporterTest, ExportPNGWithInvalidDimensions) {
    splot::PlotExporter exporter;
    auto dummyRender = [](int, int) {};

    trackTestFile("/tmp/test_invalid.png");

    // Zero dimensions should fail
    EXPECT_FALSE(exporter.exportPNG("/tmp/test_invalid.png", 0, 100, dummyRender));
    EXPECT_FALSE(exporter.exportPNG("/tmp/test_invalid.png", 100, 0, dummyRender));
    EXPECT_FALSE(exporter.exportPNG("/tmp/test_invalid.png", 0, 0, dummyRender));

    // Negative dimensions should fail
    EXPECT_FALSE(exporter.exportPNG("/tmp/test_invalid.png", -1, 100, dummyRender));
    EXPECT_FALSE(exporter.exportPNG("/tmp/test_invalid.png", 100, -1, dummyRender));
}

TEST_F(PlotExporterTest, ExportJPEGWithInvalidDimensions) {
    splot::PlotExporter exporter;
    auto dummyRender = [](int, int) {};

    trackTestFile("/tmp/test_invalid.jpg");

    EXPECT_FALSE(exporter.exportJPEG("/tmp/test_invalid.jpg", 0, 100, dummyRender));
    EXPECT_FALSE(exporter.exportJPEG("/tmp/test_invalid.jpg", 100, 0, dummyRender));
}

// ============================================================================
// JPEG quality parameter tests
// ============================================================================

TEST_F(PlotExporterTest, JPEGQualityBounds) {
    splot::PlotExporter exporter;
    auto dummyRender = [](int, int) {};

    trackTestFile("/tmp/test_quality.jpg");

    // These will fail without Sokol context, but shouldn't crash
    // We're testing that the quality parameter is accepted
    exporter.exportJPEG("/tmp/test_quality.jpg", 100, 100, dummyRender, 1);    // Min quality
    exporter.exportJPEG("/tmp/test_quality.jpg", 100, 100, dummyRender, 100);  // Max quality
    exporter.exportJPEG("/tmp/test_quality.jpg", 100, 100, dummyRender, 50);   // Mid quality

    // No crash = success
    SUCCEED();
}

// ============================================================================
// File extension tests (informational - actual export depends on content)
// ============================================================================

TEST_F(PlotExporterTest, PNGFileExtension) {
    splot::PlotExporter exporter;
    auto dummyRender = [](int, int) {};

    // Test various path formats
    trackTestFile("/tmp/test.png");
    trackTestFile("/tmp/TEST.PNG");
    trackTestFile("/tmp/test.file.png");

    // These will fail without Sokol, but paths should be accepted
    exporter.exportPNG("/tmp/test.png", 100, 100, dummyRender);
    exporter.exportPNG("/tmp/TEST.PNG", 100, 100, dummyRender);
    exporter.exportPNG("/tmp/test.file.png", 100, 100, dummyRender);

    SUCCEED();
}

TEST_F(PlotExporterTest, JPEGFileExtensions) {
    splot::PlotExporter exporter;
    auto dummyRender = [](int, int) {};

    trackTestFile("/tmp/test.jpg");
    trackTestFile("/tmp/test.jpeg");
    trackTestFile("/tmp/test.JPG");

    exporter.exportJPEG("/tmp/test.jpg", 100, 100, dummyRender);
    exporter.exportJPEG("/tmp/test.jpeg", 100, 100, dummyRender);
    exporter.exportJPEG("/tmp/test.JPG", 100, 100, dummyRender);

    SUCCEED();
}

}  // namespace
