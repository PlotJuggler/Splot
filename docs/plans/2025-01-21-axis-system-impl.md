# M2.3 Axis System Implementation Plan

> **For Claude:** REQUIRED SUB-SKILL: Use superpowers:executing-plans to implement this plan task-by-task.

**Goal:** Implement axis system with "nice numbers" tick calculation, numeric labels via sokol_fontstash, and rendering at four positions.

**Architecture:** ScaleEngine calculates tick positions, NumericFormatter formats values to strings, TextRenderer wraps sokol_fontstash, Axis combines these to render axis lines, ticks, and labels.

**Tech Stack:** C++20, Sokol (sokol_gfx, sokol_fontstash), stb_truetype, embedded font

---

## Task 1: Add stb_truetype Header

**Files:**
- Create: `external/stb/stb_truetype.h`

**Step 1: Download stb_truetype**

```bash
curl -o external/stb/stb_truetype.h https://raw.githubusercontent.com/nothings/stb/master/stb_truetype.h
```

**Step 2: Verify file exists**

```bash
ls -la external/stb/stb_truetype.h
```
Expected: File exists, ~200KB

**Step 3: Commit**

```bash
git add external/stb/stb_truetype.h
git commit -m "Add stb_truetype header for font rendering"
```

---

## Task 2: Add Embedded Font

**Files:**
- Create: `src/fonts/roboto_regular.h`

**Step 1: Download font and convert to C array**

We need a small, permissive-license font. Roboto Regular is ~160KB.

```bash
mkdir -p src/fonts
curl -L -o /tmp/Roboto-Regular.ttf "https://github.com/googlefonts/roboto/raw/main/src/hinted/Roboto-Regular.ttf"
xxd -i /tmp/Roboto-Regular.ttf > src/fonts/roboto_regular.h
```

**Step 2: Fix the generated header**

Edit `src/fonts/roboto_regular.h` to add proper namespace:

```cpp
// Roboto Regular font - Apache License 2.0
// Auto-generated from Roboto-Regular.ttf

#pragma once

#include <cstddef>

namespace splot {
namespace fonts {

// Font data (rename from xxd output)
extern const unsigned char roboto_regular_ttf[];
extern const size_t roboto_regular_ttf_len;

}  // namespace fonts
}  // namespace splot
```

**Step 3: Create source file**

Create `src/fonts/roboto_regular.cpp` with the actual data array from xxd output.

**Step 4: Verify compilation**

```bash
cd build && cmake .. -DCMAKE_BUILD_TYPE=RelWithDebInfo && cmake --build . -j$(nproc) 2>&1 | head -50
```

**Step 5: Commit**

```bash
git add src/fonts/
git commit -m "Add embedded Roboto font for axis labels"
```

---

## Task 3: ScaleEngine - Interface and Tests

**Files:**
- Create: `include/splot/scale_engine.h`
- Create: `tests/test_scale_engine.cpp`
- Modify: `tests/CMakeLists.txt`

**Step 1: Write failing tests**

Create `tests/test_scale_engine.cpp`:

```cpp
/**
 * @file test_scale_engine.cpp
 * @brief Unit tests for ScaleEngine tick calculation
 */

#include <gtest/gtest.h>
#include <splot/scale_engine.h>
#include <cmath>

using namespace splot;

// =============================================================================
// Nice Numbers Algorithm Tests
// =============================================================================

TEST(ScaleEngine, NiceNumberRounding) {
    ScaleEngine engine;

    // Should round to 1, 2, or 5 × 10^n
    EXPECT_DOUBLE_EQ(engine.niceNumber(1.0, false), 1.0);
    EXPECT_DOUBLE_EQ(engine.niceNumber(1.5, false), 2.0);
    EXPECT_DOUBLE_EQ(engine.niceNumber(3.0, false), 5.0);
    EXPECT_DOUBLE_EQ(engine.niceNumber(7.0, false), 10.0);
    EXPECT_DOUBLE_EQ(engine.niceNumber(15.0, false), 20.0);
    EXPECT_DOUBLE_EQ(engine.niceNumber(35.0, false), 50.0);
    EXPECT_DOUBLE_EQ(engine.niceNumber(75.0, false), 100.0);
}

TEST(ScaleEngine, NiceNumberCeiling) {
    ScaleEngine engine;

    // Ceiling mode for range calculation
    EXPECT_DOUBLE_EQ(engine.niceNumber(1.1, true), 2.0);
    EXPECT_DOUBLE_EQ(engine.niceNumber(2.1, true), 5.0);
    EXPECT_DOUBLE_EQ(engine.niceNumber(5.1, true), 10.0);
}

// =============================================================================
// Tick Calculation Tests
// =============================================================================

TEST(ScaleEngine, BasicTickCalculation) {
    ScaleEngine engine;
    auto result = engine.calculate(0.0, 100.0, 5);

    // Should produce ticks at 0, 20, 40, 60, 80, 100 (interval 20)
    EXPECT_EQ(result.majorTicks.size(), 6u);
    EXPECT_DOUBLE_EQ(result.majorTicks[0], 0.0);
    EXPECT_DOUBLE_EQ(result.majorTicks[1], 20.0);
    EXPECT_DOUBLE_EQ(result.majorTicks[5], 100.0);
    EXPECT_DOUBLE_EQ(result.majorInterval, 20.0);
}

TEST(ScaleEngine, NegativeRange) {
    ScaleEngine engine;
    auto result = engine.calculate(-50.0, 50.0, 5);

    // Should produce symmetric ticks around 0
    EXPECT_GE(result.majorTicks.size(), 5u);
    // Find 0 in ticks
    bool found_zero = false;
    for (double tick : result.majorTicks) {
        if (std::abs(tick) < 1e-10) found_zero = true;
    }
    EXPECT_TRUE(found_zero);
}

TEST(ScaleEngine, SmallRange) {
    ScaleEngine engine;
    auto result = engine.calculate(0.0, 1.0, 5);

    // Should produce ticks at 0, 0.2, 0.4, 0.6, 0.8, 1.0
    EXPECT_GE(result.majorTicks.size(), 5u);
    EXPECT_DOUBLE_EQ(result.majorInterval, 0.2);
}

TEST(ScaleEngine, LargeRange) {
    ScaleEngine engine;
    auto result = engine.calculate(0.0, 1000000.0, 5);

    EXPECT_GE(result.majorTicks.size(), 5u);
    EXPECT_GT(result.majorInterval, 100000.0);
}

TEST(ScaleEngine, NonZeroOrigin) {
    ScaleEngine engine;
    auto result = engine.calculate(1000.0, 1100.0, 5);

    // Ticks should be within range
    EXPECT_GE(result.majorTicks.front(), 1000.0);
    EXPECT_LE(result.majorTicks.back(), 1100.0);
}

// =============================================================================
// Minor Ticks Tests
// =============================================================================

TEST(ScaleEngine, MinorTicks) {
    ScaleEngine engine;
    auto result = engine.calculate(0.0, 100.0, 5);

    // Should have minor ticks between majors
    EXPECT_GT(result.minorTicks.size(), 0u);

    // Minor ticks should be between major ticks
    for (double minor : result.minorTicks) {
        bool between_majors = false;
        for (size_t i = 0; i + 1 < result.majorTicks.size(); ++i) {
            if (minor > result.majorTicks[i] && minor < result.majorTicks[i + 1]) {
                between_majors = true;
                break;
            }
        }
        EXPECT_TRUE(between_majors) << "Minor tick " << minor << " not between majors";
    }
}

TEST(ScaleEngine, MinorTickCount) {
    ScaleEngine engine;

    // For interval 20 (using 2), should have 4 minors per major
    auto result = engine.calculate(0.0, 100.0, 5);
    size_t minors_per_major = result.minorTicks.size() / (result.majorTicks.size() - 1);
    EXPECT_TRUE(minors_per_major == 4 || minors_per_major == 3);
}

// =============================================================================
// Edge Cases
// =============================================================================

TEST(ScaleEngine, ZeroRange) {
    ScaleEngine engine;
    auto result = engine.calculate(50.0, 50.0, 5);

    // Should handle gracefully - return at least the value itself
    EXPECT_GE(result.majorTicks.size(), 1u);
}

TEST(ScaleEngine, VerySmallRange) {
    ScaleEngine engine;
    auto result = engine.calculate(0.0, 1e-10, 5);

    EXPECT_GE(result.majorTicks.size(), 2u);
}

TEST(ScaleEngine, InvertedRange) {
    ScaleEngine engine;
    // max < min - should swap internally
    auto result = engine.calculate(100.0, 0.0, 5);

    EXPECT_GE(result.majorTicks.size(), 5u);
}
```

