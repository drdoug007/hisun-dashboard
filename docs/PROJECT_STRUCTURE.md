# HiSun Sector 250 UTV Dashboard - Project Architecture

## Overview

This document outlines the complete architecture for the HiSun Sector 250 UTV dashboard system, designed around three main hardware components communicating over established protocols.

## Hardware Architecture Diagram

```
┌─────────────────────────────────────────────────────────────────────┐
│                        UTV Dashboard System                       │
├─────────────────────────────────────────────────────────────────────┤
│                                                                     │
│  ┌──────────┐    K-Line     ┌─────────────┐      USB/UART   ┌──────▼──────┐
│  │ Delphi  │◄────────────►│ ESP32-C5    │◄───────────────►│   Raspberry  │
│  │ MT-05   │  (10,400 baud) │  Bridge    │   (Serial Data)│   Pi 4       │
│  │  ECU    │                │  Controller │                  │  Dashboard   │
│  └──────────┘                └─────────────┘                  └──────────────┘
│       ▲                           │                               ▲
│       │                           ▼                               │
│  ┌────┴────┐                  ┌─────────────┐                     │
│  │ J1962  │                  │ Configuration│                     │
│  │Connector │◄───────────────►│   Storage   │─────────────────────┘
│  └─────────┘                  │   (NVS)    │
│                              └──────────────┘
│                                     ▲
│                                     │
│                            ┌──────────────┐
│                            │ Parameters   │
│                            │ Config File  │
│                            │ (JSON)      │
│                            └──────────────┘
└─────────────────────────────────────────────────────────────────────┘
```

## Component Modules

### 1. Firmware Module (ESP32-C5)

#### Directory Structure
```
firmware/
├── main/
│   ├── CMakeLists.txt          # Main build configuration
│   └── main.c                 # Primary application entry point
├── components/
│   ├── kline_protocol/         # K-Line communication protocol
│   │   ├── CMakeLists.txt
│   │   ├── include/
│   │   │   └── kline_handler.h # Public API header
│   │   └── include/
│   │       └── kline_handler.c # Protocol implementation
│   └── obdii_bridge/           # OBD-II data management
│       ├── CMakeLists.txt
│       └── include/
│           ├── obdii_bridge.h  # Bridge API header
│           └── obdii_bridge.c  # Bridge implementation
├── partitions.csv               # Flash partition table
└── sdkconfig                  # ESP-IDF configuration
```

#### Key Components

**K-Line Protocol Handler (`components/kline_protocol/`)**
- Implements ISO 14230 (K-Line) communication protocol
- Manages UART interface at 10,400 baud
- Handles packet framing and checksum calculation
- Provides Fast Init sequence for ECU wake-up

**OBD-II Bridge (`components/obdii_bridge/`)**
- Translates between ECU-specific parameters and standard OBD-II format
- Manages parameter scaling and unit conversion
- Provides data structures for dashboard display

### 2. Hardware Interface Module

#### Physical Layer Connections
```
ESP32-C5 to J1962 Connection:

TX (GPIO1) ──────► K-Line Transceiver ────► J1962 Pin 4 (K-Line)
RX (GPIO3) ◄────── K-Line Transceiver ◄─── J1962 Pin 5 (Diag)
GND         ──────► System Ground       ◄─── J1962 Pin 3 (GND)
+12V        ──────► Power Input          ◄─── J1962 Pin 1 (+12V)

Note: K-Line requires level shifting (UTD0423 or similar transceiver)
```

#### Power Management
- **Input**: +12V permanent (from vehicle diagnostic port)
- **Regulation**: 3.3V for ESP32-C5 and peripherals
- **Protection**: Reverse polarity protection, transient voltage suppression

### 3. Configuration Module

#### Parameter Definition File (`config/parameters.json`)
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
  "polling": {
    "interval_ms": 500,
    "commands": ["0x21", "0x3E"]
  }
}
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

## Protocol Specifications

### MT-05 Command Structure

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

## Development Roadmap

### Phase 1: Basic K-Line Communication ✅
- [x] ESP32-C5 UART interface setup
- [x] K-Line protocol handler implementation
- [x] Basic command transmission
- [ ] Testing with actual MT-05 ECU

### Phase 2: Standard OBD-II Parameters
- [ ] Implement standard PID reading (RPM, speed, temperature)
- [ ] Add scaling functions for engineering units

### Phase 3: Custom MT-05 Parameters
- [ ] Research MT-05 specific extended PIDs
- [ ] Implement non-standard parameter reading

### Phase 4: Dashboard Integration
- [ ] Design Raspberry Pi UI framework
- [ ] Implement real-time data visualization

### Phase 5: Advanced Features
- [ ] Data logging to USB/SD card

## Technical Specifications

### ECU Communication
| Parameter | Value |
|-----------|-------|
| Protocol | ISO 14230 (K-Line) |
| Baud Rate | 10,400 baud |
| Data Format | 5-bit hex |
| Command Timeout | 100ms |
| Keep-alive Interval | 3 seconds |

### Supported Parameters (Typical OBD-II)
| PID | Parameter | Range | Scaling |
|-----|-----------|-------|---------|
| 0x01 | RPM | 0-16000 | raw / 4 |
| 0x05 | Coolant Temp | -40 to +300°C | (raw / 57.57) - 40 |
| 0x0B | Manifold Pressure | 0-255 kPa | raw × 3 |
| 0x0D | Vehicle Speed | 0-255 km/h | raw × 1.6 |
| 0x10 | MAF Rate | 0-255 g/s | raw / 100 |
| 0x11 | Throttle Position | 0-100% | raw × 100 / 255 |

## Security and Safety Considerations

### Automotive Safety Requirements
- Non-invasive design (no ECM modifications)
- Read-only operation (clearing fault codes optional)
- Passive listening (doesn't interfere with ECUs)

### Data Security
- No permanent storage of personal data
- All processing on device (local computing)

---

**Project Status**: Phase 1 - Basic K-Line Communication (Foundation implemented)