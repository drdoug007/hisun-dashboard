# CLAUDE.md

This file provides guidance to Claude Code when working with code in this repository.

## ESP-IDF build environment

ESP-IDF **v6.1.1** is installed per-user via EIM (Espressif Installation Manager) under `~/.espressif`. There is no system-wide `idf.py` — every shell must activate the environment first. Each Bash tool invocation starts a fresh shell, so the activation does **not** persist: source it in the same command line as the build.

- `IDF_PATH` = `/home/agent/.espressif/v6.1.1/esp-idf`
- `IDF_TOOLS_PATH` = `/home/agent/.espressif/tools` (toolchains, CMake, Ninja, OpenOCD)
- Python venv = `/home/agent/.espressif/tools/python/v6.1.1/venv` (Python 3.13, has `idf.py`, `esptool.py`, etc.)

### Activate before building

```bash
source /home/agent/.espressif/tools/activate_idf_v6.1.1.sh
```

This sets `IDF_PATH`/`IDF_TOOLS_PATH`, activates the venv, and puts `idf.py`/`esptool.py` on PATH. Deactivate with `/home/agent/.espressif/tools/deactivate_idf_v6.1.1.sh` (fish equivalents exist for both).

### Building the firmware

Production chip is the **ESP32-C5** (on order); the current bench board
is an **ESP32-C6 stand-in**, and the shared `firmware/sdkconfig`
therefore targets `esp32c6` (check `CONFIG_IDF_TARGET=`). The code is
chip-neutral and both targets build.

```bash
source /home/agent/.espressif/tools/activate_idf_v6.1.1.sh
cd firmware
idf.py -B build-sandbox build   # sandbox build dir; the Mac uses firmware/build/
```

Gotchas: `idf.py set-target` **regenerates the shared `firmware/sdkconfig`**
from `sdkconfig.defaults` (the Mac and sandbox share one working tree, so the
Mac sees it too) — only run it when a target/defaults change is intended. And
a plain `idf.py build` does **not** pick up new `sdkconfig.defaults` values
for an option already explicitly set in the existing `sdkconfig` — only
`set-target` applies those.

**Flashing and monitoring require the host machine.** The sandbox has no USB passthrough: no `/dev/ttyUSB*`, `/dev/cu.*`, or `/dev/serial` devices exist inside, so `idf.py flash` / `idf.py monitor` and esptool cannot reach the board from here. The workflow is:

1. **Build in the sandbox** — `.bin` artifacts are written to `firmware/build/` in the shared project directory.
2. **Flash and monitor on the host (MacBook)** — ESP Web Tool (Web Serial) against `/dev/cu.usbmodem*`, or a host-side ESP-IDF install (`idf.py flash monitor`), or `esptool.py -p <port> write_flash` with the proper offsets (defaults: bootloader 0x0, partition table 0x8000, app 0x10000).
3. A **TCP serial bridge** (socat/pyserial on the host, reached via `host.docker.internal`) can stream logs into the sandbox, but DTR/RTS control-line timing over TCP is flaky — keep actual flashing on the host.

## Repository layout

- `firmware/` — the ESP-IDF application
  - `main/` — application entry point (`main.c`; its CMakeLists REQUIRES the components below)
  - `components/ble_server/` — NimBLE GATT server (`HiSun-MT05`, up to 3 simultaneous clients; see `docs/hisun-dashboard-ble-plan.md`)
  - `components/kline_protocol/`, `components/obdii_bridge/` — K-Line / Delphi MT-05 protocol stack
- `scripts/` — helper wrappers (`build.sh`, `flash.sh`, `monitor.sh`). Note: these have bugs (e.g. an `idpf.py` typo in build.sh); prefer plain `idf.py` commands.
- `esp-idf/` — a separate clone of the ESP-IDF framework (git-ignored, master branch). Builds use the v6.1.1 installation under `~/.espressif`, **not** this clone.
- `config/parameters.json` — dashboard parameter definitions
- `docs/` — longer-form guides (`DEVELOPMENT.md`, `HARDWARE.md`, `MODULES.md`, `PROJECT_STRUCTURE.md`); hardware is an ESP32-C5 board + UTD0423 level shifter (K-Line) with a Raspberry Pi 4 as the UI host.