**Step 2: Create header stub**

Create `include/splot/scale_engine.h`:

```cpp
/**
 * @file scale_engine.h
 * @brief ScaleEngine for calculating "nice" tick positions
 */

#pragma once

#include <vector>

namespace splot {

/**
 * @brief Result of tick calculation
 */
struct TickResult {
    double majorInterval = 0.0;
    double minorInterval = 0.0;
    std::vector<double> majorTicks;
    std::vector<double> minorTicks;
};

/**
 * @brief Calculates "nice" tick positions for axis scales
 *
 * Uses Paul Heckbert's "nice numbers" algorithm to find human-friendly
 * tick intervals (1, 2, 5 × 10^n).
 */
class ScaleEngine {
public:
    /**
     * @brief Calculate tick positions for a data range
     *
     * @param dataMin Minimum data value
     * @param dataMax Maximum data value
     * @param targetMajorTicks Desired number of major ticks (approximate)
     * @return TickResult with major and minor tick positions
     */
    [[nodiscard]] TickResult calculate(double dataMin, double dataMax,
                                       int targetMajorTicks = 5) const;

    /**
     * @brief Round a number to a "nice" value (1, 2, 5 × 10^n)
     *
     * @param value The value to round
     * @param ceiling If true, round up; if false, round to nearest
     * @return The nice number
     */
    [[nodiscard]] double niceNumber(double value, bool ceiling) const;
};

}  // namespace splot
```

**Step 3: Update tests CMakeLists.txt**

Add to `tests/CMakeLists.txt`:

```cmake
add_executable(test_scale_engine test_scale_engine.cpp)
target_link_libraries(test_scale_engine PRIVATE splot GTest::gtest_main)
add_test(NAME ScaleEngineTests COMMAND test_scale_engine)
```

**Step 4: Run tests to verify they fail**

```bash
cd build && cmake .. && cmake --build . -j$(nproc) 2>&1 | tail -20
```
Expected: Linker error - ScaleEngine::calculate not defined

**Step 5: Commit test file**

```bash
git add include/splot/scale_engine.h tests/test_scale_engine.cpp tests/CMakeLists.txt
git commit -m "Add ScaleEngine tests (TDD - failing)"
```

---

## Task 4: ScaleEngine - Implementation

**Files:**
- Create: `src/scale_engine.cpp`
- Modify: `CMakeLists.txt`

**Step 1: Implement ScaleEngine**

Create `src/scale_engine.cpp`:

