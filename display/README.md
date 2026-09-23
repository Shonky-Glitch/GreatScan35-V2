# GreatScan Waveshare dashboard

Native 480 x 320 dashboard for the Waveshare ESP32-S3 3.5-inch ST7796 board.
The original `waveshare-ui` display reset sequence, pins, rotation and touch
calibration are retained. The sibling project remains untouched.

## Navigation

Four tabs fit along the bottom. Drag that strip sideways to reveal the other
tabs, then tap a tab to open its gauge screen. Drag the gauges sideways to see
additional readings; there are no numbered subpages or next/previous buttons.

- **Drive:** speed, RPM, boost (psi), ATF temperature, coolant and remaining
  fuel in the main cards, with selector/engaged gear and odometer below.
- **Trip:** entering from another tab opens Trip A. Tap Trip again to alternate
  A/B. Both have independent persistent distance, elapsed/moving time, fuel,
  average economy, average moving speed, estimated range and peaks. Instant
  economy is shown below, with L/h at low speed.
- **Engine:** load, MAP, barometric pressure, MAF, throttle, intake/intercooler
  temperature, runtime, module voltage, coolant, RPM and boost.
- **Battery:** Century voltage/current/SOC/temperature/connection plus starter
  voltage/SOC/current/temperature and PCM voltage. Negative Century amps indicate
  discharge.
- **Fuel/DPF:** fuel rate/level/remaining, actual/desired rail pressure, fuel
  temperature, DPF soot load, both EGTs, commanded EGR and EGR error.
- **Trans:** engaged/commanded gear, range and sport/manual selector inputs,
  output shaft speed, ATF temperature, sensor/supply voltage and TCM speeds/RPM.
- **Vehicle:** odometer, outside/ambient temperatures, distance with MIL on,
  distance since clearing, dimmer, starter readings, steering and CAN2 status.
- **DTC:** current or saved scan results, all 14 modules, decoded records and
  descriptions, source labels, status flags, raw replies and scan context.
- **Steering:** animated steering-wheel angle from PSCM 3302.
- **Reference:** all duplicate PCM/TCM reference readings from the web dashboard.
- **This Drive:** current-drive totals and peaks, automatically restarted with
  the engine-running transition, independently of Trip A and Trip B.
- **Link:** CAN2/IPC status, Century connection, dimmer and GWM/IPC presence.

To reset the selected trip, tap its reset control, then hold the confirmation
for two seconds. The other trip and This Drive are kept. Trip A and B are saved
to separate NVS keys once per minute while running, on engine stop and reset.
The existing Trip A storage format is retained. Trip B starts at zero if no
saved record exists; sudden power removal can lose the last unsaved interval.

DTC scan initiation requires the on-screen confirmation. It calls the same
read-only scan engine as the web app, preserving its module access and successful
baseline rules. No code-clearing action exists. Viewing results does not start
CAN scans. Saved results retain their recorded context and are identified as saved.

Gauge cards are 100 pixels tall; the repeated section subtitle was removed
to reclaim its space. The Trip tab itself indicates Trip A or B.

Gauge and tab strips are composed in a reusable 480 x 21 RGB565 buffer before
transfer to the panel. Gauge artwork is cached in small per-card four-bit indexed
sprites, with a separate tab-strip cache with an exact RGB565 palette; scrolling copies the visible region,
while only changed readings are rerendered. Buffers fall back to direct drawing
if allocation fails. The display SPI clock is 40 MHz, with touch dropout
filtering and gesture direction locking. DTC text lists still scroll vertically.

Missing/stale values show `--`; a telemetry interruption over two seconds clears
all gauges. DTC results instead retain their explicit stale/link-lost label.
The dash-dimmer signal reduces the backlight at night.

## Build and upload

From the repository root:

```sh
pio run -e esp32-can-x2
pio run -d display
pio run -e esp32-can-x2 -t upload --upload-port COM8
pio run -d display -t upload --upload-port COM9
```

Confirm the actual ports. Both units need the matching protocol-v2 firmware.
`ProjectConfig::kEnablePhoneDashboard` is false, pausing phone Wi-Fi/web service.
Set it true to restore the existing phone app alongside the display link.
The ignored `include/greatscan_local.h` remains necessary for Century pairing.

## Transport and verification

ESP-NOW uses channel 1. Versioned snapshots are fragmented into frames below
250 bytes, with CRC32, boot nonce, sequence and validity masks. Only complete,
validated snapshots become visible; partial packets cannot refresh old data.
The receiver binds to its first sender until restart. Controls are unicast back
to that sender and bound to its current boot. Stop-and-wait retries carry the
same request ID; the Autosport returns the cached result without performing a
reset or starting a scan twice. Commands execute in the main loop, never in the
Wi-Fi callback. The first valid control client binds until the Autosport restarts.
Broadcast telemetry and controls are unencrypted; CRCs detect corruption, not
sender spoofing. No Bluetooth credentials are transmitted.

Host tests cover corrupted/partial/reordered packets, stale data, wrapping
sequence/time counters, action retries and independent Trip A/B reset/restore.
Both firmware builds pass and the expanded firmware has been uploaded to COM8
and COM9. Receiver sequence numbers advanced while Century replies increased
from 31 to 41 frames (13.26 V, 0 A, 22 C, 94%). Visual/gesture acceptance, a
vehicle DTC scan and an extended road test remain to be completed.

Pre-display restore tag: `KNOWN_GOOD_CENTURY_BLE_WEB_2026_09_23`.
See `../RESTORE_POINT.md`. The original Waveshare known-good binary is also
retained locally in `.pio/restore-century-web-2026-09-23/` at the repository root.
