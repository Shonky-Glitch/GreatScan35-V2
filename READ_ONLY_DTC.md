# GreatScan PX2 read-only DTC reader

The read-only diagnostic package from the user-supplied `GreatScan35-V2-DTC`
output folder was merged into this PlatformIO project on 14 October 2026. The
package folder remains unchanged. This integration also adds the 5B OBD page
while preserving the current gauge layout, page arrows and Drive DPF cards.

## Start here

The supplied project already has a Ford UDS scan and an ESP-NOW display. This
version adds generic OBD diagnostics and diagnostic CAN frame capture to that base.
The current configuration still uses the wireless display and has the phone
dashboard disabled. **USB serial is available for all new functions.** Existing
3.5-inch display firmware continues to operate the original Ford scan. The updated
5B display provides OBD DTC at page 8/10; generic OBD results are also available over
serial and the optional phone dashboard. The phone dashboard remains disabled.

On the 5B, tap READ OBD and confirm START READ. The category button cycles
STORED, PENDING and PERMANENT. Select an ECU row for CODES, RAW and CONTEXT;
scroll vertically for more entries. STOP SCAN cancels either diagnostic scan.
Viewing a page only queries retained state, and scans are not started on boot.
Both Autosport and 5B firmware must be updated for these controls.

The RANGER/GENERIC button on the OBD overview opens the vehicle-mode selector.
Select GENERIC before connecting another make. The setting is saved for startup;
Generic mode disables all Ford wake/discovery/session/gauge requests, parks CAN2,
and permits only requested CAN1 OBD 03/07/0A fault reads, 09/02 VIN reads and their transport flow control.
It supports standard 11-bit/500 kbit/s CAN only. Ranger is the initial default
when no setting is saved. Mode changes stop scans and clear OBD RAM results while
preserving Ranger trips and the saved Ford baseline. The screen shows generic
reference descriptions; missing or manufacturer-specific definitions are not
substituted with Ford meanings. Source and MIT attribution are in `data/README.md`.

1. Open this folder as a PlatformIO project and build `esp32-can-x2`.
2. Retain a known-good firmware/project copy before an eventual device upload.
3. Open the USB serial monitor at 115200 baud with newline termination. In
   PlatformIO Monitor, enable local echo if useful; it is off by default.
4. For vehicle testing, park, apply the parking brake, select Park/Neutral as
   appropriate, switch ignition on and keep the engine off. Use suitable battery
   support for a long test. Allow the existing gateway discovery to complete.
5. Enter a command below. There is no automatic scan on boot.

| Command | Action |
| --- | --- |
| `dtc ford` | Read the existing 14-module Ford profile using `19 02 8F`. |
| `dtc obd` | Read Mode 03, 07 and 0A on CAN1, retaining each responder separately. |
| `vin read` | Read the 17-character VIN using CAN1 OBD 09 02 in either profile. |
| `vin status` | Show VIN read state, last returned VIN and source CAN identifier. |
| `dtc status` | Show progress and raw-log overwrite count. |
| `dtc cancel` | Stop new DTC requests; retain completed results and the saved Ford baseline. |
| `dtc results` | Export current Ford and OBD results after a scan has ended/cancelled. |
| `dtc log` | Export the latest scan's bounded CAN frame trace. |
| `vehicle generic` | Select and save the idle Generic OBD profile. |
| `vehicle ranger` | Select and save the existing Ford dashboard/module profile. |
| `vehicle status` | Show selected profile, active CAN controllers and last CAN1 TX uptime. |

Run one fault scan or VIN read at a time. Save results and the frame log **before starting another
scan**, which starts a new trace. Serial exports are delimited by
`DTC_EXPORT_BEGIN` / `DTC_EXPORT_END`. Lines beginning `DTC_UDS`, `DTC_CODE`,
`DTC_OBD`, and `DTC_FRAME` are diagnostic output; ordinary existing CAN log lines
can be interleaved. `DTC_FRAME` columns are sequence, uptime_ms, bus, direction,
hex_CAN_ID, DLC, and hex_data. Export headers identify the trace kind, generation,
start uptime, dropped frames, and current Ford/OBD scan start uptimes.
`dtc cancel` also stops an export; an export without serial progress for 10 seconds
releases its scan lock. Only captures ending with `DTC_EXPORT_END` are complete.

