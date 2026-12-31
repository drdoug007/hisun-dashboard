For reading the Delphi MT-05 ECU over K-Line (10,400 baud ISO 14230) and serving 10 Hz BLE GATT telemetry to your displays, **sticking with the Seeed Studio XIAO ESP32-C6 is the most practical choice**—with the **ESP32-S3** as a solid backup if you want extra headroom, and **no real need to wait on or migrate to the ESP32-C5**.

Here is how the three XIAO variants compare for this specific bridge role:

| Feature | XIAO ESP32-C6 (Current Stand-in) | XIAO ESP32-C5 (Original Plan) | XIAO ESP32-S3 |
| --- | --- | --- | --- |
| **K-Line (10.4k baud UART)** | More than enough (hardware UART) | More than enough | More than enough |
| **Bluetooth LE (NimBLE)** | BLE 5.3 (already bench-verified) | BLE 5.0 | BLE 5.0 |
| **Wi-Fi** | 2.4 GHz Wi-Fi 6 | Dual-band (2.4 + 5 GHz) Wi-Fi 6 | 2.4 GHz Wi-Fi 4 |
| **CPU / Memory** | Single-core RISC-V, 512 KB SRAM | Single-core RISC-V, 384 KB SRAM | Dual-core Xtensa, 512 KB SRAM + 8 MB PSRAM |
| **ESP-IDF / Tooling Maturity** | Mature, well-supported | Newer target, less battle-tested | Very mature, rock-solid |
| **Best Fit Here** | **Best overall bridge** | Unnecessary unless you need 5 GHz Wi-Fi | Best if adding heavy logging / SD / local UI |

### Why ESP32-C6 wins for the bridge

1. **Your workload doesn't use the C5's main advantage.** The only major differentiator on the ESP32-C5 is **5 GHz Wi-Fi 6**. Your bridge talks to the ECU over 10,400-baud K-Line and broadcasts a 6-byte packed payload at 10 Hz over BLE. Neither uses Wi-Fi.
2. **Already proven on the bench.** You already have the C6 advertising, handling multi-client BLE connections, sending 10 Hz notifications, and reconnecting cleanly. Migrating to the C5 means buying/waiting on new hardware and re-verifying NimBLE and K-Line timing for zero functional gain.
3. **Lower power & simpler footprint.** Compared to the S3, the C6 sips less current when idling on the UTV's 12V system (via a buck converter) and gives you the exact same UART + BLE 5.x capabilities in the same XIAO form factor.

### When you *would* pick one of the others

* **Pick the XIAO ESP32-S3** only if you plan to turn the bridge itself into a data logger (e.g., caching/buffering lots of telemetry in PSRAM or writing directly to an SD card while running the BLE server and K-Line poller on separate cores).
* **Pick the XIAO ESP32-C5** only if you later decide to add **5 GHz Wi-Fi** (for example, fast OTA updates or pulling bulk CSV logs off the UTV over your home 5 GHz UniFi AP).

**Recommendation:** Promote the **XIAO ESP32-C6** from "bench stand-in" to the **production bridge**, and spend the effort on finishing the MT-05 K-Line poller instead of porting to the C5.
