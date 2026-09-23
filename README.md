# GreatScan 3.5 V2

Ford Ranger PX2/PX3 live-data and read-only diagnostic firmware for the Autosport Labs ESP32-CAN-X2.

## Waveshare display branch

This branch adds the ESP-NOW touchscreen dashboard in [`display/`](display/README.md),
with scrolling tabs, all existing gauges and DTC features, and independent
persistent Trip A/B. Phone service is paused by default; its source is retained.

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
- DTC results retain the raw three-byte DTC plus status byte. Standard DTC codes and confirmed/pending status bits are formatted locally; descriptions remain unavailable rather than being guessed.
- Due requests are scheduled round-robin on each bus, with fast driving values and slower reference values assigned different polling periods.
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

## Century Lithium Pro Bluetooth monitor

The Vehicle tab includes a separate C12-100XLi+ auxiliary-battery section with
voltage, current, temperature, charge percentage and connection status. The existing
Ford starter-battery gauges are independent of this monitor. The Android WebView
app displays the same updated dashboard without an APK change.

Copy `include/greatscan_local.example.h` to the Git-ignored
`include/greatscan_local.h` and set the battery address and address type there.
An empty address (or missing local header) disables BLE startup. The tested
battery's settings remain in the local header on the original development PC.
Close/disconnect the Century phone
app and nRF Connect before using GreatScan with the battery.

The BLE worker connects in the background, enumerates the battery's services and
characteristics as Android does, subscribes to FFE1 under FFE0, and
sends the captured live-data request once per second. Failed connections retry
after 15 seconds; no valid live replies for 15 seconds triggers a reconnect.
All four measurements expire after 5 seconds without valid live replies.
Disconnects clear all values immediately. BLE operations do
not run in the CAN/dashboard loop.

CRC-16/MODBUS validates the 55-byte live responses. Voltage uses the observed
little-endian millivolt field at offsets 15–16, consistent with the Century app.
Charge percentage uses byte 33 of the live packet, matching the app's Basic Info
screen. The standard 180F/2A19 characteristic remains at 100% under load even when
the app shows less, so it is not used. Current is signed 32-bit little-endian milliamps
at offsets 17–20; negative is discharge. Four simultaneous app-screen/packet
matches verified -1.168 A, -1.202 A, -15.328 A and -92.638 A during microwave testing.
Temperature bytes at offsets 49–52 tracked the app from 22 to 23 degrees C.
The temperature gauge is available only when all four agree and the byte is
below 128: individual sensor/aggregation roles and sub-zero encoding remain
unverified. Positive current is decoded but has not been compared with a charging
test. Individual cell voltages remain excluded.
Only the captured live-data request and notification subscriptions are written;
the monitor does not replay the app's clock-setting or other configuration commands.

The host protocol tests replay all 74 original complete captured responses and
five app-verified current/temperature samples, and cover current sign, temperature validity,
CRC corruption, notification fragmentation, resynchronisation and expiry. Firmware
build and host tests do not establish hardware compatibility on their own.
The first COM8 board test received CRC-valid live replies (13.25 V, 0.000 A,
22 C and 95% SOC). Full GATT enumeration resolved the initial UUID-specific
discovery failure. Reconnect behaviour, dashboard viewing and Wi-Fi/CAN
coexistence under vehicle traffic still require hardware testing.

## First build

Open this folder in VS Code with PlatformIO. Select `esp32-can-x2` and run **Build** only. Do not upload until the build succeeds and the configuration has been reviewed.

The access point defaults are in `include/project_config.h`. Change the password before regular use.

## Host smoke test

From a shell with `g++` available:

```sh
./run_native_tests.sh
```
