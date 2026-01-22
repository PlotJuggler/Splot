#!/bin/bash
# Script to run the decimation identity visual test
# This test verifies that M4 decimation produces pixel-identical output to raw rendering

set -e

SCRIPT_DIR="$(cd "$(dirname "${BASH_SOURCE[0]}")" && pwd)"
BUILD_DIR="${SCRIPT_DIR}/../build"
TEST_DIR="${BUILD_DIR}/tests/visual"
DATA_DIR="${SCRIPT_DIR}/../tests/data/visual"

# Colors for output
RED='\033[0;31m'
GREEN='\033[0;32m'
YELLOW='\033[1;33m'
NC='\033[0m' # No Color

echo "=== Decimation Identity Visual Test ==="
echo

# Check if test executable exists
TEST_EXE="${TEST_DIR}/test_visual_decimation_identity"
if [ ! -f "${TEST_EXE}" ]; then
    echo -e "${RED}ERROR: Test executable not found: ${TEST_EXE}${NC}"
    echo "Please build the project first:"
    echo "  cd build && cmake --build . --target test_visual_decimation_identity"
    exit 1
fi

# Screenshot output directory
SCREENSHOT_DIR="/tmp/splot_decimation_test"
mkdir -p "${SCREENSHOT_DIR}"

RAW_PNG="${SCREENSHOT_DIR}/raw.png"
DECIMATION_PNG="${SCREENSHOT_DIR}/decimation.png"
DIFF_PNG="${SCREENSHOT_DIR}/diff.png"

# Step 1: Generate reference screenshot (RAW rendering)
echo -e "${YELLOW}Step 1: Generating reference screenshot (RAW rendering)...${NC}"
echo "Using scrot to capture window after 1 second..."
echo "PLEASE: Focus the test window when it appears!"
echo

# Run test in RAW mode (background)
TEST_MODE=raw "${TEST_EXE}" &
TEST_PID=$!

# Wait for window to appear and stabilize
sleep 2

# Capture screenshot using scrot (captures focused window)
if command -v scrot &> /dev/null; then
    scrot -u -d 1 "${RAW_PNG}"
    echo -e "${GREEN}✓ RAW screenshot saved: ${RAW_PNG}${NC}"
else
    echo -e "${RED}ERROR: scrot not installed. Install with: sudo apt install scrot${NC}"
    kill ${TEST_PID} 2>/dev/null || true
    exit 1
fi

# Wait for test to finish
wait ${TEST_PID} 2>/dev/null || true

echo

# Step 2: Generate decimation screenshot
echo -e "${YELLOW}Step 2: Generating decimation screenshot...${NC}"
echo "PLEASE: Focus the test window when it appears!"
echo

# Run test in DECIMATION mode (background)
TEST_MODE=decimation "${TEST_EXE}" &
TEST_PID=$!

# Wait for window to appear and stabilize
sleep 2

# Capture screenshot
scrot -u -d 1 "${DECIMATION_PNG}"
echo -e "${GREEN}✓ DECIMATION screenshot saved: ${DECIMATION_PNG}${NC}"

# Wait for test to finish
wait ${TEST_PID} 2>/dev/null || true

echo

# Step 3: Compare screenshots
echo -e "${YELLOW}Step 3: Comparing screenshots...${NC}"

if ! command -v compare &> /dev/null; then
    echo -e "${RED}ERROR: ImageMagick 'compare' not installed${NC}"
    echo "Install with: sudo apt install imagemagick"
    exit 1
fi

# Use ImageMagick compare for pixel-perfect comparison
# -metric AE counts absolute error (different pixels)
# Result is 0 if images are identical
DIFF_COUNT=$(compare -metric AE "${RAW_PNG}" "${DECIMATION_PNG}" "${DIFF_PNG}" 2>&1 || true)

echo "Different pixels: ${DIFF_COUNT}"
echo "Difference image: ${DIFF_PNG}"
echo

# Check result
if [ "${DIFF_COUNT}" = "0" ]; then
    echo -e "${GREEN}✓✓✓ TEST PASSED ✓✓✓${NC}"
    echo "RAW and DECIMATION renders are PIXEL-PERFECT IDENTICAL!"
    exit 0
else
    echo -e "${RED}✗✗✗ TEST FAILED ✗✗✗${NC}"
    echo "RAW and DECIMATION renders differ by ${DIFF_COUNT} pixels"
    echo
    echo "To visually inspect the difference:"
    echo "  display ${RAW_PNG} ${DECIMATION_PNG} ${DIFF_PNG}"
    echo
    echo "Screenshots saved in: ${SCREENSHOT_DIR}"
    exit 1
fi
