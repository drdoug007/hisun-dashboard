#!/bin/bash

# HiSun Dashboard - Monitor Script
# Monitors ESP32-C5 output via serial connection

set -e

# Colors for output
RED='\033[0;31m'
GREEN='\033[0;32m'
YELLOW='\033[1;33m'
NC='\033[0m' # No Color

# Monitor configuration
PROJECT_ROOT="$(cd "$(dirname "${BASH_SOURCE[0]}")/.." && pwd)"

echo -e "${GREEN}=== HiSun Dashboard Monitor ===${NC}"
echo "Project root: $PROJECT_ROOT"
echo

# Find serial port
if [ -z "$MONITOR_PORT" ]; then
    if [[ "$OSTYPE" == "darwin"* ]]; then
        # macOS
        MONITOR_PORT=$(ls /dev/cu.usb* 2>/dev/null | head -n1)
    else
        # Linux/Windows
        MONITOR_PORT=$(ls /dev/ttyUSB* 2>/dev/null || ls /dev/ttyACD* 2>/dev/null | head -n1)
    fi
fi

if [ -z "$MONITOR_PORT" ]; then
    echo -e "${RED}Error: No serial port found${NC}"
    echo "Please connect ESP32-C5 and specify port:"
    echo "  ./scripts/monitor.sh /dev/ttyUSB0"
    exit 1
fi

echo "Using port: $MONITOR_PORT"
echo "Starting... (press Ctrl+C to exit)"
echo

# Use Python pyserial script if available, otherwise use minicom/picocom
if command -v python3 &> /dev/null; then
    # Try to use a simple Python monitor if pyserial is available
    python3 -c "
import serial
import sys
import time

try:
    with serial.Serial('$MONITOR_PORT', 10400, timeout=1) as ser:
        print('Connected to $MONITOR_PORT at 10400 baud')
        print('Monitoring ESP32-C5 output... (press Ctrl+C to exit)')
        print()

        while True:
            if ser.in_waiting > 0:
                data = ser.read(ser.in_waiting)
                try:
                    text = data.decode('utf-8', errors='replace')
                    print(text, end='')
                except Exception:
                    pass
            time.sleep(0.1)
except KeyboardInterrupt:
    print('\nMonitoring stopped')
except Exception as e:
    print(f'Error: {e}')
" 2>/dev/null

    if [ $? -ne 0 ]; then
        echo -e "${YELLOW}Python serial monitor failed, trying minicom...${NC}"
        minicom -D "$MONITOR_PORT" -b 10400 || picocom -b 10400 "$MONITOR_PORT"
    fi
else
    echo -e "${RED}Python3 not found${NC}"
    echo "Install Python or use a serial terminal:"
    echo "  minicom -D $MONITOR_PORT -b 10400"
    echo "  picocom -b 10400 $MONITOR_PORT"
    exit 1
fi