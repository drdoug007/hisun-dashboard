# HiSun Sector 250 UTV Dashboard

A custom dashboard system for the HiSun Sector 250 UTV using ESP32-C5 and Raspberry Pi.

## Hardware Requirements

- **ECU**: Delphi MT-05 (K-Line protocol, 10,400 baud)
- **Microcontroller**: ESP32-C5 (for ECU communication)
- **Display Unit**: Raspberry Pi 4 with touch screen

## Architecture Overview

```
┌─────────────┐      K-Line       ┌─────────────┐      USB/UART    ┌──────────────┐
│  Delphi     │◄─────────────────►│   ESP32-C5  │◄────────────────►│ Raspberry Pi │
│   MT-05     │                   │  (Bridge)   │                  │  Dashboard   │
└─────────────┘                   └─────────────┘                  └──────────────┘
```

## Project Structure

```
hisun-dashboard/
├── firmware/           # ESP32-C5 code (ESP-IDF)
│   ├── main/
│   ├── components/
│   └── CMakeLists.txt
├── hardware/          # Circuit diagrams, PCB designs
│   ├── schematic/
│   └── pcb/
├── docs/            # Documentation and API specs
│   ├── PROTOCOL.md    # K-Line communication protocol details
│   └── API/           # Interface specifications
├── scripts/         # Build and flash utilities
│   ├── build.sh      # Main build script
│   └── flash.sh      # Flashing script
├── config/         # Configuration files
│   └── parameters.json  # Parameter definitions and scaling
└── tests/          # Unit and integration tests
    ├── firmware_tests/  # Firmware validation tests
    └── integration_tests/# System testing
```

## Key Technical Details (from ECU Hacker documentation)

### MT-05 Communication Protocol
- **Physical Layer**: K-Line (ISO 14230)
- **Baud Rate**: 10,400 baud
- **Addressing**: ECU physical address `11`, tester address `F1`
- **Functional Address**: `33` (Engine Controllers)

### Available Commands
- Service `0x21`: Read Data (with subfunction bytes)
- Service `0x81`: Start Communication
- Service `0x3E`: Keep-Alive (required every 5 seconds)

### Pin Configuration
```
J1962 Connector:
Pin 4 - Ground (GND)
Pin 5 - Diag (Diagnostic Mode Enable, pull to GND)
Pin 16 - +12V (Permanent power, even with key off)

MT-05 Connector:
J1-16 - Diagnostic switch (pull to GND to enable)
```

## Development Roadmap

### Phase 1: ECU Communication (Current Focus)
- [x] ESP32-C5 K-Line interface implementation
- [ ] Basic parameter reading (RPM, coolant temp, etc.)
- [ ] Keep-alive maintenance

### Phase 2: Data Processing
- [ ] Parameter scaling and unit conversion
- [ ] Fault code handling and display

### Phase 3: Raspberry Pi Integration
- [ ] USB/UART bridge between ESP32-C5 and RPi
- [ ] Touch screen interface design

### Phase 4: BLE Dashboard (iPad/iPhone)
- [x] BLE GATT server (NimBLE) — service `4fafc201-…`, 6-byte packed metrics payload
- [x] Bench-verified over the air (ESP32-C6 stand-in): advertising, connect, 10 Hz notifications, disconnect/reconnect
- [ ] Live MT-05 values from the K-Line poller (needs the ECU or a simulator)
- [ ] iOS gauge app (SwiftUI + CoreBluetooth — plan in `docs/hisun-dashboard-ble-plan.md`)
- [ ] Re-verify on the production ESP32-C5 (board on order)

## Resources

- [ECU Hacker Documentation](https://netcult.ch/elmue/HUD%20ECU%20Hacker)
- [ESP-IDF Programming Guide](https://docs.espressif.com/projects/esp-idf/en/latest/)
- [ISO 14230 Standard (K-Line)](https://www.iso.org/standard/39846.html)