```cpp
/**
 * @file scale_engine.cpp
 * @brief ScaleEngine implementation - "nice numbers" tick calculation
 */

#include "splot/scale_engine.h"
#include <algorithm>
#include <cmath>

namespace splot {

double ScaleEngine::niceNumber(double value, bool ceiling) const {
    if (value <= 0.0) {
        return 0.0;
    }

    double exponent = std::floor(std::log10(value));
    double fraction = value / std::pow(10.0, exponent);
    double nice_fraction;

    if (ceiling) {
        if (fraction <= 1.0) nice_fraction = 1.0;
        else if (fraction <= 2.0) nice_fraction = 2.0;
        else if (fraction <= 5.0) nice_fraction = 5.0;
        else nice_fraction = 10.0;
    } else {
        if (fraction < 1.5) nice_fraction = 1.0;
        else if (fraction < 3.0) nice_fraction = 2.0;
        else if (fraction < 7.0) nice_fraction = 5.0;
        else nice_fraction = 10.0;
    }

    return nice_fraction * std::pow(10.0, exponent);
}

TickResult ScaleEngine::calculate(double dataMin, double dataMax,
                                   int targetMajorTicks) const {
    TickResult result;

    // Handle inverted range
    if (dataMin > dataMax) {
        std::swap(dataMin, dataMax);
    }

    // Handle zero or tiny range
    double range = dataMax - dataMin;
    if (range < 1e-15) {
        // Expand range around the value
        double center = (dataMin + dataMax) / 2.0;
        if (std::abs(center) < 1e-15) {
            dataMin = -1.0;
            dataMax = 1.0;
        } else {
            double expand = std::abs(center) * 0.1;
            dataMin = center - expand;
            dataMax = center + expand;
        }
        range = dataMax - dataMin;
    }

    // Calculate nice interval
    double rough_interval = range / static_cast<double>(std::max(1, targetMajorTicks - 1));
    result.majorInterval = niceNumber(rough_interval, false);

    // Calculate nice bounds
    double nice_min = std::floor(dataMin / result.majorInterval) * result.majorInterval;
    double nice_max = std::ceil(dataMax / result.majorInterval) * result.majorInterval;

    // Generate major ticks
    for (double tick = nice_min; tick <= nice_max + result.majorInterval * 0.001;
         tick += result.majorInterval) {
        if (tick >= dataMin - result.majorInterval * 0.001 &&
            tick <= dataMax + result.majorInterval * 0.001) {
            result.majorTicks.push_back(tick);
        }
    }

    // Calculate minor interval (4 or 5 subdivisions based on major interval digit)
    double digit = result.majorInterval / std::pow(10.0, std::floor(std::log10(result.majorInterval)));
    int subdivisions = (digit < 2.5) ? 5 : 4;  // 5 for 1, 2; 4 for 5
    result.minorInterval = result.majorInterval / static_cast<double>(subdivisions);

    // Generate minor ticks
    for (double tick = nice_min; tick <= nice_max; tick += result.minorInterval) {
        // Skip if this is a major tick position
        double remainder = std::fmod(tick - nice_min + result.majorInterval * 0.0001,
                                     result.majorInterval);
        bool is_major = remainder < result.majorInterval * 0.001 ||
                        remainder > result.majorInterval * 0.999;

        if (!is_major && tick >= dataMin && tick <= dataMax) {
            result.minorTicks.push_back(tick);
        }
    }

    return result;
}

}  // namespace splot
```

**Step 2: Update CMakeLists.txt**

Add `src/scale_engine.cpp` to SPLOT_SOURCES.

**Step 3: Build and run tests**

```bash
cd build && cmake .. && cmake --build . -j$(nproc) && ctest -R ScaleEngine --output-on-failure
```
Expected: All tests pass

**Step 4: Commit**

```bash
git add src/scale_engine.cpp CMakeLists.txt
git commit -m "Implement ScaleEngine with nice numbers algorithm"
```

---

## Task 5: TickLabelFormatter - Interface and Implementation

**Files:**
- Create: `include/splot/tick_label_formatter.h`
- Create: `src/tick_label_formatter.cpp`
- Create: `tests/test_tick_label_formatter.cpp`

**Step 1: Write failing tests**

Create `tests/test_tick_label_formatter.cpp`:

```cpp
/**
 * @file test_tick_label_formatter.cpp
 * @brief Unit tests for TickLabelFormatter
 */

#include <gtest/gtest.h>
#include <splot/tick_label_formatter.h>

using namespace splot;

TEST(NumericFormatter, Integer) {
    NumericFormatter fmt;
    EXPECT_EQ(fmt.format(0.0), "0");
    EXPECT_EQ(fmt.format(10.0), "10");
    EXPECT_EQ(fmt.format(100.0), "100");
    EXPECT_EQ(fmt.format(-50.0), "-50");
}

TEST(NumericFormatter, Decimal) {
    NumericFormatter fmt;
    EXPECT_EQ(fmt.format(0.5), "0.5");
    EXPECT_EQ(fmt.format(1.25), "1.25");
    EXPECT_EQ(fmt.format(-0.75), "-0.75");
}

TEST(NumericFormatter, NoTrailingZeros) {
    NumericFormatter fmt;
    // Should NOT produce "1.50" or "2.00"
    EXPECT_EQ(fmt.format(1.5), "1.5");
    EXPECT_EQ(fmt.format(2.0), "2");
}

TEST(NumericFormatter, ScientificNotation) {
    NumericFormatter fmt;
    // Very small
    std::string small = fmt.format(0.00001);
    EXPECT_TRUE(small.find('e') != std::string::npos || small == "0.00001");

    // Very large
    std::string large = fmt.format(1000000.0);
    EXPECT_TRUE(large.find('e') != std::string::npos || large == "1000000");
}

TEST(NumericFormatter, NearZero) {
    NumericFormatter fmt;
    // Very small numbers near zero should display as 0
    EXPECT_EQ(fmt.format(1e-16), "0");
}
```

**Step 2: Create header**

Create `include/splot/tick_label_formatter.h`:

```cpp
/**
 * @file tick_label_formatter.h
 * @brief Abstract base and numeric implementation for tick label formatting
 */

#pragma once

#include <memory>
#include <string>

namespace splot {

/**
 * @brief Abstract base class for formatting tick values to text
 *
 * Derive from this class to implement custom formatting (e.g., date/time).
 */
class TickLabelFormatter {
public:
    virtual ~TickLabelFormatter() = default;

    /**
     * @brief Format a tick value to a display string
     *
     * @param value The tick value in data coordinates
     * @return Formatted string for display
     */
    [[nodiscard]] virtual std::string format(double value) const = 0;

    /**
     * @brief Create a clone of this formatter
     */
    [[nodiscard]] virtual std::unique_ptr<TickLabelFormatter> clone() const = 0;
};

/**
 * @brief Default numeric formatter for tick labels
 *
 * Formats numbers with automatic precision:
 * - Integers displayed without decimal point
 * - Decimals with minimal trailing zeros
 * - Scientific notation for very large/small values
 */
class NumericFormatter : public TickLabelFormatter {
public:
    [[nodiscard]] std::string format(double value) const override;
    [[nodiscard]] std::unique_ptr<TickLabelFormatter> clone() const override;
};

}  // namespace splot
```

**Step 3: Implement formatter**