All requests are reads or required transport/session traffic. In Ranger mode,
the existing gateway/BdyCM discovery, diagnostic-session control and tester-present
messages still run. Cancellation does not stop those established Ranger background
functions. Generic mode suppresses them and does not wait for Ford access readiness.
No Mode 04, UDS 0x14, security unlock, ECU reset or write command was added.
Clearing remains deferred until read validation and explicit user confirmation.

## Components and compatibility

- `src/core/obd_dtc.*`: driver-independent OBD decoder and asynchronous scan
  engine. Uses a send callback and caller-supplied time. It has no Arduino,
  TWAI, SPI, MCP2515, UI, or filesystem dependencies.
- `src/core/isotp.*`: shared bounded Classic CAN reassembler. Checks SF/FF
  lengths, rejects impossible/oversized first frames, checks sequence numbers
  including rollover, rejects interrupted transfers and short intermediate CFs,
  and reports expiration. The capacity stays at 256 bytes to preserve existing
  Ford storage and display packet formats.
- `src/core/dtc.*`: existing Ford `59 02` parser, status decoding and raw payload
  retention. Status interpretation uses the returned availability mask.
- `src/core/diagnostic_trace.h`: 512-frame RAM ring for diagnostic RX, TX and
  failed TX attempts, including flow control and negative/pending replies.
- Runtime adapters connect these components to the original CAN drivers and
  scheduler. OBD reads reserve the PCM/TCM response range while session upkeep
  continues. CAN2 discovery and GWM/IPC maintenance retain their original code.

The CAN1/CAN2 initialization, pin assignments, bitrate, MCP oscillator setting,
14-module routing profile, GWM default session, IPC extended session, BdyCM wake,
Ford DTC request, baseline format, and display/Android source are preserved.
Existing CAN2 RX filtering now also rejects remote/error frames before decoding.

OBD uses functional request ID `7DF`, accepts standard 11-bit responses `7E8` to
`7EF`, and sends flow control to each responder's physical ID (`response - 8`).
PCM and TCM names come from the existing project; other responses keep a neutral
OBD-responder label. There is one reassembler per responder, so simultaneous
multi-frame replies do not mix. CAN2 OBD, CAN FD, extended addressing and 29-bit
OBD are outside this implementation.

The OBD CAN payload format is positive-service, DTC-count, then two bytes per
code. It is not treated as an ELM-formatted text response. Modes are distinct:
03 = stored, 07 = pending, 0A = permanent. No UDS status byte or Ford failure-type
suffix is invented for these two-byte codes. Invalid counts do not become a
successful empty result. Trailing zero-filled slots are accepted.

Default OBD timing: 750 ms initial responder collection, 350 ms inter-frame
timeout, 5 s after response-pending, and a 10 s absolute limit per mode. OBD flow
control advertises 5 ms STmin with unlimited block size. A 50 ms inter-mode gap
and 400 ms post-OBD/cancellation cooldown help drain late traffic. No retry flood
or unsupported-service fallback is performed.

Ford responses distinguish access failure, malformed/oversized/incomplete
transport, failed transmit, response-pending timeout and decoded negative
responses. Unrelated service/subfunction responses are ignored. The established
`19 02 8F` status mask is retained; it is not a request for every possible status
bit. NRC 11/12/31 means that this read is unsupported/out of range; 7E/7F means
it is unavailable in the current session. Neither proves a module has no faults.

## Logs, results and limits

The frame trace records diagnostic response IDs for the configured modules and
OBD responders, plus transmissions during the scan. It is **not a full-bus
recorder**. It includes queued TX acceptance/failure, which does not by itself
prove a frame was acknowledged on the physical bus.

The trace is bounded and volatile. After 512 frames, the oldest frames are
overwritten and the exact overwrite count is exposed in exports. If the count is
nonzero, the exported frame trace is partial. Full successful service payloads
are separately retained in the current module/mode results up to 256 bytes.
Larger replies are marked overflow, never zero faults; raw first frames remain
in the trace subject to its retention limit. Uptime values and trace generations
restart on reboot; keep each test's serial capture as a separate file.

The existing persistent Ford baseline is still replaced only after an eligible,
complete 14-module successful scan. OBD scans, cancelled scans and failed reads
cannot replace it. OBD results and frame traces are RAM-only. Existing Ford
description references are retained; no unverified generic descriptions are
invented.

