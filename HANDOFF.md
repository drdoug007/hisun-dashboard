# HANDOFF — BLE milestone (bench-verified over the air; next: Phase 3)

Snapshot of the current state so the next session can resume without
re-discovering anything. Written 2026-12-28 (first edition, mid-task:
build red); updated 2026-12-28 after the build went green and the
milestone was committed as `2823f01`; **updated 2026-12-29 after the
Mac bench test passed** — the fixed build (`577af9b`) advertises,
connects, and streams telemetry over the air (see Remaining work).
Next action is Phase 3 in the sandbox.

## Project in one paragraph

HiSun Sector 250 UTV dashboard: ESP32-C5 (production, **on order**) reads
a Delphi MT-05 ECU over K-Line (10,400 baud) and the current bench test
runs on an **ESP32-C6 stand-in** (`kline_config.h` picks UART1 + placeholder
pins on C6, UART0 + placeholders on C5). The BLE milestone, per
`docs/hisun-dashboard-ble-plan.md`, is now **implemented and building**:
NimBLE GATT service `4fafc201-1fb5-459e-8fcc-c5c9c331914b` (metrics
character `4fafc202-…`, Read|Notify; DTC character `4fafc203-…`, Read)
advertised as `HiSun-MT05`, plus a 10 Hz **mock** telemetry task until
the real K-Line poller exists (plan Phase 3).

## Git state

Committed on `main`: `17b3a8c` initial → `54462b0` component restructure
→ `af7ab9a` CLAUDE.md/gitignore → `30efc62` C6 stand-in target →
`712a902` BLE plan doc → `2823f01` the BLE milestone (ble_server
component, main.c + main CMakeLists changes, `sdkconfig.defaults`,
`.gitignore` fixes) → `5863ad3` this handoff → **`577af9b` the two
runtime BLE fixes** (adv fields split between advertisement + scan
response — the combined 36-byte packet failed with `BLE_HS_EMSGSIZE`
and never advertised; GATT handle log moved from init to on_sync).
Working tree is clean apart from this file.

**Not pushed.** The Mac sees this exact tree (`/Volumes/SanDisk/…`), so
the Mac's `idf.py build flash` needs no push. Push to
`drdoug007/hisun-dashboard` only if the user asks.

The original gitignore bug is fixed: `!sdkconfig.defaults` negation after
`sdkconfig.*` (verified: `firmware/sdkconfig.defaults` now tracks;
`sdkconfig` and `sdkconfig.esp32c5` stay ignored).

## Build status — GREEN

`idf.py -B build-sandbox build` (target `esp32c6`, IDF 6.1.1) succeeds:

- App image `0xa3c90` (≈653 KB) — 36% free of the 1 MB app partition.
  (Grew from ~210 KB pre-BT; the NimBLE host+controller libraries are
  the bulk. Still fits with margin.)
- **Static DIRAM: 96,571 / 452,112 bytes (21%)** — 355 KB left for heap.
- Runtime free heap cannot be checked from the sandbox (no USB/hardware).
  The two "free internal heap" log lines (after init and after sync)
  are the ground truth — the user reports them from the Mac monitor.
  Estimate 180–250 KB post-sync (controller buffers + task stacks come
  out of the 355 KB). If it is under ~150 KB, trim via
  `sdkconfig.defaults` (see Remaining work).

### Watch item: NimBLE host task stack is 4 KB

`CONFIG_BT_NIMBLE_HOST_TASK_STACK_SIZE=4096` in the shared sdkconfig.
GATT-server + advertising can live in 4 KB, but it is the tightest task
in the stack. No stack-overflow / watchdog from `nimble_host` was seen
in the 2026-12-29 bench session, but if the Mac serial log ever shows
one (the Phase 3 poller will add load), raise it to 8192 in
`sdkconfig.defaults`.

## The two build errors — fixed in `2823f01`

1. **`ble_store_config_init` implicit declaration** — removed the call,
   the `#include "host/ble_store.h"`, and the `store_status_cb`
   assignment. **Corrected record:** the handoff's first edition claimed
   this function "does not exist anywhere in IDF v6.1.1" — that was
   wrong (it was a header-only search). It *is* defined in the vendored
   NimBLE (`nimble/host/store/config/src/ble_store_config.c:1269`,
   `SYSINIT_ASSERT_ACTIVE()` inside) and the bleprph sample's forward
   declaration does link. But: the ESP port does **not** auto-register
   the store backend (no sysinit registration in the ESP build), and the
   vendored `host/ble_store.h` that `#include "host/ble_store.h"`
   resolves to is the low-level read/write/delete API and does not
   declare it. For an open (no bonding/MITM/privacy, public address)
   telemetry server the store is unused; every store dispatch path
   returns `BLE_HS_ENOTSUP` gracefully when the cbs are NULL, so
   dropping it is clean and saves the RAM a populated store table would
   cost. **If bonding/privacy lands later:** register the vendored store
   from `store/config/ble_store_config.h` (public include root:
   `host/store/config/include`), or write a small backend over
   `host/ble_store.h` + NVS.
2. **`BLE_ATT_ERR_INSUF_REMOTE_RESOURCES` undeclared** — that name no
   longer exists in the bundled NimBLE's `host/ble_att.h`; both
   mbuf-append failure branches now return `BLE_ATT_ERR_UNLIKELY` (0x0e,
   matching the bleprph sample) and the file includes
   `host/ble_att.h` explicitly.

## NimBLE API drift — what the old names became (IDF 6.1.1)