Create `src/tick_label_formatter.cpp`:

```cpp
/**
 * @file tick_label_formatter.cpp
 * @brief TickLabelFormatter implementations
 */

#include "splot/tick_label_formatter.h"
#include <cmath>
#include <cstdio>
#include <algorithm>

namespace splot {

std::string NumericFormatter::format(double value) const {
    // Handle near-zero values
    if (std::abs(value) < 1e-14) {
        return "0";
    }

    char buffer[64];
    double abs_val = std::abs(value);

    // Use scientific notation for very large or very small values
    if (abs_val >= 1e6 || (abs_val < 1e-3 && abs_val > 0)) {
        std::snprintf(buffer, sizeof(buffer), "%.2e", value);
    } else {
        // Determine appropriate precision
        int precision = 0;
        if (abs_val < 10) {
            precision = 2;
        } else if (abs_val < 100) {
            precision = 1;
        }

        std::snprintf(buffer, sizeof(buffer), "%.*f", precision, value);
    }

    std::string result(buffer);

    // Remove trailing zeros after decimal point
    size_t dot_pos = result.find('.');
    if (dot_pos != std::string::npos) {
        size_t e_pos = result.find('e');
        size_t end_pos = (e_pos != std::string::npos) ? e_pos : result.length();

        size_t last_nonzero = end_pos - 1;
        while (last_nonzero > dot_pos && result[last_nonzero] == '0') {
            --last_nonzero;
        }

        if (last_nonzero == dot_pos) {
            // Remove decimal point too
            result.erase(dot_pos, end_pos - dot_pos);
        } else {
            result.erase(last_nonzero + 1, end_pos - last_nonzero - 1);
        }
    }

    return result;
}

std::unique_ptr<TickLabelFormatter> NumericFormatter::clone() const {
    return std::make_unique<NumericFormatter>();
}

}  // namespace splot
```

**Step 4: Update CMakeLists.txt and tests**

Add source to SPLOT_SOURCES and test to tests/CMakeLists.txt.

**Step 5: Build and run tests**

```bash
cd build && cmake .. && cmake --build . -j$(nproc) && ctest -R TickLabelFormatter --output-on-failure
```

**Step 6: Commit**

```bash
git add include/splot/tick_label_formatter.h src/tick_label_formatter.cpp tests/test_tick_label_formatter.cpp tests/CMakeLists.txt CMakeLists.txt
git commit -m "Add TickLabelFormatter with NumericFormatter implementation"
```

---

## Task 6: TextRenderer - Interface

**Files:**
- Create: `include/splot/text_renderer.h`

**Step 1: Create header**

Create `include/splot/text_renderer.h`:

```cpp
/**
 * @file text_renderer.h
 * @brief GPU text rendering using sokol_fontstash
 */

#pragma once

#include <cstdint>
#include <memory>

namespace splot {

/**
 * @brief Text alignment options
 */
enum class TextAlign {
    Left,
    Center,
    Right
};

/**
 * @brief Vertical text alignment options
 */
enum class TextBaseline {
    Top,
    Middle,
    Bottom
};

/**
 * @brief GPU-accelerated text renderer using sokol_fontstash
 *
 * Uses PIMPL to hide fontstash/stb_truetype dependencies from header.
 */
class TextRenderer {
public:
    TextRenderer();
    ~TextRenderer();

    // Non-copyable, movable
    TextRenderer(const TextRenderer&) = delete;
    TextRenderer& operator=(const TextRenderer&) = delete;
    TextRenderer(TextRenderer&&) noexcept;
    TextRenderer& operator=(TextRenderer&&) noexcept;

    /**
     * @brief Initialize the text renderer
     *
     * Must be called after Sokol GFX is initialized.
     * Loads the embedded default font.
     */
    void init();

    /**
     * @brief Shutdown and release resources
     */
    void shutdown();

    /**
     * @brief Check if initialized
     */
    [[nodiscard]] bool isInitialized() const;

    /**
     * @brief Draw text at pixel position
     *
     * @param text The text string to render
     * @param x X position in pixels
     * @param y Y position in pixels
     * @param fontSize Font size in pixels
     * @param color RGBA color (0xRRGGBBAA)
     * @param align Horizontal alignment
     * @param baseline Vertical alignment
     */
    void drawText(const char* text, float x, float y, float fontSize,
                  uint32_t color = 0x000000FF,
                  TextAlign align = TextAlign::Left,
                  TextBaseline baseline = TextBaseline::Top);

    /**
     * @brief Measure text width
     *
     * @param text The text string to measure
     * @param fontSize Font size in pixels
     * @return Width in pixels
     */
    [[nodiscard]] float textWidth(const char* text, float fontSize);

    /**
     * @brief Flush batched text to GPU
     *
     * Call this after all drawText calls, before endFrame.
     * @param displayWidth Framebuffer width in pixels
     * @param displayHeight Framebuffer height in pixels
     */
    void flush(int displayWidth, int displayHeight);

private:
    struct Impl;
    std::unique_ptr<Impl> impl_;
};

}  // namespace splot
```

**Step 2: Commit**

```bash
git add include/splot/text_renderer.h
git commit -m "Add TextRenderer interface"
```

---

## Task 7: TextRenderer - Implementation

**Files:**
- Create: `src/text_renderer.cpp`
- Modify: `CMakeLists.txt`

**Step 1: Implement TextRenderer**

Create `src/text_renderer.cpp`:

