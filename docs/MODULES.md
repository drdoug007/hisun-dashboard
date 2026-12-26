# Module Architecture Reference

This document provides a detailed overview of all modules in the HiSun Sector 250 UTV dashboard system.

## Core Modules Overview

### 1. K-Line Protocol Handler (`components/kline_protocol/`)

**Purpose**: Implements ISO 14230 (K-Line) communication protocol for ECU interface.

**Key Files**:
- `include/kline_handler.h`: Public API header defining protocol functions
- `include/kline_handler.c`: Protocol implementation with timing-critical sequences

**Supported Operations**:
- **Initialization**: Fast Init sequence (25ms low, 25ms high periods)
- **Data Transmission**: Send/receive commands via UART at 10,400 baud
- **Checksum Calculation**: 8-bit sum of bytes for error detection

**API Functions**:
```c
esp_err_t kline_init(int uart_num, int tx_pin, int rx_pin);
esp_err_t kline_send(int uart_num, const uint8_t *data, size_t length);
esp_err_t kline_receive(int uart_num, uint8_t *buffer, size_t max_len, uint32_t timeout_ms);
uint8_t kline_checksum(const uint8_t *data, size_t length);
esp_err_t kline_fast_init(int uart_num);
```

### 2. OBD-II Bridge (`components/obdii_bridge/`)

**Purpose**: Translates between ECU-specific parameters and standard OBD-II format.

**Key Files**:
- `include/obdii_bridge.h`: Public API header defining bridge structures
- `include/obdii_bridge.c`: Bridge implementation with parameter scaling

**Data Structures**:
```c
typedef struct {
    uint8_t pid;           /* Parameter ID */
    const char *name;       /* Human readable name */
    uint8_t byte_offset;   /* Byte position in response */
    uint8_t num_bytes;     /* Number of bytes (1-2) */
    float (*scale_func)(uint16_t raw);  /* Scaling function */
} obdii_param_t;

typedef struct {
    float rpm;              /* Engine RPM */
    float coolant_temp;     /* Coolant temperature (°C) */
    float throttle_pos;     /* Throttle position (%) */
    float vehicle_speed;    /* Vehicle speed (km/h) */
    float manifold_press;   /* Manifold pressure (kPa) */
    float fuel_level;       /* Fuel level (%) */
    float odometer;         /* Odometer (km) */
} obdii_data_t;
```

**API Functions**:
```c
esp_err_t obdii_bridge_init(void);
esp_err_t obdii_read_all(obdii_data_t *data);
void obdii_start_task(void);
```

### 3. Configuration Module (`config/`)

**Purpose**: Defines parameter mappings and scaling functions in JSON format.

**Configuration File Structure**:
```json
{
  "parameters": [
    {
      "pid": "0x01",
      "name": "RPM",
      "bytes": 2,
      "offset": 2,
      "scale": "(raw * 256) / 4",
      "unit": "rpm"
    },
    {
      "pid": "0x05",
      "name": "Coolant Temp",
      "bytes": 1,
      "offset": 3,
      "scale": "(raw / 57.57) - 40",
      "unit": "celsius"
    }
  ],
  "communication": {
    "baud_rate": 10400,
    "timeout_ms": 100,
    "keepalive_interval_ms": 3000
  }
}
```

## Hardware Abstraction Layers

### UART Interface Layer
- **Baud Rate**: 10,400 baud (K-Line standard)
- **Data Format**: 8-bit data, no parity, 1 stop bit
- **Flow Control**: Hardware flow control disabled

### GPIO Pin Configuration
```c
/* ESP32-C5 UART pin mapping */
#define TX_PIN  1   /* GPIO1 - Data output to ECU */
#define RX_PIN  2   /* GPIO2 - Data input from ECU */

/* UTD0423 Level Shifter connections:
 * IN+  ───► ESP32-C5 TX (GPIO1)
 * OUT-  ◄─── ESP32-C5 RX (GPIO2)
 */
```

## Data Flow Architecture

### Communication Sequence Diagram

```
┌──────────┐        ┌─────────────┐        ┌──────────────┐
│   ECU    │        │  ESP32-C5   │        │ Raspberry Pi │
└──────┬───┘        └──────┬──────┘        └───────┬──────┘
       │                   │                      │
       │   K-Line Request   │                      │
       │◄──────────────────│                      │
       │                   │                      │
       │   K-Line Response  │                      │
       │──────────────────►│                      │
       │                   │                      │
       │   Process Data     │                      │
       │   (RPM, Temp, etc) │                      │
       │                   │                      │
       │                   │   USB/Serial Data    │
       │                   │─────────────────────►│
       │                   │                      │
       │                   │   Display Output     │
       │                   │◄─────────────────────│
       │                   │                      │
```

