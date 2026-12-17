# Stationary DTC test plan

## 1. Retain and observe the baseline

- Keep the supplied ZIP and your known-good firmware. Record the actual board,
  vehicle model year/engine, ignition state and power supply used for each test.
- With the original firmware, record CAN1/CAN2 reception, GWM/IPC access and the
  existing Ford scan results. Save a trusted scanner's per-module report.
- Keep the vehicle stationary, ignition on, engine off, parking brake applied.
  Do not run this diagnostic validation while driving. On a bench, use a fused,
  current-limited supply and the established CAN wiring/termination; do not add
  termination blindly to an already terminated vehicle bus.
- A trusted scanner should perform its comparison separately, so two diagnostic
  clients are not competing for the same response IDs or session state.

## 2. Offline regression tests

Run `run_native_tests.ps1` with a C++17 compiler on Windows, or
`run_native_tests.sh` on a host with `c++`. Windows also accepts a Zig compiler:

```powershell
./run_native_tests.ps1 -Cxx C:/path/to/zig.exe -CxxArgs @('c++','-target','x86_64-windows-gnu')
node tests/dtc_ui.mjs
node tests/obd_ui.mjs
./tests/web_app_contract.ps1
pio run -e esp32-can-x2
```

The new native suite exercises mode/count parsing, empty/invalid/oversized
responses, interleaved ECUs, wrong service/late response rejection, flow-control
addressing, sequence rollover, malformed frames, inter-frame and pending timeouts,
millisecond rollover, transmit failures, cancellation and trace overwrite counts.
It checks emitted OBD traffic against the read/flow-control allowlist.

## 3. Simulator/bench CAN tests

Use a separate CAN responder with the board's existing 500 kbit/s setup. Capture
both sides. Send only test replies to requests actually observed.

| Test | Stimulus and expected result |
| --- | --- |
| Stored DTC | After `7DF: 01 03 00 00 00 00 00 00`, reply `7E8: 04 43 01 01 33 00 00 00`. PCM stored result is P0133. |
| Empty result | Reply `7E8: 02 47 00 00 00 00 00 00` to Mode 07. Pending result is explicitly no DTCs. |
| Unsupported | Reply `7E8: 03 7F 0A 11 00 00 00 00` to Mode 0A. Permanent result is unsupported/serviceNotSupported, not zero faults. |
| Two responders | During Mode 03 send FFs from both 7E8 and 7E9. Check separate FCs to 7E0/7E1 and independent results. |
| Multi-frame | Send `7E8: 10 0A 43 04 01 33 02 18`; after FC, send `21 C2 53 01 01 00 00 00`. Expect P0133, P0218, U0253, P0101. |
| Sequence fault | Replace CF sequence 21 with 22. Expect malformed transport, not a partial valid code list. |
| Missing CF | Send a valid FF then no CF for more than 350 ms. Expect transportTimeout. |
| Too large | Send FF length 257 (`11 01 ...`). Expect overflow and FC overflow (`32 ...`) to the physical ID. |
| Pending then success | Send `03 7F 03 78 ...`, followed within the pending window by a valid Mode 03 reply. Expect final result to replace the pending state. |
| Endless pending | Keep sending matching NRC 78. Per-mode absolute bound must end it at 10 s. |
| No response | Leave a responder silent. Expect noResponse, never noDtcs or unsupported. |
| Cancel | Enter `dtc cancel` during a multi-frame read. No new DTC requests or FCs should be generated for that cancelled scan. Background sessions continue. |
| No transmit | Force the send callback/controller to reject a diagnostic request or FC. Expect transmitFailed; do not report a clean module. |

For the existing Ford path, reply on the actual configured module route to
`03 19 02 8F 00 00 00 00`. Example service payload:
`59 02 CA C2 53 87 0A` (single frame `07 59 02 CA C2 53 87 0A`) must display
U0253:87, availability CA, and raw status 0A with supported flags.
Use the existing access sequence to reach GWM/IPC; do not bypass or invent it.

Inspect every diagnostic TX: newly added OBD traffic must be only Mode 03/07/0A
requests and ISO-TP FC. Existing traffic may include 10, 3E, 01, 22 and 19.
No Mode 04, UDS 14, 11, 27 or write services should appear as a result of these
new controls. Check service position after the ISO-TP PCI; an ID or data byte
that happens to equal 14 does not mean a clear service was sent.

## 4. Vehicle ignition-on validation

1. After upload, confirm the original CAN1/CAN2, gateway discovery, display and
   session behaviour. Stop if those regress; retain logs and restore the known
   working build before further diagnosis.
2. Run `dtc obd`. Check each category against the trusted tool. A vehicle may
   not support Mode 0A or may not have a responder at every address. Record that
   fact without interpreting silence as an empty fault memory.
3. After completion run `dtc results` and `dtc log`, saving the complete serial
   capture. Verify scan type, IDs, times, negative replies and dropped-frame count.
4. Run `dtc ford` or the existing display's full-scan control. Compare all 14
   module outcomes, three-byte Ford codes, status masks and raw responses with
   the baseline. Record absent/unsupported modules explicitly.
5. Export before starting another scan. Ensure an error/partial/cancelled scan
   leaves the previous saved Ford baseline intact. Reboot and verify the saved
   baseline still loads. OBD results and frame logs are intentionally volatile.
6. Repeat a read to confirm stable results. Check reception/timeouts and GWM/IPC
   operation after scans. Do not manufacture vehicle faults by disconnecting
   safety-related modules; use the simulator for failure cases.

## Acceptance and deferred clearing

Accept the read stage only after agreement with the trusted scanner on supported
services, clear identification of unsupported/no-response/error outcomes, intact
GWM/IPC sessions, usable raw evidence, and successful cancellation/baseline checks.
Any trace with dropped frames must be labelled partial. Larger-than-256-byte
responses require a separately designed storage/display expansion before they
can be claimed complete.

Clearing is not part of this build. A future clear implementation requires both
validated reads and the user's explicit confirmation, followed by verification
of the selected module's actual clear request and response. No clear-all shortcut
or automatic clear-after-read is authorized here.

## VIN acceptance

1. Connect a supported 11-bit/500 kbit/s CAN vehicle and turn ignition on. After fault scans finish, use READ VIN on each DTC page; confirm the full 17-character VIN agrees with the vehicle label.
2. Confirm the same VIN appears in full on Link as VIN / LAST READ. Compare Ford and Generic mode reads on the Ranger; profile changes should clear the prior VIN before the next read.
3. With no responding vehicle, verify a no-response/failure status replaces the old VIN. Test unsupported responses where available. A fault scan started during a VIN read should be refused, and STOP SCAN should cancel an active VIN read.
4. Switch profile, restart the Autosport or begin a new VIN read and verify the previous VIN clears. Disconnect ESP-NOW and verify the screen hides the cached VIN. Move to another car and explicitly read again; no automatic profile selection or historical Ford-baseline association is provided.

Bench/software checks exercise the standard request, transport, conflicts, failures, cache clearing, both controls and the Link card. Actual VIN content and vehicle-specific support still require these ignition-on vehicle checks.