```cpp
/**
 * @file text_renderer.cpp
 * @brief TextRenderer implementation using sokol_fontstash
 */

#include "splot/text_renderer.h"

// Must include Sokol headers before fontstash
#include "sokol_gfx.h"

// sokol_gl is required by sokol_fontstash
#define SOKOL_GL_IMPL
#include "sokol_gl.h"

// Fontstash headers
#define FONTSTASH_IMPLEMENTATION
#include "fontstash.h"

#define SOKOL_FONTSTASH_IMPL
#include "sokol_fontstash.h"

// Embedded font
#include "fonts/roboto_regular.h"

#include <cassert>

namespace splot {

struct TextRenderer::Impl {
    FONScontext* fons_context = nullptr;
    int font_normal = FONS_INVALID;
    bool initialized = false;
};

TextRenderer::TextRenderer() : impl_(std::make_unique<Impl>()) {}

TextRenderer::~TextRenderer() {
    shutdown();
}

TextRenderer::TextRenderer(TextRenderer&&) noexcept = default;
TextRenderer& TextRenderer::operator=(TextRenderer&&) noexcept = default;

void TextRenderer::init() {
    if (impl_->initialized) {
        return;
    }

    // Initialize sokol_gl (required for fontstash)
    sgl_desc_t sgl_desc = {};
    sgl_setup(&sgl_desc);

    // Create fontstash context
    impl_->fons_context = sfons_create(&(sfons_desc_t){
        .width = 512,
        .height = 512,
    });
    assert(impl_->fons_context);

    // Load embedded font
    impl_->font_normal = fonsAddFontMem(
        impl_->fons_context,
        "roboto",
        const_cast<unsigned char*>(fonts::roboto_regular_ttf),
        static_cast<int>(fonts::roboto_regular_ttf_len),
        0  // Don't free - it's static data
    );
    assert(impl_->font_normal != FONS_INVALID);

    impl_->initialized = true;
}

void TextRenderer::shutdown() {
    if (!impl_->initialized) {
        return;
    }

    if (impl_->fons_context) {
        sfons_destroy(impl_->fons_context);
        impl_->fons_context = nullptr;
    }

    sgl_shutdown();
    impl_->initialized = false;
}

bool TextRenderer::isInitialized() const {
    return impl_->initialized;
}

void TextRenderer::drawText(const char* text, float x, float y, float fontSize,
                            uint32_t color, TextAlign align, TextBaseline baseline) {
    if (!impl_->initialized || !text || !text[0]) {
        return;
    }

    fonsClearState(impl_->fons_context);
    fonsSetFont(impl_->fons_context, impl_->font_normal);
    fonsSetSize(impl_->fons_context, fontSize);

    // Convert RGBA to fontstash color (ABGR)
    unsigned char r = (color >> 24) & 0xFF;
    unsigned char g = (color >> 16) & 0xFF;
    unsigned char b = (color >> 8) & 0xFF;
    unsigned char a = color & 0xFF;
    fonsSetColor(impl_->fons_context, sfons_rgba(r, g, b, a));

    // Set alignment
    int fons_align = 0;
    switch (align) {
        case TextAlign::Left:   fons_align |= FONS_ALIGN_LEFT; break;
        case TextAlign::Center: fons_align |= FONS_ALIGN_CENTER; break;
        case TextAlign::Right:  fons_align |= FONS_ALIGN_RIGHT; break;
    }
    switch (baseline) {
        case TextBaseline::Top:    fons_align |= FONS_ALIGN_TOP; break;
        case TextBaseline::Middle: fons_align |= FONS_ALIGN_MIDDLE; break;
        case TextBaseline::Bottom: fons_align |= FONS_ALIGN_BOTTOM; break;
    }
    fonsSetAlign(impl_->fons_context, fons_align);

    fonsDrawText(impl_->fons_context, x, y, text, nullptr);
}

float TextRenderer::textWidth(const char* text, float fontSize) {
    if (!impl_->initialized || !text || !text[0]) {
        return 0.0f;
    }

    fonsClearState(impl_->fons_context);
    fonsSetFont(impl_->fons_context, impl_->font_normal);
    fonsSetSize(impl_->fons_context, fontSize);

    return fonsTextBounds(impl_->fons_context, 0, 0, text, nullptr, nullptr);
}

void TextRenderer::flush(int displayWidth, int displayHeight) {
    if (!impl_->initialized) {
        return;
    }

    sfons_flush(impl_->fons_context);

    sgl_defaults();
    sgl_matrix_mode_projection();
    sgl_ortho(0.0f, static_cast<float>(displayWidth),
              static_cast<float>(displayHeight), 0.0f,
              -1.0f, 1.0f);
    sgl_draw();
}

}  // namespace splot
```

**Step 2: Update CMakeLists.txt**

Add `src/text_renderer.cpp` and `src/fonts/roboto_regular.cpp` to SPLOT_SOURCES.

Add fontstash include path:
```cmake
target_include_directories(splot PRIVATE
    ${sokol_SOURCE_DIR}/util
)
```

**Step 3: Build and verify**

```bash
cd build && cmake .. && cmake --build . -j$(nproc) 2>&1 | tail -20
```

**Step 4: Commit**

```bash
git add src/text_renderer.cpp CMakeLists.txt
git commit -m "Implement TextRenderer with sokol_fontstash"
```

---

## Task 8: Axis - Interface

**Files:**
- Create: `include/splot/axis.h`

**Step 1: Create header**

Create `include/splot/axis.h`:

```cpp
/**
 * @file axis.h
 * @brief Axis rendering for plots
 */

#pragma once

#include "splot/scale_engine.h"
#include "splot/scale_map.h"
#include "splot/tick_label_formatter.h"

#include <memory>

namespace splot {

// Forward declarations
class LineRenderer;
class PlotArea;
class TextRenderer;

/**
 * @brief Axis position relative to plot area
 */
enum class AxisPosition {
    Left,
    Right,
    Top,
    Bottom
};

/**
 * @brief Renders an axis with tick marks and labels
 *
 * Uses ScaleEngine for tick calculation, TickLabelFormatter for labels,
 * LineRenderer for axis line and ticks, TextRenderer for labels.
 */
class Axis {
public:
    /**
     * @brief Construct axis at given position
     *
     * @param position Where to draw the axis
     * @param scaleMap Pointer to ScaleMap (not owned, must outlive Axis)
     */
    Axis(AxisPosition position, ScaleMap* scaleMap);
    ~Axis();

    // Non-copyable, movable
    Axis(const Axis&) = delete;
    Axis& operator=(const Axis&) = delete;
    Axis(Axis&&) noexcept;
    Axis& operator=(Axis&&) noexcept;

    /**
     * @brief Render the axis
     *
     * @param lineRenderer For axis line and tick marks
     * @param textRenderer For tick labels
     * @param area Plot area for positioning
     * @param canvasWidth Total canvas width in pixels
     * @param canvasHeight Total canvas height in pixels
     */
    void render(LineRenderer& lineRenderer, TextRenderer& textRenderer,
                const PlotArea& area, int canvasWidth, int canvasHeight);

    /// Show/hide the axis
    void setVisible(bool visible);
    [[nodiscard]] bool isVisible() const;

    /// Set custom tick label formatter
    void setFormatter(std::unique_ptr<TickLabelFormatter> formatter);

    /// Set target number of major ticks
    void setMajorTickCount(int count);

    /// Get axis position
    [[nodiscard]] AxisPosition position() const;

private:
    struct Impl;
    std::unique_ptr<Impl> impl_;
};

}  // namespace splot
```

