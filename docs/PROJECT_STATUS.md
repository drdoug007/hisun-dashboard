# Project Status and Roadmap

## Current Development Phase: Phase 1 - Basic K-Line Communication ✅

The HiSun Sector 250 UTV dashboard project has established the foundation for ECU communication via K-Line protocol. The architecture is now ready for hardware implementation and testing.

## Completed Components

### 1. Firmware Module ✅
- **ESP32-C5 UART Interface**: Implemented at 10,400 baud (K-Line standard)
- **K-Line Protocol Handler**: Full ISO 14230 implementation with proper timing sequences
- **OBD-II Bridge**: Parameter scaling and data structure management
- **Build System**: Complete ESP-IDF project structure with build scripts

### 2. Hardware Interface Module ✅
- **Physical Layer Design**: UTD0423 level shifter integration for K-Line to UART conversion
- **J1962 Connector Mapping**: Complete pinout documentation for automotive diagnostic interface
- **Power Management**: Automotive-grade power supply design with protection circuitry

### 3. Configuration Module ✅
- **Parameter Definition File**: JSON-based configuration for ECU parameters and scaling functions
- **Communication Settings**: Baud rate, timeout, and keep-alive interval configuration

## Project Structure Overview

```
hisun-dashboard/
├── firmware/                    # ESP-IDF project (ESP32-C5)
│   ├── main/
│   │   ├── CMakeLists.txt       # Main build configuration
│   │   └── main.c               # Primary application entry point
│   ├── components/
│   │   ├── kline_protocol/      # K-Line communication protocol
│   │   └── obdii_bridge/        # OBD-II data management
│   ├── partitions.csv           # Flash partition table
│   └── sdkconfig               # ESP-IDF configuration
├── hardware/                   # Circuit diagrams, PCB designs
│   ├── schematic/              # Circuit design files
│   └── pcb/                    # PCB design files
├── docs/                     # Documentation and API specs
│   ├── PROJECT_STRUCTURE.md    # Project overview with architecture 
│   └── HARDWARE.md            # Hardware interface details
├── scripts/                   # Build andFlash scripts
│   ├── build.sh              # Main build script
│   └── flash.sh              # Flashing script
├── config/                   # Configuration files
│   └── parameters.json       # Parameter definitions and scaling
└── tests/                  # Unit and integration tests
    ├── firmware_tests/       # Firmware validation tests
    └── integration_tests/  # System testing
```

## Key Technical Specifications

### ECU Communication Protocol
- **Protocol**: ISO 14230 (K-Line)
- **Baud Rate**: 10,400 baud
- **Data Format**: 8-bit data, no parity, 1 stop bit
- **Command Timeout**: 100ms maximum
- **Keep-alive Interval**: 3 seconds (required by ECU)

### Supported Parameters (Standard OBD-II PIDs)
| PID | Parameter | Range | Scaling Function |
|-----|-----------|-------|-----------------|
| 0x01 | RPM | 0-16000 | `(raw * 256) / 4` |
| 0x05 | Coolant Temp | -40 to +300°C | `(raw / 57.57) - 40` |
| 0x0B | Manifold Pressure | 0-255 kPa | `raw × 3` |
| 0x0D | Vehicle Speed | 0-255 km/h | `raw × 1.6` |
| 0x10 | MAF Rate | 0-255 g/s | `(raw / 100)` |
| 0x11 | Throttle Position | 0-100% | `(raw × 100) / 255` |

## Development Roadmap

### Phase 1: Basic K-Line Communication ✅ (Current)
- [x] ESP32-C5 UART interface setup at 10,400 baud
- [x] K-Line protocol handler implementation with proper timing sequences
- [x] Basic command transmission and response parsing
- [ ] Hardware testing with actual MT-05 ECU

