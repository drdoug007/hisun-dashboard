# CLAUDE.md

This file provides guidance to Claude Code when working with code in this repository.

## ESP-IDF build environment

ESP-IDF **v6.1.1** is installed per-user via EIM (Espressif Installation Manager) under `~/.espressif`. There is no system-wide `idf.py` — every shell must activate the environment first. Each Bash tool invocation starts a fresh shell, so the activation does **not** persist: source it in the same command line as the build.

- `IDF_PATH` = `/home/agent/.espressif/v6.1.1/esp-idf`
- `IDF_TOOLS_PATH` = `/home/agent/.espressif/tools` (toolchains, CMake, Ninja, OpenOCD)
- Python venv = `/home/agent/.espressif/tools/python/v6.1.1/venv` (Python 3.13, has `idf.py`, `esptool.py`, etc.)

```bash
source /home/agent/.espressif/tools/activate_idf_v6.1.1.sh
```

This sets `IDF_PATH`/`IDF_TOOLS_PATH`, activates the venv, and puts `idf.py`/`esptool.py` on PATH. Deactivate with `/home/agent/.espressif/tools/deactivate_idf_v6.1.1.sh` (fish equivalents exist for both). The same rules apply to **both** ESP-IDF projects (`firmware/` and `display-s3/`); each keeps its own `build/` + `sdkconfig` (both gitignored).

**Flashing and monitoring require the host machine.** The sandbox has no USB passthrough: no `/dev/ttyUSB*`, `/dev/cu.*`, or `/dev/serial` devices exist inside, so `idf.py flash` / `idf.py monitor` and esptool cannot reach the boards from here. Build in the sandbox; flash and monitor on the host (MacBook) via ESP Web Tool (Web Serial), a host-side ESP-IDF install, or `esptool.py -p <port> write_flash`.

### Building the firmware

Production bridge is the **ESP32-C6** (Seeed Studio XIAO ESP32C6), promoted from bench stand-in per `docs/DEVICES.md` — the C5 (only advantage: 5 GHz Wi-Fi, which the bridge doesn't use) is not the target. The shared `firmware/sdkconfig` therefore targets `esp32c6` (check `CONFIG_IDF_TARGET=`). The code is chip-neutral and both C5/C6 targets build.

```bash
source /home/agent/.espressif/tools/activate_idf_v6.1.1.sh
cd firmware
idf.py -B build-sandbox build   # sandbox build dir; the Mac uses firmware/build/
```

Gotchas: `idf.py set-target` **regenerates the shared `firmware/sdkconfig`** from `sdkconfig.defaults` (the Mac and sandbox share one working tree, so the Mac sees it too) — only run it when a target/defaults change is intended. And a plain `idf.py build` does **not** pick up new `sdkconfig.defaults` values for an option already explicitly set in the existing `sdkconfig` — only `set-target` applies those.

### Building `display-s3` (ESP32-S3 AMOLED gauge)

```bash
cd display-s3
idf.py build                     # sandbox: build only
idf.py -p /dev/cu.usbmodem21301 build flash monitor   # host (Mac) only
```

Run `idf.py reconfigure` after changing `display-s3/sdkconfig.defaults` (same plain-build caveat as above applies to its `sdkconfig`).

## `display-s3` hardware & driver gotchas

- **QSPI pinout (`SPI2_HOST`, 466×466 RGB565):** `CS=9`, `PCLK=10`, `DATA0=11`, `DATA1=12`, `DATA2=13`, `DATA3=14`, `RST=21`.
- **Mandatory 6 px horizontal gap:** `vendor_specific_init_default` in `managed_components/espressif__esp_lcd_co5300/esp_lcd_co5300_spi.c` hardcodes `CASET` (`0x2A`) to `0x0006..0x01DD` (columns `6..477`). `esp_lcd_panel_set_gap(panel_handle, 6, 0);` **must** be called in `display_init()` or a green vertical sliver remains on the right edge of the panel.
- **Even-coordinate rounding:** `co5300_rounder_cb` aligns LVGL `LV_EVENT_INVALIDATE_AREA` bounds to even start/end coordinates as required by CO5300 QSPI.
- **Harmless `swap_xy` boot error:** `esp_lcd_co5300_spi.c` does not support `swap_xy` or `mirror_y`. On every boot, `lvgl_port_add_disp()` syncs rotation flags and logs one line:
  `E co5300_spi: swap_xy is not supported by this panel`
  This is expected and harmless; do not add `lv_display_set_rotation(disp, ...)` unless actually rotating, as `mirror_y` triggers an additional error.
- **LVGL thread safety:** All LVGL calls in `display_update()` must stay strictly inside `lvgl_port_lock(50)` / `lvgl_port_unlock()`. Do not call `lv_obj_invalidate()` after unlocking.
- **Fonts (`sdkconfig.defaults`):** Keep these enabled so `display.c` builds cleanly on a fresh checkout:
  - `CONFIG_LV_FONT_MONTSERRAT_14=y` (LVGL default font)
  - `CONFIG_LV_FONT_MONTSERRAT_20=y` (status, `RPM` unit, TPS label)
  - `CONFIG_LV_FONT_MONTSERRAT_28=y` (coolant temp, battery voltage)
  - `CONFIG_LV_FONT_MONTSERRAT_48=y` (main RPM readout)
- **RPM arc thresholds:** `RPM_MAX = 6000`; green `< 3600`, amber `>= 3600`, red `>= 4800`.

## Repository layout

- `firmware/` — ESP32-C6 (ESP-IDF) K-Line bridge and NimBLE GATT server (service `4fafc201-…`, 6-byte packed metrics payload, 10 Hz notifications, multiple simultaneous BLE connections). Runs on the Seeed Studio XIAO ESP32C6, the production bridge per `docs/DEVICES.md`.
- `display-s3/` — ESP32-S3 (ESP-IDF + `esp_lcd_co5300` + `esp_lvgl_port` + LVGL) standalone 466×466 round AMOLED gauge; NimBLE central client of the bridge.
- `swift/HiSunDashboard/` — SwiftUI + CoreBluetooth iOS/iPadOS gauge app with CSV telemetry logging.
- `config/parameters.json` — ECU parameter definitions and scaling.
- `docs/` — `DEVELOPMENT.md`, `DEVICES.md`, `HARDWARE.md`, `MODULES.md`, `PROJECT_STATUS.md`, `PROJECT_STRUCTURE.md`, `hisun-dashboard-ble-plan.md` (GATT profile, payloads, phase checklist).
- `scripts/` — `build.sh`, `flash.sh`, `monitor.sh` wrappers (have known bugs — prefer plain `idf.py`).
- `HANDOFF.md` — current project status and next steps; keep it updated as work lands.