**Step 2: Commit**

```bash
git add include/splot/axis.h
git commit -m "Add Axis interface"
```

---

## Task 9: Axis - Implementation

**Files:**
- Create: `src/axis.cpp`
- Modify: `CMakeLists.txt`

**Step 1: Implement Axis**

Create `src/axis.cpp`:

```cpp
/**
 * @file axis.cpp
 * @brief Axis rendering implementation
 */

#include "splot/axis.h"
#include "splot/line_renderer.h"
#include "splot/plot_area.h"
#include "splot/text_renderer.h"

namespace splot {

struct Axis::Impl {
    AxisPosition position;
    ScaleMap* scaleMap;
    ScaleEngine engine;
    std::unique_ptr<TickLabelFormatter> formatter;
    bool visible = true;
    int majorTickCount = 5;

    // Styling constants (minimal for M2.3)
    static constexpr float AXIS_LINE_WIDTH = 1.0f;
    static constexpr float MAJOR_TICK_LENGTH = 6.0f;
    static constexpr float MINOR_TICK_LENGTH = 3.0f;
    static constexpr float LABEL_OFFSET = 4.0f;
    static constexpr float FONT_SIZE = 12.0f;
    static constexpr uint32_t AXIS_COLOR = 0x000000FF;  // Black
    static constexpr uint32_t LABEL_COLOR = 0x000000FF; // Black
};

Axis::Axis(AxisPosition position, ScaleMap* scaleMap)
    : impl_(std::make_unique<Impl>()) {
    impl_->position = position;
    impl_->scaleMap = scaleMap;
    impl_->formatter = std::make_unique<NumericFormatter>();
}

Axis::~Axis() = default;
Axis::Axis(Axis&&) noexcept = default;
Axis& Axis::operator=(Axis&&) noexcept = default;

void Axis::setVisible(bool visible) {
    impl_->visible = visible;
}

bool Axis::isVisible() const {
    return impl_->visible;
}

void Axis::setFormatter(std::unique_ptr<TickLabelFormatter> formatter) {
    impl_->formatter = std::move(formatter);
}

void Axis::setMajorTickCount(int count) {
    impl_->majorTickCount = count;
}

AxisPosition Axis::position() const {
    return impl_->position;
}

void Axis::render(LineRenderer& lineRenderer, TextRenderer& textRenderer,
                  const PlotArea& area, int canvasWidth, int canvasHeight) {
    if (!impl_->visible || !impl_->scaleMap) {
        return;
    }

    // Calculate ticks
    TickResult ticks = impl_->engine.calculate(
        impl_->scaleMap->dataMin(),
        impl_->scaleMap->dataMax(),
        impl_->majorTickCount
    );

    // Get plot area bounds in pixels
    float left = static_cast<float>(area.left());
    float right = static_cast<float>(area.right());
    float top = static_cast<float>(area.top());
    float bottom = static_cast<float>(area.bottom());

    // Pixel to NDC conversion lambdas
    auto pxToNdcX = [canvasWidth](float px) {
        return (px / static_cast<float>(canvasWidth)) * 2.0f - 1.0f;
    };
    auto pxToNdcY = [canvasHeight](float py) {
        return 1.0f - (py / static_cast<float>(canvasHeight)) * 2.0f;
    };

    // Extract color components
    float r = 0.0f, g = 0.0f, b = 0.0f, a = 1.0f;

    bool isHorizontal = (impl_->position == AxisPosition::Top ||
                         impl_->position == AxisPosition::Bottom);

    if (isHorizontal) {
        // Bottom or Top axis
        float axisY = (impl_->position == AxisPosition::Bottom) ? bottom : top;
        float tickDir = (impl_->position == AxisPosition::Bottom) ? 1.0f : -1.0f;

        // Axis line
        lineRenderer.addSegment(
            pxToNdcX(left), pxToNdcY(axisY),
            pxToNdcX(right), pxToNdcY(axisY),
            r, g, b, a, Impl::AXIS_LINE_WIDTH
        );

        // Major ticks and labels
        for (double tick : ticks.majorTicks) {
            float px = static_cast<float>(impl_->scaleMap->transform(tick));
            if (px < left || px > right) continue;

            // Tick mark
            lineRenderer.addSegment(
                pxToNdcX(px), pxToNdcY(axisY),
                pxToNdcX(px), pxToNdcY(axisY + tickDir * Impl::MAJOR_TICK_LENGTH),
                r, g, b, a, Impl::AXIS_LINE_WIDTH
            );

            // Label
            std::string label = impl_->formatter->format(tick);
            float labelY = axisY + tickDir * (Impl::MAJOR_TICK_LENGTH + Impl::LABEL_OFFSET);
            TextBaseline baseline = (impl_->position == AxisPosition::Bottom)
                                    ? TextBaseline::Top : TextBaseline::Bottom;
            textRenderer.drawText(label.c_str(), px, labelY, Impl::FONT_SIZE,
                                  Impl::LABEL_COLOR, TextAlign::Center, baseline);
        }

        // Minor ticks
        for (double tick : ticks.minorTicks) {
            float px = static_cast<float>(impl_->scaleMap->transform(tick));
            if (px < left || px > right) continue;

            lineRenderer.addSegment(
                pxToNdcX(px), pxToNdcY(axisY),
                pxToNdcX(px), pxToNdcY(axisY + tickDir * Impl::MINOR_TICK_LENGTH),
                r, g, b, a, Impl::AXIS_LINE_WIDTH
            );
        }
    } else {
        // Left or Right axis
        float axisX = (impl_->position == AxisPosition::Left) ? left : right;
        float tickDir = (impl_->position == AxisPosition::Left) ? -1.0f : 1.0f;

        // Axis line
        lineRenderer.addSegment(
            pxToNdcX(axisX), pxToNdcY(top),
            pxToNdcX(axisX), pxToNdcY(bottom),
            r, g, b, a, Impl::AXIS_LINE_WIDTH
        );

        // Major ticks and labels
        for (double tick : ticks.majorTicks) {
            float py = static_cast<float>(impl_->scaleMap->transform(tick));
            if (py < top || py > bottom) continue;

            // Tick mark
            lineRenderer.addSegment(
                pxToNdcX(axisX), pxToNdcY(py),
                pxToNdcX(axisX + tickDir * Impl::MAJOR_TICK_LENGTH), pxToNdcY(py),
                r, g, b, a, Impl::AXIS_LINE_WIDTH
            );

            // Label
            std::string label = impl_->formatter->format(tick);
            float labelX = axisX + tickDir * (Impl::MAJOR_TICK_LENGTH + Impl::LABEL_OFFSET);
            TextAlign align = (impl_->position == AxisPosition::Left)
                              ? TextAlign::Right : TextAlign::Left;
            textRenderer.drawText(label.c_str(), labelX, py, Impl::FONT_SIZE,
                                  Impl::LABEL_COLOR, align, TextBaseline::Middle);
        }

        // Minor ticks
        for (double tick : ticks.minorTicks) {
            float py = static_cast<float>(impl_->scaleMap->transform(tick));
            if (py < top || py > bottom) continue;

            lineRenderer.addSegment(
                pxToNdcX(axisX), pxToNdcY(py),
                pxToNdcX(axisX + tickDir * Impl::MINOR_TICK_LENGTH), pxToNdcY(py),
                r, g, b, a, Impl::AXIS_LINE_WIDTH
            );
        }
    }
}

}  // namespace splot
```

