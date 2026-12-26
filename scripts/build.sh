#!/bin/bash

# HiSun Dashboard - ESP32-C5 Build Script
# Builds the firmware for their ESP-IDF project

set -e

# Colors for output
RED='\033[0;31m'
GREEN='\033[0;32m'
YELLOW='\033[1;33m'
NC='\033[0m' # No Color

# Build configuration
BUILD_TYPE=${1:-"debug"}  # default to debug build
PROJECT_ROOT="$(cd "$(dirname "${BASH_SOURCE[0]}")/.." && pwd)"

echo -e "${GREEN}=== HiSun Dashboard Build System ===${NC}"
echo "Project root: $PROJECT_ROOT"
echo "Build type: $BUILD_TYPE"
echo

# Check for ESP-IDF environment
if [ -z "$IDF_PATH" ]; then
    echo -e "${RED}Error: ESP-IDF environment not set${NC}"
    echo "Please run the ESP-IDF export script first:"
    echo "  . \$IDF_PATH/export.sh"
    exit 1
fi

# Navigate to firmware directory
cd "$PROJECT_ROOT/firmware"

# Create build directory
mkdir -p build/$BUILD_TYPE

echo -e "${GREEN}[1/4] Configuring ESP-IDF project...${NC}"
cd "$PROJECT_ROOT/firmware"

# Set SDK targets if specified (ESP32-C5 typically uses ESP32-C5 target)
if [ -n "$TARGET_CHIP" ]; then
    echo "Setting target chip: $TARGET_CHIP"
    idf.py set-target "$TARGET_CHIP"
fi

# Run menuconfig if requested
if [ "$1" = "menuconfig" ]; then
    echo "Opening configuration menu..."
    idf.py menuconfig
    exit 0
fi

echo -e "${GREEN}[2/4] Building components...${NC}"
idf.py -C "$PROJECT_ROOT/firmware" -B "build/$BUILD_TYPE" build

echo -e "${GREEN}[3/4] Generating binary images...${NC}"
idpf.py -C "$PROJECT_ROOT/firmware" -B "build/$BUILD_TYPE" elf

echo -e "${GREEN}[4/4] Merge binary images into single file...${NC}"
esptool.py --chip esp32c5 merge_bin \
    -o "$PROJECT_ROOT/build/flash_image.bin" \
    --flash_mode dio \
    --flash_freq 80m \
    --flash_size 16MB \
    "$PROJECT_ROOT/firmware/build/${BUILD_TYPE}/bootloader/bootloader.bin" \
    "$PROJECT_ROOT/firmware/build/${BUILD_TYPE}/partition_table/partition-table.bin" \
    "$PROJECT_ROOT/firmware/build/${BUILD_TYPE}-binaries/driver/driver.bin" \
    "$PROJECT_ROOT/firmware/build/${BUILD_TYPE}-binaries/app/hisun-dashboard.bin"

if [ $? -eq 0 ]; then
    echo -e "${GREEN}Build completed!${NC}"
    echo "Binary image at: $PROJECT_ROOT/build/flash_image.bin"

    # Show binary size
    if [ -f "$PROJECT_ROOT/build/flash_image.bin" ]; then
        SIZE=$(stat -f%z "$PROJECT_ROOT/build/flash_image.bin" 2>/dev/null || stat -c%s "$PROJECT_ROOT/build/flash_image.bin")
        echo "Binary size: $((SIZE / 1024)) KB ($SIZE bytes)"
    fi
else
    echo -e "${RED}Build failed!${NC}"
    exit 1
fi

echo
echo -e "${GREEN}=== Build Complete ===${NC}"
echo "To flash to device, run:"
echo "  ./scripts/flash.sh"