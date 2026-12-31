# HiSun Sector 250 UTV Dashboard

A custom dashboard and telemetry system for the HiSun Sector 250 UTV, bridging the Delphi MT-05 ECU (K-Line) to wireless displays over Bluetooth Low Energy.

## Hardware

- **ECU:** Delphi MT-05 (K-Line / ISO 14230, 10,400 baud)
- **ECU Bridge:** ESP32-C6 (Seeed Studio XIAO ESP32C6, BLE 5.3 — production bridge)
- **Displays:**
  - **Round AMOLED Gauge (`display-s3/`):** ESP32-S3 with a 1.43" 466×466 CO5300 QSPI AMOLED panel
  - **iOS / iPadOS App (`swift/HiSunDashboard/`):** SwiftUI + CoreBluetooth gauge app with CSV telemetry logging
  - **Original Display Plan:** Raspberry Pi 4 with touchscreen (USB/UART)

## Architecture Overview

```text
┌────────────┐   K-Line   ┌─────────────┐   BLE GATT (10 Hz, multi-client)   ┌───────────────────────────────┐
│  Delphi    │◄──────────►│  ESP32-C6   │───────────────────────────────────►│ display-s3 (CO5300 AMOLED)    │
│  MT-05     │ 10.4k baud │  (Bridge)   │                                    │ swift/HiSunDashboard (iOS)    │
└────────────┘            └─────────────┘                                    └───────────────────────────────┘
```

## Project Structure

```text
hisun-dashboard/
├── config/
│   └── parameters.json          # Parameter definitions and scaling
├── display-s3/                  # ESP32-S3 + CO5300 466×466 round AMOLED gauge (ESP-IDF + LVGL)
│   ├── main/display.c           # QSPI panel init, LVGL UI, metrics rendering
│   ├── main/ble_client.c        # NimBLE central: scans, subscribes, drives the UI
│   └── sdkconfig.defaults       # S3/PSRAM/NimBLE-central config, LVGL fonts (Montserrat 14/20/28/48)
├── docs/
│   ├── DEVELOPMENT.md
│   ├── DEVICES.md
│   ├── HARDWARE.md
│   ├── MODULES.md
│   ├── PROJECT_STATUS.md
│   ├── PROJECT_STRUCTURE.md
│   └── hisun-dashboard-ble-plan.md   # BLE GATT profile, payloads, phase checklist
├── firmware/                    # ESP32-C6 K-Line bridge & NimBLE GATT server (ESP-IDF)
│   ├── main/
│   ├── components/              # ble_server, kline_protocol, obdii_bridge
│   └── CMakeLists.txt
├── scripts/
│   ├── build.sh                 # Main build script (has known bugs — prefer plain idf.py)
│   ├── flash.sh                 # Flashing script
│   └── monitor.sh               # Serial monitor wrapper
├── swift/
│   └── HiSunDashboard/          # SwiftUI + CoreBluetooth app with CSV telemetry logging
├── CLAUDE.md                    # Developer / AI assistant context and gotchas
├── HANDOFF.md                   # Current session handoff notes
└── README.md
```

## MT-05 Communication Protocol

- **Physical Layer:** K-Line (ISO 14230)
- **Baud Rate:** 10,400 baud
- **Addressing:** ECU physical address `0x11`, tester address `0xF1`, functional address `0x33` (Engine Controllers)
- **Services:**
  - `0x81` — Start Communication
  - `0x21` — Read Data (with subfunction bytes)
  - `0x3E` — Keep-Alive (required every 5 seconds)

### Pin Configuration (ECU / Diagnostic)

```text
J1962 Connector:
  Pin 4  - Ground (GND)
  Pin 5  - Diag (Diagnostic Mode Enable, pull to GND)
  Pin 16 - +12V (Permanent power, even with key off)

MT-05 Connector:
  J1-16  - Diagnostic switch (pull to GND to enable)
```

## `display-s3` (CO5300 Round AMOLED)

- **Panel:** 466×466 RGB565 CO5300 over QSPI (`SPI2_HOST`)
- **Pins:** `CS=9`, `PCLK=10`, `DATA0=11`, `DATA1=12`, `DATA2=13`, `DATA3=14`, `RST=21`
- **Data:** connects as a NimBLE central to the bridge (`HiSun-MT05`), parses the 6-byte metrics payload, renders live RPM arc, coolant, battery, TPS, and connection status
- **Build & Flash (host machine only — no USB in the dev sandbox):**

```bash
cd display-s3
idf.py -p /dev/cu.usbmodem21301 build flash monitor
```

*(Run `idf.py reconfigure` once after modifying `sdkconfig.defaults`.)*

## Development Roadmap

### Phase 1: ECU Communication

- [x] ESP32-C6 K-Line interface implementation
- [ ] Basic parameter reading (RPM, coolant temp, etc.)
- [ ] Keep-alive maintenance

### Phase 2: Data Processing

- [ ] Parameter scaling and unit conversion
- [ ] Fault code handling and display

### Phase 3: Display Integration

- [x] ESP32-S3 CO5300 466×466 AMOLED gauge (`display-s3/`) with live RPM, coolant, battery, TPS, and connection status
- [ ] USB/UART bridge to Raspberry Pi (optional)

### Phase 4: BLE Dashboard (iPad/iPhone & Wireless Gauge)

- [x] BLE GATT server (NimBLE) — service `4fafc201-…`, 6-byte packed metrics payload
- [x] Multi-client Bluetooth connections supported
- [x] Bench-verified over the air on the ESP32-C6: advertising, connect, 10 Hz notifications, disconnect/reconnect
- [x] SwiftUI + CoreBluetooth app (`swift/HiSunDashboard/`) with CSV telemetry logging
- [ ] Live MT-05 values from the K-Line poller (needs the ECU or a simulator)

## Resources

- [ECU Hacker Documentation](https://netcult.ch/elmue/HUD%20ECU%20Hacker)
- [ESP-IDF Programming Guide](https://docs.espressif.com/projects/esp-idf/en/latest/)
- [ISO 14230 Standard (K-Line)](https://www.iso.org/standard/41240.html)