**Step 2: Update CMakeLists.txt**

Add `src/axis.cpp` to SPLOT_SOURCES.

**Step 3: Build**

```bash
cd build && cmake .. && cmake --build . -j$(nproc)
```

**Step 4: Commit**

```bash
git add src/axis.cpp CMakeLists.txt
git commit -m "Implement Axis rendering"
```

---

## Task 10: Update splot.h Header

**Files:**
- Modify: `include/splot/splot.h`

**Step 1: Add new headers to umbrella header**

```cpp
// Add these includes:
#include "splot/axis.h"
#include "splot/scale_engine.h"
#include "splot/text_renderer.h"
#include "splot/tick_label_formatter.h"
```

**Step 2: Commit**

```bash
git add include/splot/splot.h
git commit -m "Add axis headers to splot.h umbrella header"
```

---

## Task 11: Example 07_axes.cpp

**Files:**
- Create: `examples/07_axes.cpp`
- Modify: `examples/CMakeLists.txt`

**Step 1: Create example**

Create `examples/07_axes.cpp`:

```cpp
/**
 * @file 07_axes.cpp
 * @brief Axis rendering example - Milestone M2.3
 *
 * Demonstrates:
 * - Left and bottom axes with tick marks and labels
 * - "Nice numbers" tick calculation
 * - Numeric label formatting
 *
 * Controls:
 * - Escape: Quit
 */

#define SOKOL_IMPL
#include "sokol_app.h"
#include "sokol_gfx.h"
#include "sokol_glue.h"
#include "sokol_log.h"

#include "splot/axis.h"
#include "splot/line_renderer.h"
#include "splot/plot_area.h"
#include "splot/renderer.h"
#include "splot/text_renderer.h"

#include <cmath>
#include <cstdio>

namespace {

splot::Renderer renderer;
splot::LineRenderer line_renderer;
splot::TextRenderer text_renderer;
splot::PlotArea plot_area;

std::unique_ptr<splot::Axis> left_axis;
std::unique_ptr<splot::Axis> bottom_axis;

int g_width = 800;
int g_height = 600;

// Pixel to NDC conversions
float pxToNdcX(float px) {
    return (px / static_cast<float>(g_width)) * 2.0f - 1.0f;
}

float pxToNdcY(float py) {
    return 1.0f - (py / static_cast<float>(g_height)) * 2.0f;
}

}  // namespace

static void init() {
    sg_desc desc = {};
    desc.environment = sglue_environment();
    desc.logger.func = slog_func;
    sg_setup(&desc);

    renderer.init();
    line_renderer.init();
    text_renderer.init();

    // Setup plot area with margins
    plot_area.setCanvasSize(800, 600);
    plot_area.setMargins(60, 40, 20, 20);  // left, bottom, right, top

    // Set data range
    plot_area.xScaleMap().setDataRange(0.0, 10.0);
    plot_area.yScaleMap().setDataRange(-1.5, 1.5);

    // Create axes
    left_axis = std::make_unique<splot::Axis>(
        splot::AxisPosition::Left, &plot_area.yScaleMap());
    bottom_axis = std::make_unique<splot::Axis>(
        splot::AxisPosition::Bottom, &plot_area.xScaleMap());

    printf("\n=== Axis Rendering Demo (M2.3) ===\n");
    printf("Displaying sine wave with left and bottom axes\n");
    printf("\nControls:\n");
    printf("  Escape: Quit\n\n");
}

static void frame() {
    g_width = sapp_width();
    g_height = sapp_height();

    // Update plot area on resize
    plot_area.setCanvasSize(g_width, g_height);

    renderer.setClearColor(splot::Color::white());
    renderer.beginFrame();

    line_renderer.beginBatch();

    // Render axes
    left_axis->render(line_renderer, text_renderer, plot_area, g_width, g_height);
    bottom_axis->render(line_renderer, text_renderer, plot_area, g_width, g_height);

    // Draw sine curve
    constexpr int NUM_POINTS = 500;
    for (int i = 0; i < NUM_POINTS - 1; ++i) {
        double x0 = static_cast<double>(i) / static_cast<double>(NUM_POINTS - 1) * 10.0;
        double x1 = static_cast<double>(i + 1) / static_cast<double>(NUM_POINTS - 1) * 10.0;
        double y0 = std::sin(x0);
        double y1 = std::sin(x1);

        float px0 = static_cast<float>(plot_area.dataToPixelX(x0));
        float py0 = static_cast<float>(plot_area.dataToPixelY(y0));
        float px1 = static_cast<float>(plot_area.dataToPixelX(x1));
        float py1 = static_cast<float>(plot_area.dataToPixelY(y1));

        line_renderer.addSegment(
            pxToNdcX(px0), pxToNdcY(py0),
            pxToNdcX(px1), pxToNdcY(py1),
            1.0f, 0.5f, 0.0f, 1.0f,  // orange
            2.0f
        );
    }

    line_renderer.draw(g_width, g_height);
    text_renderer.flush(g_width, g_height);

    renderer.endFrame();
}

static void event(const sapp_event* e) {
    if (e->type == SAPP_EVENTTYPE_KEY_DOWN && e->key_code == SAPP_KEYCODE_ESCAPE) {
        sapp_quit();
    }
}

static void cleanup() {
    left_axis.reset();
    bottom_axis.reset();
    text_renderer.shutdown();
    line_renderer.shutdown();
    renderer.shutdown();
    sg_shutdown();
}

sapp_desc sokol_main(int /*argc*/, char* /*argv*/[]) {
    sapp_desc desc = {};
    desc.init_cb = init;
    desc.frame_cb = frame;
    desc.cleanup_cb = cleanup;
    desc.event_cb = event;
    desc.width = 800;
    desc.height = 600;
    desc.window_title = "Splot - Axis Demo (M2.3)";
    desc.high_dpi = true;
    desc.logger.func = slog_func;
    return desc;
}
```

