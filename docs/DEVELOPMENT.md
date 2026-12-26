# Development Guide

## Getting Started

### Prerequisites

#### Hardware Requirements
- **ESP32-C5 Development Board** (Seeed Studio variant recommended)
- **UTD0423 Level Shifter** for K-Line to UART conversion
- **J1962 Diagnostic Connector** for vehicle interface
- **Raspberry Pi 4** with touch screen (for dashboard UI)
- Automotive-grade power supply and protection circuitry

#### Software Requirements
- **ESP-IDF** (Espressif IoT Development Framework) v5.0+
- **Python 3.8+** for build scripts and ESP device flashing
- **Serial terminal utility** (e.g., `screen`, `minicom`, or Python pyserial)

### Platform Setup

#### Installing ESP-IDF
```bash
# Install ESP-IDF to ~/.espressif directory
mkdir -p ~/esp
cd ~/esp

# Get ESP-IDF (v5.0 or later)
git clone -b v5.0 --recursive https://github.com/espressif/esp-idf.git
cd ~/esp/esp-idf

# Install ESP-IDF installation script
./install.sh esp32c5

# Export ESP-IDF environment variables
. $(pwd)/export.sh
```

#### Build Tools
- ESP32-C5 requires specific toolchain versions
- Use `idf.py` command for building and flashing

## Project Structure Overview

```
hisun-dashboard/
├── firmware/                 # ESP-IDF project
│   ├── main/                # Main application entry point
│   ├── components/          # Component libraries
│   └── CMakeLists.txt      # Project configuration
├── hardware/               # Hardware specifications and pinouts
│   ├── schematic/          # Circuit design files
│   └── pcb/                # PCB design files
├── docs/                 # Documentation files
│   ├── PROJECT_STRUCTURE.md  # Project overview with architecture 
│   └── HARDWARE.md         # Hardware interface details
├── config/                # Configuration files
│   └── parameters.json    # Dashboard parameter definitions
├── scripts/              # Build andFlash scripts
│   ├── build.sh            # Main build script
│   └── flash.sh            # Flashing script
└── tests/               # Test directories
    ├── firmware_tests/   # Firmware validation tests
    └── integration_tests/# System testing
```

## Building the Project

### Using the Build Script
The build script simplifies compilation and flashing operations:

```bash
# Make scripts executable (first time only)
chmod +x ./scripts/*.sh

# Build project
./scripts/build.sh [debug|release]
```

This will:
1. Configure ESP-IDF project
2. Build all components and libraries
3. Generate binary images with checksums

### Manual Build Steps

#### Basic Build
```bash
cd firmware

# Create build directory
mkdir -p build

# Configure using initial SDK configuration
idf.py -C . -B build -DIDF_TARGET=esp32c5 build

# Or use the interactive menuconfig for advanced configuration
idf.py -C . -B build menuconfig

# Build project
idf.py -C . -B build build

# Generate binary images
idf.py -C . -B build elf
```

## Testing and Validation

### Serial Monitor
Connect to ESP32-C5 after flashing:

```bash
# Use the monitor script (lists available ports)
./scripts/monitor.sh

# Or use raw Python serial (if pyserial installed)
python3 -c "import serial; s=serial.Serial('/dev/ttyUSB0', 10400, timeout=1); print(s.read(1024))"
```

### Expected ECU Communication (Testing Phase)

The MT-05 uses ISO 14230 (K-Line) protocol at **10,400 baud**:

#### K-Line Initialization Sequence
- Low period (25ms) to send 5-baud header (Start Of Message naming convention)
- High period (25ms) to receive sync byte
- Then standard communication at 10,400 baud

#### Commands and responses depend on ECU firmware behavior
- Some ECUs may not support specific service numbers (e.g., 0x21 for ReadData)
- Use the exact OBD-II protocol standard

## Code Examples

### K-Line Command Transmission Example
```c
#include "kline_handler.h"

/* Example command packet structure for standard OBD-II */
const uint8_t pid_rpm[] = {0x81, 0x11, 0xF1, 0x21, 0x01};
```

### Parameter Scaling Functions
```c
/* RPM raw value conversion: (raw * 256) / 4 */
uint16_t rpm_raw = (response[2] << 8) | response[3];
float rpm = (rpm_raw * 256.0f) / 4.0f;

/* Coolant temperature formula: (raw / 57.57) - 40 */
float temp = (raw / 57.57f) - 40.0f;
```

## Troubleshooting

### Common Build Issues

#### ESP-IDF Environment Not Set
```bash
# Error: "ESP-IDF environment not set"
# Solution: Run the export script first
. $HOME/esp/esp-idf/export.sh
```

#### Unsupported Target
```bash
# Error: "Unsupported target"
# Solution: Set default target for this project
idf.py set-target esp32c5
```

#### Permission Issues on Serial Port
```bash
# Error: "Permission denied" on serial port
# Solution: Add user to dialout/udev group
sudo usermod -a -G dialout $USER
# Logout and login again for changes to take effect
```

### Hardware Debugging Tips

- **Check power supply**: Ensure 3.3V pins are stable under load
- **Inspect solder joints**: Look for cold solder joints on high-current connections
- **Verify cable lengths**: Keep K-Line and power wires short to minimize signal degradation
- **Oscilloscope captures**: Use oscilloscope to verify K-Line waveform timing

## Project Status Indicators

### Development Stage Definitions

- **Phase 1 (Basic Communication)**: Initial UART connection, command transmission
- **Phase 2 (Parameters)**: Standard OBD-II PID reading and scaling
- **Phase 3 (Custom PIDs)**: MT-05 specific extended parameters
- **Phase 4 (Integration)**: Dashboard UI and data visualization

## Resources and References

For detailed API documentation and low-level hardware interfacing details, refer to:
- [ESP-IDF Programming Guide](https://docs.espressif.com/projects/esp-idf/en/latest/)
- [ISO 14230 Standard (K-Line)](https://www.iso.org/standard/39846.html)
- [SAE J1979 OBD-II Standard](https://www.sae.org/standards/show/j1979)
- [Delphi MT-05 Service Manual](http://www.store.moparpartsgiant.com/media/pdf/2019-5-3-6-4-27-36.pdf)