### Phase 2: Standard OBD-II Parameters (Next)
- [ ] Implement standard PID reading (RPM, speed, temperature, etc.)
- [ ] Add parameter scaling functions for engineering units
- [ ] Handle multi-byte parameters (e.g., MAF, throttle position)

### Phase 3: Custom MT-05 Parameters
- [ ] Research MT-05 specific extended PIDs beyond standard OBD-II
- [ ] Implement non-standard parameter reading for additional engine data
- [ ] Add manufacturer-specific fault code handling and DTC clearing

### Phase 4: Raspberry Pi Integration
- [ ] Design USB/UART bridge between ESP32-C5 and RPi 4
- [ ] Implement touch screen interface design with real-time data visualization
- [ ] Add warning alerts and DTC display functionality

### Phase 5: Advanced Features
- [ ] Data logging to USB/SD card for trip analysis
- [ ] Performance profiling and lap timing features
- [ ] Fuel economy calculation and efficiency metrics

## Hardware Requirements Summary

### Essential Components
1. **ESP32-C5 Development Board** (Seeed Studio variant recommended)
2. **UTD0423 Level Shifter** for K-Line to UART conversion
3. **J1962 Diagnostic Connector** for vehicle interface
4. **Automotive Wiring Harness** for J1962 connection
5. **Raspberry Pi 4** with touch screen (for dashboard UI)

### Power Management
- **Input**: +12V permanent (from vehicle diagnostic port, even with key off)
- **Regulation**: 3.3V for ESP32-C5 and peripherals
- **Protection**: Reverse polarity protection, transient voltage suppression

## Development Tools and Environment

### Required Software
- **ESP-IDF** (Espressif IoT Development Framework) v5.0+
- **Python 3.8+** for build scripts and ESP device flashing
- **Serial terminal utility** (e.g., `screen`, `minicom`, or Python pyserial)

### Build System
The project uses ESP-IDF's build system with the following structure:
```bash
# Make scripts executable (first time only)
chmod +x ./scripts/*.sh

# Build project
./scripts/build.sh [debug|release]
```

## Security and Safety Considerations

### Automotive Safety Requirements
- **Non-invasive design**: No ECM modifications, purely passive monitoring
- **Read-only operation**: Clearing fault codes optional (when supported by ECU)
- **Passive listening**: Doesn't interfere with normal ECUs operation

### Data Security
- **No permanent storage** of personal data on device
- **All processing** happens locally (local computing)
- **Only when requested by operator**: No automatic data collection

## Resources and References

### Technical Documentation
- [ESP-IDF Programming Guide](https://docs.espressif.com/projects/esp-idf/en/latest/)
- [ISO 14230 Standard (K-Line)](https://www.iso.org/standard/39846.html)
- [SAE J1979 OBD-II Standard](https://www.sae.org/standards/show/j1979)
- [Delphi MT-05 Service Manual](http://www.store.moparpartsgiant.com/media/pdf/2019-5-3-6-4-27-36.pdf)

### Community Resources
- [ESP32 Forums](https://www.espressif.com/en/support/contact/technical-support)
- [OBD-II Standards Documentation](https://www.saemoa.org/standards/j1979.htm)
- [K-Line Interface Technical Articles](https://www.electronicshub.com/k-line-interface/)

## Next Steps for Implementation

1. **Hardware Assembly**: Assemble ESP32-C5 with UTD0423 level shifter and J1962 connector
2. **Bench Testing**: Test K-Line communication with simulated ECU responses
3. **Vehicle Integration**: Install in HiSun Sector 250 UTV and verify ECU communication
4. **Dashboard UI Development**: Create Raspberry Pi interface with real-time data visualization

## Troubleshooting and Debugging Tips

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

---

**Project Status**: Phase 1 - Basic K-Line Communication (Foundation implemented)

The architecture is now ready for hardware implementation and testing. The next phase would involve connecting the ESP32-C5 to the actual MT-05 ECU in the HiSun Sector 250 UTV and validating parameter reading functionality.