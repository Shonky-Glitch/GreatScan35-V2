# DTC detail and baseline implementation

Checkpoint: `KNOWN_GOOD_DTC_READ_14_OF_14`, commit `9ad147b`. This includes the
working tree that existed before these changes, including the dashboard assets.

## Scope and inspection

The existing implementation already parsed records, retained at most 16 per
module, and rendered a basic module detail view. It discarded the complete
response payload and records beyond that limit. There was no persistent DTC
baseline or confirmed clear request.

- `src/app/greatscan_runtime.cpp`: existing module sweep, `sendReadDtc`, response
  dispatch, JSON transport providers, and existing Preferences trip storage.
- `src/core/dtc.h`, `src/core/dtc.cpp`: DTC report structures and response parsing.
- `src/core/isotp.h`, `src/core/isotp.cpp`: existing 256-byte reassembly, unchanged.
- `src/network/web_dashboard.h`, `src/network/web_dashboard.cpp`: HTTP API and UI.
- `src/core/protocol_types.h`: fixed 14-module identity/access profile, unchanged.

## Records and details

`DtcRecord` retains the three DTC bytes and status byte. `DtcReport` now retains
the complete reassembled response (up to the existing 256-byte transport limit),
availability mask, reported/stored counts, and up to 63 complete records.
`DtcModuleResult` adds the module completion uptime. `DtcScanContext` holds a
random 128-bit session ID, start uptime, optional epoch time, engine RPM/state,
odometer, and both CAN controller states/counters sampled at scan start.

Each record belongs to its enclosing module and scan, providing the short/full
name, bus, request/response IDs, timestamp and session ID without duplicating them
in every record. Wall time is omitted when the ESP32 clock is unavailable; module
timestamps remain identifiable by scan ID and uptime. Missing/stale RPM and
odometer are reported as unavailable, not zero. A zero fresh RPM means stopped;
it does not prove that ignition is on.

The detail view preserves the module cards and shows actual codes, raw record
bytes, raw response, route and scan metadata. Descriptions are always
`Description unavailable`. Status flags use the UDS bit names and returned
availability mask. If any set bit is unsupported, only the hexadecimal status is
shown. API records contain the raw status byte; the browser decodes flags to avoid
repeating long strings in the ESP32 response.

Raw means the reassembled ECU service payload, including its service/subfunction
and availability byte; it is not a CAN frame trace. Malformed payloads and the
latest matched negative response remain visible in the current scan. Intermediate
response-pending messages are superseded by the terminal response. Responses
exceeding the existing ISO-TP capacity still cannot be retained; transport was
deliberately not changed and such failures cannot replace a baseline.

## Persistent baseline

Storage uses the existing Preferences/NVS architecture: namespace
`greatscan-dtc`, blob key `latest`. `StoredDtcBaseline` version 1 contains the
Ford PX2 profile, scan context, each module's names/route/timestamp/count, raw
payloads and a checksum. Decoded records are reconstructed from those payloads.
The format is tied to this firmware's structure layout and profile; incompatible
versions, sizes, routes, malformed records, count mismatches and corrupt blobs
are rejected. No database, filesystem formatting or partition change was added.

A save is eligible only after the complete sweep and successful, untruncated
responses from all 14 modules. Failed or partial scans remain visible in current
results and never write the baseline. Successful saved scans therefore have 14
responding modules and an empty nonresponding list; current JSON explicitly lists
responding and nonresponding modules and keeps error states distinct from zero
DTCs. A negative response counts as a response but not as a successful DTC read.

One NVS blob is replaced through Preferences and read back for validation. The
old key is never removed first, and storage failures never trigger an erase.
The UI reports save failure rather than claiming that the scan was saved.
Only the latest successful scan is retained, keeping NVS usage simple. Saved
viewing uses `GET /api/dtc/saved/latest`, survives device restarts, and cannot
initiate a scan or clear. BACK restores the current results.

## Clearing gate

No confirmed PX2 clear request exists in this repository. No clear service,
groupOfDTC, selected-module write, automatic rescan, or before/after comparison
was implemented. Clear All was not added. There is no new write API or ECU clear
command, so selecting any module is read-only.

Before Stage 3 can proceed, capture and validate a successful selected-module
clear with a trusted diagnostic tool: the exact request bytes (including any
groupOfDTC), selected module, bus and physical request/response IDs, access/session
preconditions, ECU positive/negative/pending responses, timing, and subsequent
read using the proven `19 02 8F` request. A generic UDS clear request is not proof
of the required PX2 sequence. Additional security/write/reset services still
require the separate approval described in the original request.

## Verification and remaining vehicle checks

Firmware builds were run after record retention, module details, baseline
storage, and final integration; all passed. The final `esp32-can-x2` build uses
56,288 bytes RAM (17.2%) and 836,881 bytes flash (25.0%). Native regression tests,
DTC UI tests, web-app contract checks and `git diff --check` passed.
Tests cover raw retention, 63 records, oversized
and malformed payloads, status availability masks, baseline corruption, missing
modules, route/count mismatches, and the existing decoder/ISO-TP/trip behavior.
`tests/dtc_ui.mjs` exercises the actual dashboard script with a mock DOM/API;
`tests/web_app_contract.ps1` checks existing local web connection contracts.

Comparison against the checkpoint confirms CAN initialization, module IDs,
session/access logic, scan scheduling, ISO-TP, and live gauge decoding/polling are
unchanged. The diagnostic read request remains `19 02 8F`.

No firmware was uploaded and no vehicle clear was attempted. On-device checks
remain: repeat the KOEO 14/14 scan, compare details/raw data with the diagnostic
capture, restart and reopen the saved scan, then perform an incomplete read to
confirm the good baseline remains. Flash write/power-loss behavior and iPhone
rendering have not been validated on physical hardware in this session.

Changed files: the five runtime/core/dashboard files listed above, new
`src/core/dtc_baseline.h`, `tests/native_smoke.cpp`, new `tests/dtc_ui.mjs`,
`tests/web_app_contract.ps1`, and this report.
