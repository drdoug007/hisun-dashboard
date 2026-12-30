# HiSun Sector 250 UTV Dashboard — BLE Integration Plan (ESP32-C5 to iPad/iPhone)

This document outlines the architecture, implementation plan, and TODO checklist for adding **Bluetooth Low Energy (BLE)** support to the **ESP32-C5** in `hisun-dashboard`, allowing an iPad or iPhone to display live Delphi MT-05 engine metrics before (or alongside) the Raspberry Pi 4 dashboard.

---

## 1. Architecture & Protocol Choice

Because iOS/iPadOS restricts classic Bluetooth (SPP) without Apple MFi certification, **BLE (Bluetooth 5.0)** is the only practical direct wireless route for connecting the ESP32-C5 to an iPhone or iPad.

Instead of forwarding raw K-Line hex frames over BLE, the ESP32-C5 should handle the Delphi MT-05 protocol (`10,400 baud`, `Service 0x21` polling, and `Service 0x3E` keep-alive) and expose **parsed metrics over a custom BLE GATT Service**.

### GATT Profile (final)
- **Advertised Device Name:** `HiSun-MT05`
- **GATT Service UUID:** `4fafc201-1fb5-459e-8fcc-c5c9c331914b`

| Characteristic | UUID | Properties |
| :--- | :--- | :--- |
| Engine Metrics | `4fafc202-1fb5-459e-8fcc-c5c9c331914b` | `NOTIFY` \| `READ` — live telemetry, updated at **5–10 Hz** |
| Fault Codes / DTCs | `4fafc203-1fb5-459e-8fcc-c5c9c331914b` | `NOTIFY` \| `READ` — active DTCs, pushed on change |

UUIDs are final — they are what `ble_server.c` registers and what a
real client discovered on the bench (2026-12-29). App scanners should
filter on the service UUID.

### Engine Metrics Payload (packed binary)

The Engine Metrics characteristic carries a fixed **6-byte little-endian**
packed struct — `engine_metrics_t`, defined in
`firmware/components/obdii_bridge/include/obdii_bridge.h`. Both the Read
and the Notify of the characteristic expose exactly this layout:

| Offset | Type   | Field       | Meaning                                    |
| :----- | :----- | :---------- | :----------------------------------------- |
| 0      | uint16 | `rpm`       | Engine speed, rpm                          |
| 2      | int16  | `coolant_c` | Coolant temperature, °C                    |
| 4      | uint8  | `volt_x10`  | Battery voltage, decivolts (138 = 13.8 V)  |
| 5      | uint8  | `tps`       | Throttle position, % (0–100)               |

The struct is explicitly **packed** (`__attribute__((packed))` — no
alignment padding), and `coolant_c` is **signed** (`int16_t`): parsers
must read bytes 2–3 as a little-endian two's-complement value — an
unsigned decode is correct at +82 °C but wraps to ≈65 500 °C for
sub-zero temperatures.

Example — 3450 rpm, 82 °C, 13.8 V, 15 % tps: `7A 0D 52 00 8A 0F`
(3450 = 0x0D7A → `7A 0D` little-endian; 82 = 0x0052 → `52 00`;
13.8 V = 138 = 0x8A; 15 = 0x0F).

### Fault Codes / DTC Payload (packed binary)

`count` (uint8) followed by `count` little-endian uint16 OBD-II DTCs
(16-bit P-codes — 0x0171 = P0171):

| Offset    | Type   | Field   | Meaning                       |
| :-------- | :----- | :------ | :---------------------------- |
| 0         | uint8  | `count` | Number of codes that follow   |
| 1 … 1+2N  | uint16 | `codes` | Active DTCs, one per pair     |

Example — P0171 + P0172: `02 71 01 72 01` (5 bytes). `count` = 0 → a
single `00` byte = no faults. At the default 20-byte ATT payload
budget, up to 9 codes fit. *Interim implementation:* until the real
DTC readout lands the characteristic is Read-only and returns that
single `00` byte, so clients should treat "1 byte, 0x00" and
"count = 0" as the same empty state.

> **Why binary, not JSON (decided 2026-12-29):** the JSON form of these
> four values is ≈48 bytes and only fits because iOS automatically
> exchanges a larger ATT MTU after connection. A client that does **not**
> request a larger MTU stays at the default 23 bytes (20 usable) and a
> longer notification gets truncated. The 6-byte packed form fits the
> default MTU with 14 bytes to spare, so no MTU negotiation is required.
> The Raspberry Pi UART bridge keeps the JSON schema; this binary layout
> is the BLE-client encoding of the same values. (If a future payload
> must exceed the negotiated MTU − 3, chunk the value or version the
> characteristic UUID.)

> **Note on Stack Selection:** Use ESP-IDF's **NimBLE** stack (`CONFIG_BT_ENABLED=y`, `CONFIG_BT_NIMBLE_ENABLED=y`) rather than Bluedroid to minimize RAM usage and firmware footprint on the ESP32-C5.

---

## 2. System Data Flow

1. **Task 1 — K-Line / MT-05 Task:**
   - Handles ISO 14230 / K-Line initialization (`Service 0x81`).
   - Polls engine parameters (`Service 0x21`) and maintains `Service 0x3E` keep-alive every 5 seconds.
   - Updates a shared, mutex-protected `engine_metrics_t` struct (or posts to a FreeRTOS queue).