This bundled NimBLE is much newer than pre-2024 docs/samples. Already
fixed in the working file; listed so nobody "helpfully" reverts them:

| Old | New in v6.1.1 |
|---|---|
| `chr_def.min_len/max_len` | gone — len comes from the access callback |
| `ble_gatts_add_svcs(count)` | `ble_gatts_add_svcs(const struct ble_gatt_svc_def *svcs)` |
| `ble_gatts_count_cfg` → int | still int; `ble_svc_gatt_init()` now **void** |
| `gatts_register_cb(void*)` | `void (*)(struct ble_gatt_register_ctxt*, void*)` — register count/add in `ble_server_init()` before `nimble_port_freertos_init`, like the sample |
| `fields.svc_uuid128s` | `fields.uuids128` / `num_uuids128` / `uuids128_is_complete` |
| `ble_hs_adv_set_fields(f)` | `ble_hs_adv_set_fields(f, uint8_t *dst, uint8_t *dst_len, uint8_t max_len)` (caller supplies ≤31-byte buffer) |
| `event->subscribe.cur_value` + `BLE_HS_SUBSCRIBED` | `cur_notify`/`cur_indicate` bits; `attr_handle` is now the **value** handle |
| `BLE_SM_IOCAP_NOIN` | `BLE_SM_IO_CAP_NO_IO` |
| `store/ble_store.h` | `host/ble_store.h` (sub-libraries each have their own include root, e.g. `host/services/gatt/include`, `host/store/config/include`) |

Reference sample: `esp-idf/examples/bluetooth/nimble/bleprph` (its
`main.c` init sequence is the ground truth: `nimble_port_init()` — no
explicit `esp_host_controller_init` — set `ble_hs_cfg` → services init →
`nimble_port_freertos_init(task{ nimble_port_run(); …_deinit(); })`).

## Build / flash conventions (important)

- **Two build dirs:** `firmware/build-sandbox/` = sandbox (this env);
  `firmware/build/` = the user's Mac. `idf.py -B <dir>` accordingly. They
  must never be mixed: CMakeCache records the configuring machine's Python,
  and the other machine's `idf.py` then no-ops with a
  "configured with /Users/doug/… python" message. Both dirs are gitignored.
- `firmware/sdkconfig` is shared (gitignored) — both machines re-derive it
  from `sdkconfig.defaults`; last `set-target`/config wins, and it
  self-heals on the next build. Current: `esp32c6` + BT.
- Flashing/monitoring is **host-side only** (Mac, `/dev/cu.usbmodem*` —
  the sandbox has no USB). The `waiting for download / ERROR: read failed`
  lines on the Mac are a benign re-enumeration artifact.
- The Mac's IDF appears to be 6.1.x (`/Users/doug/.espressif/python_env/
  idf6.1_py3.13_env`). If the Mac build fails on `ble_server` API errors,
  confirm its exact IDF version — the code targets 6.1.1's NimBLE.
- C6 flash size is 4 MB in the build config (esptool output confirms;
  app partition 1 MB — plenty of margin now).

## Remaining work, in order

1. ~~**User on Mac:** bench test~~ — **DONE (2026-12-29, on the fixed
   build `577af9b`).** `HiSun-MT05` appeared in nRF Connect (RSSI
   ≈ −72 dBm, adv interval ≈ 68 ms); connected; service `4fafc201-…`
   and metrics characteristic `4fafc202-…` (Read|Notify) discovered;
   JSON notifications streaming at 10 Hz, e.g.
   `{"rpm":3040,"coolant_c":83,"volt":13.8,"tps":17}` — valid,
   un-truncated ASCII. No `nimble_host` stack-overflow / watchdog, no
   crashes. **Payload/MTU caveat for Phase 3** (also recorded in
   `docs/hisun-dashboard-ble-plan.md`): the ≈48-byte JSON only fits
   because iOS auto-exchanges a larger ATT MTU after connection. A
   client that does not request a larger MTU stays at the default
   23 bytes (20 usable) and would truncate this payload — when the
   real PID/DTC payloads land, keep each notification ≤ negotiated
   MTU − 3 (short JSON keys, compact packed-binary struct, or
   chunking).
2. **If post-sync free heap is low:** trim via `sdkconfig.defaults` —
   candidates: `CONFIG_BT_NIMBLE_HOST_TASK_STACK_SIZE` (currently 4096;
   raise to 8192 rather than lower it), disable unused GATT/audio
   services, controller buffer pool sizes. Rebuild in the sandbox to
   confirm before re-flashing.
3. **Phase 3 (next milestone):** replace the mock task with the real
   K-Line poller — `obdii_read_all()` + a polling task feeding
   `ble_server_notify_metrics()`; add battery voltage (PID 0x42) to
   `obdii_data_t`/`parameters.json`; DTC **notify** characteristic (the
   DTC char is currently Read-only returning 0x00).

## Environment gotchas (this sandbox)

- `grep` is aliased to **ugrep** and misbehaves with `-A`/`-B` combos here —
  use `/usr/bin/grep` for multi-line context.
- `idf.py … | tail` masks the real exit code — capture `BUILD_EXIT=${PIPESTATUS[0]}`
  or read `firmware/build-sandbox/log/idf_py_*_output_*`.
- Every Bash call re-sources the EIM activation (the "Added environment
  variable …" noise); source `~/.espressif/tools/activate_idf_v6.1.1.sh`
  explicitly anyway per project CLAUDE.md.
- Long builds: run in background, don't poll the task output file.