### Data Processing Pipeline

1. **Request Phase**: ESP32-C5 sends command to ECU
2. **Response Phase**: ECU returns raw parameter data
3. **Scaling Phase**: ESP32-C5 converts raw values to engineering units
4. **Transmission Phase**: Scaled data sent to Raspberry Pi via USB/UART
5. **Display Phase**: RPi processes data for dashboard UI

## Configuration Files and Parameters

### MT-05 ECU Command Structure

#### Command Packet Format
```
Byte 0: Function ID (0x81 for header, 0x21 for service)
Byte 1: Target address (0x11 for ECU)
Byte 2: Source address (0xF1 for tester)
Byte 3: Command code (0x21 = ReadData)
Byte 4: Sub-function (0x01 = RPM, 0x05 = Coolant temp, etc.)
Byte 5: Checksum (8-bit sum of bytes 0-4)
```

#### Example Read Commands
```c
/* Read RPM */
const uint8_t pid_rpm[] = {0x81, 0x11, 0xF1, 0x21, 0x01};

/* Read Coolant Temperature */
const uint8_t pid_coolant[] = {0x81, 0x11, 0xF1, 0x21, 0x05};

/* Read Vehicle Speed */
const uint8_t pid_speed[] = {0x81, 0x11, 0xF1, 0x21, 0x0D};
```

### Response Packet Format

#### Standard OBD-II Response
```
Byte 0: PID response (0x81 + 0x20 = 0xA1)
Byte 1: Data count (number of data bytes following)
Byte 2-N: Parameter data
Byte N+1: Checksum
```

## Build and Configuration System

### CMakeLists.txt Structure
The project uses ESP-IDF's build system with the following structure:

```cmake
# Top-level CMakeLists.txt
set(CMAKE_C_STANDARD 9)

include($ENV{IDF_PATH}/tools/cmake/project.cmake)
project(hisun-dashboard)
```

### Component CMakeLists.txt
Each component has its own CMakeLists.txt defining source files and dependencies:

```cmake
idf_component_register(
    SRCS "main.c"
    INCLUDE_DIRS "."
    REQUIRES kline_protocol obdii_bridge
)
```

## Development Workflow

### Building the Project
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

### Flashing the Firmware
```bash
# Flash ESP32-C5 (port detection via ls /dev/cu.usb*)
./scripts/flash.sh

# Or use raw esptool.py commands:
esptool.py --chip esp32c5 merge_bin -o flash_image.bin \
    firmware/build/debug/merge/binaries/bootloader.bin \
    firmware/build/debug/merge/binaries/partition-table.bin \
    firmware/build/debug/merge/binaries/driver/driver.bin \
    firmware/build/debug/merge/binaries/app/hisun-dashboard.bin
```

## Troubleshooting and Debugging

### Common Issues and Solutions

#### ESP32-C5 Not Booting
- **Check**: Power supply stability (3.3V under load)
- **Check**: Reset line state during flashing
- **Solution**: Ensure proper voltage regulation and decoupling capacitors

#### K-Line Communication Errors
- **Check**: Level shifting with UTD0423 transceiver
- **Check**: Cable length and signal integrity (keep wires short)
- **Solution**: Verify proper K-Line timing sequences

#### Firmware Crashes During ECU Communication
- **Check**: Command timeout handling (100ms max)
- **Check**: Keep-alive maintenance (3 second interval required)
- **Solution**: Implement proper error handling and ECU initialization verification

### Test Point Recommendations for Hardware Debugging
- **TP1**: ESP32-C5 3.3V Power Rail (check regulation stability)
- **TP2**: K-Line Signal (verify communication timing and signal integrity)
- **TP3**: GND (ground reference for oscilloscope measurements)

## Resources and References

For detailed API documentation and low-level hardware interfacing details, refer to:
- [ESP-IDF Programming Guide](https://docs.espressif.com/projects/esp-idf/en/latest/)
- [ISO 14230 Standard (K-Line)](https://www.iso.org/standard/39846.html)
- [SAE J1979 OBD-II Standard](https://www.sae.org/standards/show/j1979)
- [Delphi MT-05 Service Manual](http://www.store.moparpartsgiant.com/media/pdf/2019-5-3-6-4-27-36.pdf)