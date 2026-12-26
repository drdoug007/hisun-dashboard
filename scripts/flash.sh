#!/bin/bash

# HiSun Dashboard - ESP32-C5 Flash Script
# Flashes the built firmware to ESP32-C5

set -e

# Colors for output
RED='\033[0;31m'
GREEN='\033[0;32m'
YELLOW='\033[1;33m'
NC='\033[0m' # No Color

# Flash configuration
PROJECT_ROOT="$(cd "$(dirname "${BASH_SOURCE[0]}")/.." && pwd)"
FLASH_IMAGE="$PROJECT_ROOT/build/flash_image.bin"

echo -e "${GREEN}=== HiSun Dashboard Flash Program ===${NC}"
echo "Project root: $PROJECT_ROOT"
echo

# Check for required tools
if ! command -v esptool.py &> /dev/null; then
    echo -e "${RED}Error: esptool.py not found${NC}"
    echo "Install with: pip install esptool"
    exit 1
fi

# Find serial port
if [ -z "$FLASH_PORT" ]; then
    if [[ "$OSTYPE" == "darwin"* ]]; then
        # macOS
        FLASH_PORT=$(ls /dev/cu.usb* 2>/dev/null | head -n1)
    else
        # Linux/Windows
        FLASH_PORT=$(ls /dev/ttyUSB* 2>/dev/null || ls /dev/ttyACD* 2>/dev/null | head -n1)
    fi
fi

if [ -z "$FLASH_PORT" ]; then
    echo -e "${RED}Error: No serial port found${NC}"
    echo "Please connect ESP32-C5 and specify port:"
    echo "  ./scripts/flash.sh /dev/ttyUSB0"
    exit 1
fi

echo "Using port: $FLASH_PORT"
echo "Binary image: $FLASH_IMAGE"
echo

# Check if binary image exists
if [ ! -f "$FLASH_IMAGE" ]; then
    echo -e "${RED}Error: Binary image not found${NC}"
    echo "Please build first:"
    echo "  ./scripts/build.sh"
    exit 1
fi

# List target devices
echo -e "${GREEN}[1/6] Target chips:${NC}"
esptool.py ---chip esp32c5 merge_bin --help 2>&1 | grep "Available Targets:" -A 20 || true

# Set default target if not specified
TARGET_CHIP=${TARGET_CHIP:-esp32c5}

echo -e "${GREEN}[2/6] Connecting to device...${NC}"
esptool.py --chip "$TARGET_CHIP" --port "$FLASH_PORT" chip_id

echo -e "${GREEN}[3/6] Erasing flash (this may take a moment)...${NC}"
esptool.py --chip "$TARGET_CHIP" --port "$FLASH_PORT" erase_flash

echo -e "${GREEN}[4/6] Flashing firmware${NC}"
esptool.py --chip "$TARGET_CHIP" --port "$FLASH_PORT" write_flash 0x0000 "$FLASH_IMAGE"

if [ $? -eq 0 ]; then
    echo -e "${GREEN}[5/6] Flash completed successfully!${NC}"

    # Show flash summary
    esptool.py --chip "$TARGET_CHIP" --port "$FLASH_PORT" flash_id

    echo -e "${GREEN}[6/6] Resetting device...${NC}"
    esptool.py --chip "$TARGET_CHIP" --port "$FLASH_PORT" soft_reset

    echo
    echo -e "${GREEN}=== Flash Complete ===${NC}"
    echo "Device booted with new firmware"
    echo "Use the monitor command to view output:"
    echo "  ./scripts/monitor.sh"
else
    echo -e "${RED}Flash failed!${NC}"
    exit 1
fi

echo
echo -e "${GREEN}=== Flash Complete ===${NC}"