## Optional phone dashboard

When `ProjectConfig::kEnablePhoneDashboard` is enabled, the DTC page includes
OBD read/stop controls and a trace download link. The supplied display-oriented
setting is retained as `false`; changing Wi-Fi operating mode is a separate
configuration choice and should be checked with the wireless display.

| Endpoint | Purpose |
| --- | --- |
| `POST /api/dtc/scan` | Existing Ford scan. |
| `GET /api/dtc/status` | Existing Ford results, plus NRC name and unsupported flag. |
| `GET /api/dtc/saved/latest` | Existing saved Ford baseline. |
| `POST /api/dtc/obd/scan` | Start generic OBD; 202 accepted, 409 busy/unavailable. |
| `GET /api/dtc/obd/status` | Per-ECU, per-mode states, codes and raw payloads. |
| `POST /api/dtc/cancel` | Idempotently stop an active diagnostic scan. |
| `GET /api/dtc/trace.csv` | Snapshot of the latest bounded diagnostic frame log. |

GET endpoints never initiate vehicle reads. Refreshing a page does not start a
scan. The existing `/api/trip/reset` only resets the local trip computer and is
unrelated to vehicle fault clearing.

## CAN_Commander source inspection

Inspected public revision
[`6079fe05d5a340b445317e89998d78b390e90a62`](https://github.com/MatthewKuKanich/CAN_Commander/tree/6079fe05d5a340b445317e89998d78b390e90a62).
The public current app is a Flipper GUI/UART client. Its DTC menu sends `dtc_all`
to separate firmware; dashboard helpers such as `dashboard_parse_obd_dtc_line`
and `dashboard_obd_dtc_add_unique` parse/display text. A complete reusable ESP32
DTC request engine and ISO-TP implementation were not found in that checked
source tree. The legacy Arduino sketches do not supply that missing engine.

No project-wide license grant was found. The bundled legacy MCP2515 library has
its own MIT license, which does not license the surrounding application. No
CAN_Commander application code was copied into this project. The new components
were independently implemented using the existing GreatScan integration points.

Protocol cross-checks: [python-OBD CAN framing](https://github.com/brendan-w/python-OBD/blob/master/obd/protocols/protocol_can.py),
[Linux ISO-TP documentation](https://docs.kernel.org/networking/iso15765-2.html),
[UDS ReadDTCInformation reference](https://github.com/pylessard/python-udsoncan/blob/master/udsoncan/services/ReadDTCInformation.py).
These are references, not linked or copied dependencies.

See `DTC_TEST_PLAN.md` for bench/vehicle acceptance checks and `DTC_VALIDATION.txt`
for verification performed on this deliverable. No vehicle validation is implied
by a successful compilation or simulated test.

## Description references

The description database contains 990 Ford base references, six exact Ford
failure-type references and 9,248 generic descriptions. Ford results prefer an
exact reference before falling back to a base description; generic OBD remains
generic-only. Raw codes/status are retained, and no entries are marked as
vehicle-confirmed. See [sources and lookup priority](data/README.md).

Built and uploaded to Autosport COM8 and 5B COM6 on 3 November 2026, with flash
hashes verified. Native tests checked all 65,536 base-code encodings, every CSV
entry, exact failure types, lookup priority, generic isolation and malformed
CSV rejection. Both display diagnostic suites passed. Status-only USB checks
reported Ranger, both CAN controllers started, Ford/OBD not scanned, and VIN not
read. No vehicle diagnostic read was initiated for this update. Backups and
build/upload/status logs are in `.pio/pre-dtc-reference-details-2026-11-03/`.

## VIN on the 5B

READ VIN appears below both DTC lists. The Link page displays the last explicitly read VIN in full. This uses standard OBD Mode 09 PID 02 in Generic and Ranger mode on the supported 11-bit/500 kbit/s CAN1 link; unsupported protocols/vehicles report a read status. It does not infer the profile or decode vehicle details. VIN values are RAM-only, cleared on a new read, profile change or Autosport reboot, and hidden on screen when the radio link is lost. Re-read after moving to another vehicle. A saved Ford scan has no stored VIN association. Separate ECU transports prevent mixed replies, and different valid VINs produce a conflict status rather than selecting one.
