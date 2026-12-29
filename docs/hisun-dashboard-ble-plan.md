# HiSun Sector 250 UTV Dashboard — BLE Integration Plan (ESP32-C5 to iPad/iPhone)

This document outlines the architecture, implementation plan, and TODO checklist for adding **Bluetooth Low Energy (BLE)** support to the **ESP32-C5** in `hisun-dashboard`, allowing an iPad or iPhone to display live Delphi MT-05 engine metrics before (or alongside) the Raspberry Pi 4 dashboard.

---

## 1. Architecture & Protocol Choice

Because iOS/iPadOS restricts classic Bluetooth (SPP) without Apple MFi certification, **BLE (Bluetooth 5.0)** is the only practical direct wireless route for connecting the ESP32-C5 to an iPhone or iPad.

Instead of forwarding raw K-Line hex frames over BLE, the ESP32-C5 should handle the Delphi MT-05 protocol (`10,400 baud`, `Service 0x21` polling, and `Service 0x3E` keep-alive) and expose **parsed metrics over a custom BLE GATT Service**.

### Proposed GATT Profile
- **Advertised Device Name:** `HiSun-MT05`
- **GATT Service UUID:** `4fafc201-1fb5-459e-8fcc-c5c9c331914b` *(example custom 128-bit UUID)*
- **Characteristics:**
  - **Engine Metrics (`NOTIFY` | `READ`):** Live telemetry payload updated at **5–10 Hz** (every 100–200 ms).
  - **Fault Codes / DTCs (`NOTIFY` | `READ`):** Pushes active diagnostic trouble codes when they change.

### Example JSON Payload
Using the same JSON schema planned for the USB/UART bridge to the Raspberry Pi allows you to reuse parsing logic across both clients:

```json
{
  "rpm": 3450,
  "coolant_c": 82,
  "volt": 13.8,
  "tps": 15
}
```

> **ATT MTU budget (bench-verified 2026-12-29):** the example payload above is ≈48 bytes. It only fits because iOS automatically exchanges a larger ATT MTU after connection. A client that does **not** request a larger MTU stays at the default 23 bytes (20 usable) and a longer notification will be truncated. When the real PID/DTC payloads land, keep each notification ≤ (negotiated MTU − 3): keep JSON keys short, switch the metrics characteristic to a compact packed-binary struct, or chunk large values.

> **Note on Stack Selection:** Use ESP-IDF's **NimBLE** stack (`CONFIG_BT_ENABLED=y`, `CONFIG_BT_NIMBLE_ENABLED=y`) rather than Bluedroid to minimize RAM usage and firmware footprint on the ESP32-C5.

---

## 2. System Data Flow

1. **Task 1 — K-Line / MT-05 Task:**
   - Handles ISO 14230 / K-Line initialization (`Service 0x81`).
   - Polls engine parameters (`Service 0x21`) and maintains `Service 0x3E` keep-alive every 5 seconds.
   - Updates a shared, mutex-protected `engine_metrics_t` struct (or posts to a FreeRTOS queue).
2. **Task 2 — BLE Notify Task:**
   - Reads the latest `engine_metrics_t` snapshot every ~150 ms.
   - Serializes the data to JSON (or compact binary struct).
   - Calls `ble_gatts_chr_updated()` if an iOS/iPadOS client is connected and subscribed to notifications.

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

### Phase 1: ESP-IDF Configuration & Component Setup
- [ ] Enable Bluetooth and NimBLE in `sdkconfig` (`CONFIG_BT_ENABLED`, `CONFIG_BT_NIMBLE_ENABLED`).
- [ ] Disable Bluedroid if enabled to save RAM and flash space.
- [ ] Create a new component at `firmware/components/ble_server/` with `CMakeLists.txt`, `include/ble_server.h`, and `ble_server.c`.
- [ ] Verify the project builds cleanly for `esp32c5` with NimBLE enabled.

### Phase 2: GATT Server & Advertising
- [ ] Generate and finalize custom 128-bit UUIDs for the Service, Engine Metrics characteristic, and DTC characteristic.
- [ ] Initialize the NimBLE host stack and configure GAP advertising with device name `HiSun-MT05` and the custom Service UUID.
- [ ] Implement GATT server callbacks for connect, disconnect (with automatic re-advertising), read, and CCCD subscribe/unsubscribe events.
- [ ] Expose a thread-safe API in `ble_server.h` (e.g., `ble_server_notify_metrics(...)` and `ble_server_is_subscribed()`).

### Phase 3: K-Line / BLE Decoupling
- [ ] Define a shared `engine_metrics_t` struct matching `config/parameters.json` (RPM, coolant temp, battery voltage, TPS, etc.).
- [ ] Protect `engine_metrics_t` with a FreeRTOS mutex or pass snapshots via a single-item queue (`xQueueOverwrite`).
- [ ] Create a FreeRTOS BLE notify task running at **5–10 Hz** (100–200 ms interval) so BLE traffic does not block K-Line timing or `0x3E` keep-alive.
- [ ] Serialize `engine_metrics_t` into the target payload format (JSON matching the planned RPi UART schema, or packed binary).

### Phase 4: Bench Testing (Generic iOS BLE App)
- [ ] Flash firmware to the ESP32-C5 and confirm `HiSun-MT05` appears in **nRF Connect** or **LightBlue** on iPhone/iPad.
- [ ] Subscribe to the Engine Metrics characteristic and confirm mock/bench data updates at 5–10 Hz.
- [ ] Connect to the Delphi MT-05 ECU (or simulator) and verify live RPM, coolant temperature, voltage, and TPS updates.
- [ ] Test disconnect/reconnect behavior (power-cycling the phone/iPad Bluetooth or walking out of range) and verify the ESP32-C5 resumes advertising cleanly.

### Phase 5: iPad / iPhone Dashboard UI
- [ ] Choose the display approach (`SwiftUI + CoreBluetooth`, `Bluefy + Web Bluetooth`, or `Flutter`).
- [ ] Implement BLE scanning filtered by Service UUID `4fafc201-1fb5-459e-8fcc-c5c9c331914b`.
- [ ] Subscribe to Engine Metrics notifications and parse the incoming payload.
- [ ] Build initial gauge UI (RPM tach, coolant temp warning indicator, battery voltage, TPS bar).
- [ ] Add connection status indicator and stale-data timeout warning (e.g., if no packet received for >1 s).

### Phase 6: Documentation & RPi Parity
- [ ] Document the BLE GATT UUIDs, payload schema, and update rate in `docs/PROTOCOL.md` or `docs/API/`.
- [ ] Update `README.md` roadmap to reflect the BLE iPad/iPhone milestone.
