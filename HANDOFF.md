# HANDOFF — BLE milestone (bench-verified; payload now packed binary; next: real K-Line feed)

Snapshot of the current state so the next session can resume without
re-discovering anything. Written 2026-12-28 (first edition, mid-task:
build red); updated 2026-12-28 after the build went green and the
milestone was committed as `2823f01`; **updated 2026-12-29** — the Mac
bench test passed (advertises, connects, streams), the metrics payload
is a 6-byte packed binary (`6b402c6`), the re-verify +
disconnect/reconnect round is done, and the user's **SwiftUI app
(`swift/HiSunDashboard`) builds and connects over BLE** — the whole
plan is now checked off except the ECU/simulator bench item. **Updated
2026-12-30** — multi-client BLE landed (phone + Waveshare S3 AMOLED
display at once; `CONFIG_BT_NIMBLE_MAX_CONNECTIONS=3` pinned,
per-client slot table, re-advertise while there is room, notify
fanned out per connection) — see the section below. Both `esp32c6`
and `esp32c5` build green. Pending: two-central bench verification on
the Mac. Next action: the real K-Line feed (needs the MT-05 ECU or a
K-Line simulator on the bench).

## Project in one paragraph

HiSun Sector 250 UTV dashboard: the **ESP32-C6** (Seeed Studio XIAO
ESP32C6, the **production bridge** per `docs/DEVICES.md` — the C5 plan was
dropped: its only edge is 5 GHz Wi-Fi, which the bridge doesn't use) reads
a Delphi MT-05 ECU over K-Line (10,400 baud). Bench tests run on the same
C6 board (`kline_config.h` picks UART1 + placeholder pins on the C6 so
UART0 stays free for the debug console; UART0 branch for the other
target). The BLE milestone, per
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
`.gitignore` fixes) → `5863ad3` this handoff → `577af9b` the two
runtime BLE fixes (adv fields split between advertisement + scan
response — the combined 36-byte packet failed with `BLE_HS_EMSGSIZE`
and never advertised; GATT handle log moved from init to on_sync) →
`3923d73` handoff (bench-verified) + MTU note → `6b402c6` packed
binary metrics payload → `2025523` 4 MB flash pin → `d18a684` this
handoff (plan task list current; user pushed to origin) →
`135a253` handoff (disconnect/reconnect verified) → `4f45534` review
fixes (hex example, UUID table, DTC spec, README) → this commit.
Working tree: untracked `swift/` — the user's Xcode app, deliberately
not committed (pbxproj carries machine paths; user's call).

**Pushed.** `origin/main` = `drdoug007/hisun-dashboard`; the user
pushed from the Mac up to `d18a684` (2026-12-29), which is the copy an
external reviewer (e.g. Gemini) will see — push after doc edits if the
GitHub copy matters. The Mac and the sandbox share the same working
tree (`/Volumes/SanDisk/…`), so the Mac's `idf.py build flash` needs
no push either way.

The original gitignore bug is fixed: `!sdkconfig.defaults` negation after
`sdkconfig.*` (verified: `firmware/sdkconfig.defaults` now tracks;
`sdkconfig` and `sdkconfig.esp32c5` stay ignored).

## Build status — GREEN

`idf.py -B build-sandbox build` (target `esp32c6`, IDF 6.1.1) succeeds:

- App image `0xa3db0` (≈653 KB) — 36% free of the 1 MB app partition.
  (Grew from ~210 KB pre-BT; the NimBLE host+controller libraries are
  the bulk. Still fits with margin.)
- **`esp32c5` builds too** (verified 2026-12-29): image `0xaa8f0`
  (≈680 KB), 33% of the 1 MB app partition free — the firmware is
  chip-neutral. (Written while the C5 was still the production plan;
  the C6 is now the production bridge per `docs/DEVICES.md` and the C5
  is no longer the target.)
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
  from `sdkconfig.defaults` when `idf.py set-target` runs. Current:
  `esp32c6` + BT + 4 MB flash. **Gotcha learned 2026-12-29:** a plain
  `idf.py build` does *not* pick up new defaults for an option already
  explicitly set in the shared sdkconfig — only `set-target` regenerates
  from defaults. (That is how the 4 MB flash size silently regressed to
  the 2 MB IDF default after a `set-target` round trip; it is now pinned
  in `sdkconfig.defaults`, `2025523`.)
- Flashing/monitoring is **host-side only** (Mac, `/dev/cu.usbmodem*` —
  the sandbox has no USB). The `waiting for download / ERROR: read failed`
  lines on the Mac are a benign re-enumeration artifact.
- The Mac's IDF appears to be 6.1.x (`/Users/doug/.espressif/python_env/
  idf6.1_py3.13_env`). If the Mac build fails on `ble_server` API errors,
  confirm its exact IDF version — the code targets 6.1.1's NimBLE.
- C6 flash size is 4 MB (esptool output confirms; app partition 1 MB —
  plenty of margin now). The pinned 4 MB default is correct for the
  production C6. (If a C5 board with a 2 MB module ever shows up,
  `--flash-size 4MB` would fail at flash time — re-select 2 MB in
  `idf.py menuconfig` on that machine; survives builds, dies on
  `set-target`.)

## Multi-client BLE (2026-12-30)

The bridge now serves **two centrals at once** — the iPhone/iPad app
and the Waveshare ESP32-S3-Touch-AMOLED-1.43 — in preparation for the
display replacing/supplementing the phone as the in-vehicle UI.

What changed in `firmware/components/ble_server/ble_server.c`:

- The single global `conn_handle` + `metrics_subscribed` pair is now a
  `ble_client_t` table sized `CONFIG_BT_NIMBLE_MAX_CONNECTIONS`
  (`conn_handle` + `metrics_subscribed` per slot). The NimBLE host
  connection pool is sized from the same Kconfig value, so the host
  can never track a connection the table cannot hold.
- **GAP events:** connect success → take a slot, then re-advertise
  while `count < MAX` (NimBLE stops advertising the moment a central
  connects); failed connect / disconnect → re-advertise if not already
  advertising (`ble_gap_adv_active()` guard prevents double
  `adv_start`). Subscribe events update the matching slot.
- **`ble_server_notify_metrics()`** fans out
  `ble_gatts_notify(conn_handle, metrics_val_handle)` to **every**
  subscribed slot — each notify re-reads the shared `metrics_latest`
  snapshot through `gatts_access_cb()` on the host task, so all
  clients get the same bytes. Returns `ESP_FAIL` only if ≥1 client was
  subscribed and none were delivered.
- `ble_server_is_subscribed()` = "at least one client subscribed".
- **API note (v6.1.1 NimBLE):** `event->disconnect` is now a struct
  `{ int reason; struct ble_gap_conn_desc conn; }` — the handle lives
  at `event->disconnect.conn.conn_handle` (there is no bare
  `conn_handle` member; the pre-2024-era `conn_handle`/`status` pair
  from older NimBLE docs no longer exists). Also: in this tree the
  `ble_gatts_*` server notify/indicate APIs live in `host/ble_gatt.h`
  (there is no `host/ble_gattc.h`), and `ble_gatts_notify()` is **not**
  deprecated (only `ble_gattc_notify_custom()` /
  `ble_gatts_notify_multiple()` are) — it internally calls
  `ble_gatts_notify_custom(handle, val_handle, NULL)`, which reads the
  characteristic via the access callback.

`sdkconfig.defaults` now pins `CONFIG_BT_NIMBLE_MAX_CONNECTIONS=3`.
The external advice that prompted this suggested `=2`; the generated
`sdkconfig` was already 3 (the IDF default) and the bench build runs
with it, so 3 (its own "headroom for a second round gauge or
reconnect overlap" option) was pinned rather than downgraded. ~1 kB
DRAM per connection on the C6 — negligible against the measured
180–250 KB post-sync free heap.

Build status: **GREEN on both targets.** `esp32c6` (production bridge)
image `0xa3fc0`, 36% of the 1 MB app partition free; `esp32c5`
(kept building for the no-longer-expected C5 hardware) verified in a
scratch copy (`/tmp/hisun-c5-check`) — the shared `firmware/sdkconfig`
targets `esp32c6`.

**Pending bench verification (user, on the Mac):** flash the new
build, then:

1. Connect the phone/iPad first → expect
   `Client connected (handle N, 1 of 3)` and `Advertising as
   "HiSun-MT05"` again.
2. Connect a second central (the S3 AMOLED, or nRF Connect on another
   phone for the bench) → expect `Client connected (handle M, 2 of 3)`;
   advertising stops (table now 2/3 with a slot of headroom left, the
   device would accept a third).
3. Both clients must be receiving the 10 Hz 6-byte notifications.
4. Drop the phone → `Client disconnected … 1 left` + re-advertise; the
   AMOLED keeps streaming; a new phone can reconnect on top of it.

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
2. ~~**Re-verify the binary payload**~~ — **DONE (2026-12-29, binary
   build).** Re-flashed and re-ran the bench; disconnect/reconnect
   verified in the serial log: client disconnect (reason 531 = 0x213,
   the host-encoded HCI 0x13 "remote user terminated" — i.e. the phone
   ended the session) → NimBLE re-advertised within 20 ms → client
   reconnected 5.4 s later, K-Line loop unaffected. Plan Phase 4 is
   now 3 of 4; only the ECU/simulator item remains.
3. **If post-sync free heap is low:** trim via `sdkconfig.defaults` —
   candidates: `CONFIG_BT_NIMBLE_HOST_TASK_STACK_SIZE` (currently 4096;
   raise to 8192 rather than lower it), disable unused GATT/audio
   services, controller buffer pool sizes. Rebuild in the sandbox to
   confirm before re-flashing.
4. **Real K-Line feed (the data-source half of plan Phase 3):** wire
   the `obdii_bridge` poller to `ble_server_notify_metrics()` — the
   struct + 6-byte serialization half is done (`6b402c6`); add battery
   voltage (PID 0x42) to `parameters.json` + `obdii_data_t` so it can
   reach `volt_x10`; define the DTC payload (packed struct, notify on
   change — the DTC char is currently Read-only returning 0x00). Wants
   the MT-05 ECU or a K-Line simulator on the bench.
5. **Production C6 wiring:** replace the placeholder K-Line pins in
   `kline_config.h` (TX=GPIO2 / RX=GPIO3; GPIO2 is a C6 strapping pin —
   re-verify against the XIAO ESP32C6 pinout) with the real wiring on
   the XIAO ESP32C6, then re-run the Phase 4 checklist on the
   production board. (The old "C5 board arrival" item is gone — the C5
   is no longer the target per `docs/DEVICES.md`.)
6. ~~**README roadmap**~~ — **DONE** (BLE phase section added; plan
   Phase 6 now complete).

## Environment gotchas (this sandbox)

- `grep` is aliased to **ugrep** and misbehaves with `-A`/`-B` combos here —
  use `/usr/bin/grep` for multi-line context.
- `idf.py … | tail` masks the real exit code — capture `BUILD_EXIT=${PIPESTATUS[0]}`
  or read `firmware/build-sandbox/log/idf_py_*_output_*`.
- Every Bash call re-sources the EIM activation (the "Added environment
  variable …" noise); source `~/.espressif/tools/activate_idf_v6.1.1.sh`
  explicitly anyway per project CLAUDE.md.
- Long builds: run in background, don't poll the task output file.