**Step 2: Update examples/CMakeLists.txt**

Add example to build.

**Step 3: Build and run**

```bash
cd build && cmake .. && cmake --build . -j$(nproc) && ./examples/07_axes
```

Expected: White window with sine wave, left axis (-1.5 to 1.5), bottom axis (0 to 10)

**Step 4: Commit**

```bash
git add examples/07_axes.cpp examples/CMakeLists.txt
git commit -m "Add 07_axes example demonstrating axis rendering"
```

---

## Task 12: WASM Build and Verification

**Files:**
- None new

**Step 1: Build WASM**

```bash
mkdir -p build-wasm && cd build-wasm
emcmake cmake .. -DCMAKE_BUILD_TYPE=Release
cmake --build . -j$(nproc)
```

**Step 2: Start server and take screenshot**

```bash
# Terminal 1
cd build-wasm/examples && python3 -m http.server 8080

# Terminal 2
node scripts/screenshot.js http://localhost:8080/07_axes.html /tmp/07_axes_wasm.png
```

**Step 3: Verify screenshot**

Check `/tmp/07_axes_wasm.png` shows:
- White background
- Sine wave in orange
- Left axis with tick marks and numeric labels
- Bottom axis with tick marks and numeric labels

**Step 4: Commit (if fixes needed)**

---

## Task 13: Documentation

**Files:**
- Create: `docs/axes.md`
- Modify: `IMPLEMENTATION_PLAN.md`

**Step 1: Create axes.md**

```markdown
# Axis System

The Splot axis system renders tick marks and labels for plot axes.

## Components

### ScaleEngine

Calculates "nice" tick positions using Paul Heckbert's algorithm.

```cpp
splot::ScaleEngine engine;
auto ticks = engine.calculate(0.0, 100.0, 5);
// ticks.majorTicks: [0, 20, 40, 60, 80, 100]
// ticks.minorTicks: [4, 8, 12, ...]
```

### TickLabelFormatter

Abstract base for formatting tick values. Default `NumericFormatter` handles:
- Integers: `10`, `100`
- Decimals: `0.5`, `1.25`
- Scientific notation: `1.2e+6`

Custom formatters can be created by subclassing `TickLabelFormatter`.

### TextRenderer

GPU text rendering using sokol_fontstash with embedded Roboto font.

```cpp
splot::TextRenderer text;
text.init();
text.drawText("Hello", 100, 100, 14.0f, 0x000000FF);
text.flush(800, 600);
```

### Axis

Combines engine, formatter, and renderers to draw complete axis.

```cpp
splot::Axis axis(splot::AxisPosition::Left, &scaleMap);
axis.render(lineRenderer, textRenderer, plotArea, width, height);
```

## Axis Positions

- `Left`: Vertical axis on left side, labels to the left
- `Right`: Vertical axis on right side, labels to the right
- `Bottom`: Horizontal axis on bottom, labels below
- `Top`: Horizontal axis on top, labels above

## Example

See `examples/07_axes.cpp` for complete usage.
```

**Step 2: Update IMPLEMENTATION_PLAN.md**

Mark M2.3 tasks as complete, update status.

**Step 3: Commit**

```bash
git add docs/axes.md IMPLEMENTATION_PLAN.md
git commit -m "Add axis system documentation"
```

---

## Task 14: Run All Tests

**Step 1: Run full test suite**

```bash
cd build && ctest --output-on-failure
```

Expected: All tests pass

**Step 2: Run benchmarks (optional)**

```bash
./benchmarks/bench_all
```

---

## Summary

| Task | Description | Files |
|------|-------------|-------|
| 1 | Add stb_truetype | `external/stb/stb_truetype.h` |
| 2 | Add embedded font | `src/fonts/roboto_regular.*` |
| 3 | ScaleEngine tests | `tests/test_scale_engine.cpp` |
| 4 | ScaleEngine impl | `src/scale_engine.cpp` |
| 5 | TickLabelFormatter | `include/splot/tick_label_formatter.h`, `src/` |
| 6 | TextRenderer interface | `include/splot/text_renderer.h` |
| 7 | TextRenderer impl | `src/text_renderer.cpp` |
| 8 | Axis interface | `include/splot/axis.h` |
| 9 | Axis impl | `src/axis.cpp` |
| 10 | Update splot.h | `include/splot/splot.h` |
| 11 | Example 07_axes | `examples/07_axes.cpp` |
| 12 | WASM verification | - |
| 13 | Documentation | `docs/axes.md` |
| 14 | Run all tests | - |