2. **Task 2 — BLE Notify Task:**
   - Reads the latest `engine_metrics_t` snapshot every ~150 ms.
   - Publishes the 6-byte packed `engine_metrics_t` struct (the JSON schema is what the RPi UART bridge uses).
   - Calls `ble_gatts_notify()` for **each** client that is connected and subscribed to notifications (up to `CONFIG_BT_NIMBLE_MAX_CONNECTIONS` at once — e.g. the phone app and the AMOLED display).

---

## 3. iPad / iPhone Display Options

| Option | Effort | Best For |
| :--- | :--- | :--- |
| **nRF Connect / LightBlue** | Zero code | Quick bench testing and verifying live K-Line values over BLE |
| **Bluefy (Web Bluetooth)** | Low | Quick browser-based UI *(Note: iOS Safari does **not** natively support Web Bluetooth)* |
| **Swift / SwiftUI (`CoreBluetooth`)** | Moderate | Cleanest native gauges on iPad/iPhone; sideloadable via Xcode for free |
| **Flutter / React Native** | Moderate | Single cross-platform codebase if Android/tablet support is desired later |

---

## 4. Implementation TODO List

### Phase 1: ESP-IDF Configuration & Component Setup — ✅ complete
- [x] Enable Bluetooth and NimBLE in `sdkconfig` (`CONFIG_BT_ENABLED`, `CONFIG_BT_NIMBLE_ENABLED`).
- [x] Disable Bluedroid if enabled to save RAM and flash space. *(single-stack Kconfig: `# CONFIG_BT_BLUEDROID_ENABLED is not set` in the generated sdkconfig)*
- [x] Create a new component at `firmware/components/ble_server/` with `CMakeLists.txt`, `include/ble_server.h`, and `ble_server.c`.
- [x] Verify the project builds cleanly for `esp32c5` with NimBLE enabled. *(verified 2026-12-29: c5 image 0xaa8f0, 33% of the 1 MB app partition free)*

### Phase 2: GATT Server & Advertising — ✅ complete
- [x] Generate and finalize custom 128-bit UUIDs for the Service, Engine Metrics characteristic, and DTC characteristic.
- [x] Initialize the NimBLE host stack and configure GAP advertising with device name `HiSun-MT05` and the custom Service UUID.
- [x] Implement GATT server callbacks for connect, disconnect (with automatic re-advertising), read, and CCCD subscribe/unsubscribe events.
- [x] Expose a thread-safe API in `ble_server.h` (e.g., `ble_server_notify_metrics(...)` and `ble_server_is_subscribed()`).

### Phase 3: K-Line / BLE Decoupling — ✅ complete (mock data)
- [x] Define a shared `engine_metrics_t` struct matching `config/parameters.json` (RPM, coolant temp, battery voltage, TPS, etc.). *(6-byte packed struct in `obdii_bridge.h`)*
- [x] Protect `engine_metrics_t` with a FreeRTOS mutex or pass snapshots via a single-item queue (`xQueueOverwrite`). *(lock-protected snapshot in `ble_server`)*
- [x] Create a FreeRTOS BLE notify task running at **5–10 Hz** (100–200 ms interval) so BLE traffic does not block K-Line timing or `0x3E` keep-alive. *(10 Hz mock task; feed it from the real poller next)*
- [x] Serialize `engine_metrics_t` into the target payload format (JSON matching the planned RPi UART schema, or packed binary). *(packed binary — 6 bytes, fits the default ATT MTU)*

### Phase 4: Bench Testing (Generic iOS BLE App) — 3 of 4 (only the ECU/simulator item remains)
- [x] Flash firmware to the ESP32-C5 and confirm `HiSun-MT05` appears in **nRF Connect** or **LightBlue** on iPhone/iPad. *(done on the ESP32-C6 stand-in, 2026-12-29 — C5 board on order; verify on C5 when it arrives)*
- [x] Subscribe to the Engine Metrics characteristic and confirm mock/bench data updates at 5–10 Hz. *(10 Hz verified over the air)*
- [ ] Connect to the Delphi MT-05 ECU (or simulator) and verify live RPM, coolant temperature, voltage, and TPS updates.
- [x] Test disconnect/reconnect behavior (power-cycling the phone/iPad Bluetooth or walking out of range) and verify the ESP32-C5 resumes advertising cleanly. *(2026-12-29, C6 stand-in: phone-side termination — reason 531 = 0x213, the host-encoded HCI 0x13 "remote user terminated" — re-advertised within 20 ms; client reconnected 5.4 s later)*

### Phase 5: iPad / iPhone Dashboard UI — ✅ complete (app in `swift/HiSunDashboard`)
- [x] Choose the display approach (`SwiftUI + CoreBluetooth`, `Bluefy + Web Bluetooth`, or `Flutter`).
- [x] Implement BLE scanning filtered by Service UUID `4fafc201-1fb5-459e-8fcc-c5c9c331914b`. *(plus auto-rescan on disconnect)*
- [x] Subscribe to Engine Metrics notifications and parse the incoming payload. *(6-byte parser; signed coolant decode)*
- [x] Build initial gauge UI (RPM tach, coolant temp warning indicator, battery voltage, TPS bar).
- [x] Add connection status indicator and stale-data timeout warning (e.g., if no packet received for >1 s). *(1 s watchdog; UI dims when stale)*

### Phase 6: Documentation & RPi Parity — ✅ complete
- [x] Document the BLE GATT UUIDs, payload schema, and update rate in `docs/PROTOCOL.md` or `docs/API/`. *(documented in this file: GATT profile, both payload layouts, 10 Hz update rate; `ble_server.h` mirrors the client-facing API)*
- [x] Update `README.md` roadmap to reflect the BLE iPad/iPhone milestone.
