# GreatScan 3.5 V2

Ford Ranger PX2/PX3 live-data and read-only diagnostic firmware for the Autosport Labs ESP32-CAN-X2.

## Waveshare display branch

This branch adds the ESP-NOW touchscreen dashboard in [`display/`](display/README.md),
with scrolling tabs, all existing gauges and DTC features, and independent
persistent Trip A/B. Phone service is paused by default; its source is retained.

The 1024 x 600 Waveshare 5B application is in [`display5/`](display5/README.md).
It provides all dashboard views, Trip A/B controls, steering and read-only
DTC views over the same ESP-NOW link, with rounded coloured gauge readings
and fixed left/right page buttons around the current page label.
Its ten-page navigation starts on DIAL GAUGE, with eight selectable gauge positions across two swipe panels and colour-banded needle dials,
the Ford DTC view and retained VIN display. Hold a DIAL GAUGE tile to choose its reading and dial/card style; the other page layouts stay compact. The separate OBD DTC page is removed.
MENU also offers persistent warning history, adjustable boost bands and
full-to-full fuel calibration. The Autosport's read-only standard OBD fault
reads, VIN reads and vehicle-mode selection remain available through USB commands; see [READ_ONLY_DTC.md](READ_ONLY_DTC.md).
The standalone hardware/UI foundation remains in `Waveshare_5_UI_Base/`.

## V2 scope

- CAN1: ESP32-S3 TWAI, GPIO 7 TX / GPIO 6 RX, fixed 500 kbit/s.
- CAN2: MCP2515, CS 10 / SCK 12 / MISO 13 / MOSI 11 / IRQ 3, 16 MHz crystal, fixed 500 kbit/s.
- Explicit module routing. PCM and TCM use CAN1; the 11 proven CAN2 module routes are stored in `protocol_types.h`.
- CAN2 uses the vehicle-proven gateway discovery handshake: functional `7DF / 22 C104` three times with response windows, a 1.45-second delay, a fourth `C104`, a 2.16-second delay, then functional `7DF / 22 0202` with replies accepted from any standard CAN ID.
- GWM `716 -> 71E` and IPC `720 -> 728` are polled only after their functional `62 02 02` response is observed. Physical sessions and TesterPresent messages are never used as the initial discovery method.
- Missing targets are retried with functional DID `0202`; if both targets go silent, the complete C104 gateway handshake runs again.
- BdyCM `726 -> 72E` remains on CAN1 behind its proven `7DF / 22 C104` access sequence and default session `10 01`. Confirmed battery DIDs `4028`-`402B` provide state of charge, temperature, voltage, and current.
- At most one outstanding diagnostic request on each CAN bus.
- The Diagnostics page performs a one-shot, read-only DTC scan over the fixed 14-module Decoding 2000 PX2 access profile. It sends only the captured physical UDS request `19 02 8F`, reuses only the confirmed BdyCM/GWM/IPC sessions above, and reports positive replies, negative replies, malformed replies, and no-response results separately.
- DTC results retain the raw three-byte DTC plus status byte. Standard codes and confirmed/pending status bits are formatted locally. Flash-resident Ford/generic references include exact failure-type descriptions where available; unknown entries show `Description unavailable`. See [description sources and coverage](data/README.md).
- Boost/MAP has priority when its 100 ms poll is due; background readings retain their per-bus round-robin order and get a turn between priority polls under load. ESP-NOW gauge snapshots are sent every 100 ms. Existing request timeouts and session/diagnostic work can extend the actual boost interval.
- Bounded, timeout-protected ISO-TP reassembly.
- Functional discovery recognizes both ISO-TP single and first frames and sends physical flow control for multi-frame positive responses.
- Only confirmed, scaled gauges from Decoding 2000's availability catalogue are polled. The former PCM raw test DIDs remain removed. FCIM blower-speed DID `9938` and heater/blend-door DID `9B03` are intentionally excluded.
- Confirmed proprietary gauges include 15 PCM DIDs (`03DC`, `03F5`, `03F6`, `051C`, `0522`, `0579`, `1505`, `1E1F`, `DD05`, `F405`, `F40C`, `F40D`, `F40F`, `F446`, `F45E`), 10 TCM DIDs (`1505`, `1E12`, `1E18`, `1E1B`, `1E1C`, `1E1D`, `1E23`, `F40C`, `F40D`, `F442`), IPC odometer `404C`, IPC corner-lamp/dash-illumination state `61A5`, PSCM steering angle `3302`, and the four BdyCM battery DIDs.
- TCM DID `1E1C` supplies confirmed ATF temperature; `1E1D` remains displayed separately as transmission-fluid temperature-sensor voltage.
- The phone dashboard's six permanent driving cards are high-resolution speed, RPM, boost, selector/engaged gear, coolant temperature, and calculated fuel remaining for the configured 80 L tank. ATF temperature and IPC odometer sit directly below them, with CAN2/IPC state underneath. The Vehicle page includes a live top-view steering graphic, and the confirmed corner-lamp state automatically selects a darker night theme.
- Tabbed phone sections contain Trip, Engine, Fuel/DPF, Transmission, Vehicle, and confirmed duplicate/reference signals.
- The trip computer provides an automatically reset This Drive record and persistent, independently reset Trip A and Trip B. All include distance, time, fuel used, average economy, average moving speed, estimated range, and peak boost/EGT/coolant/rail pressure. Trip A and B are checkpointed to separate NVS keys once per minute while running and when the engine stops.
- Phone dashboard at `http://192.168.8.1/`.
- iPhone/iPad Home Screen support with a standalone manifest, safe-area layout, and a dedicated touch icon. In Safari, open `http://192.168.8.1/`, tap **Share**, then **Add to Home Screen**.
- Live status and DTC responses are explicitly marked `no-store`. If the ESP becomes temporarily unreachable while the dashboard is open, it shows `Waiting for GreatScan 3.5` and resumes automatically through the existing polling loop.
- Measurements expire instead of remaining falsely live after CAN traffic stops.

## Intentionally excluded

- DTC clearing.
- Automatic bitrate probing.
- Automatic bus switching.
- Automatic or unconfirmed module sweeps outside the fixed PX2 profile.
- Automatic or unrestricted DID sweeps.
- BMW and Toyota manufacturer diagnostics.

## Removed Century auxiliary battery

The Century battery is no longer installed. Its Bluetooth monitor is disabled
with `ProjectConfig::kEnableCenturyMonitor = false` to prevent searches for the
absent battery from interrupting the ESP-NOW screen link. Century gauges,
connection indicators and charge warnings are removed from the dashboards.
The car's starter-battery voltage, charge, current and temperature remain.
Legacy telemetry IDs and saved-settings slots are retained for compatibility.

## First build

Open this folder in VS Code with PlatformIO. Select `esp32-can-x2` and run **Build** only. Do not upload until the build succeeds and the configuration has been reviewed.

The access point defaults are in `include/project_config.h`. Change the password before regular use.

## Host smoke test

From a shell with `g++` available:

```sh
./run_native_tests.sh
```

## VIN read on the 5B

Tap READ VIN below the Ford DTC list with ignition on. The standard CAN1 OBD 09 02 request works in either selected profile where the vehicle supports it. The full returned VIN appears on the Link page as VIN / LAST READ. Fault scans and VIN reads are serialized. The last VIN is held in RAM, cleared on a new read/profile change/reboot, and hidden during link loss; re-read when connecting another vehicle. Saved Ford fault scans are not associated with this VIN. USB `vin read` and `vin status` offer the same function. See [read-only diagnostics](READ_ONLY_DTC.md) and [5B controls](display5/README.md).
