# GreatScan 3.5 V2

Clean Ford Ranger PX2/PX3 live-data firmware for the Autosport Labs ESP32-CAN-X2.

## V2 scope

- CAN1: ESP32-S3 TWAI, GPIO 7 TX / GPIO 6 RX, fixed 500 kbit/s.
- CAN2: MCP2515, CS 10 / SCK 12 / MISO 13 / MOSI 11 / IRQ 3, 16 MHz crystal, fixed 500 kbit/s.
- Explicit module routing. PCM and TCM use CAN1; the 11 proven CAN2 module routes are stored in `protocol_types.h`.
- CAN2 uses the vehicle-proven gateway discovery handshake: functional `7DF / 22 C104` three times with response windows, a 1.45-second delay, a fourth `C104`, a 2.16-second delay, then functional `7DF / 22 0202` with replies accepted from any standard CAN ID.
- GWM `716 -> 71E` and IPC `720 -> 728` are polled only after their functional `62 02 02` response is observed. Physical sessions and TesterPresent messages are never used as the initial discovery method.
- Missing targets are retried with functional DID `0202`; if both targets go silent, the complete C104 gateway handshake runs again.
- BdyCM `726 -> 72E` remains on CAN1 behind its proven `7DF / 22 C104` access sequence and default session `10 01`. Battery DIDs `4028`-`402B` are polled as test gauges using their independently confirmed formulas.
- At most one outstanding diagnostic request on each CAN bus.
- Bounded, timeout-protected ISO-TP reassembly.
- Functional discovery recognizes both ISO-TP single and first frames and sends physical flow control for multi-frame positive responses.
- PCM test gauges include intake temperature, fuel level, throttle, oil temperature, fuel temperature, ambient temperature, confirmed comparison DID `F442`, and raw unscaled reads for unidentified DIDs `F433`, `F43C`, `033C`, `035A`, `03BA`, `0914`, `0915`, and `9800`.
- The permanent dashboard bench is RPM, speed, coolant temperature, and boost. A CAN2 reference strip directly below it shows live GWM/IPC diagnostic state and IPC odometer DID `404C`; the four BdyCM battery gauges remain in the vehicle/battery test group. Their formulas are evidence-backed, but their operation through this revised discovery runtime still requires a vehicle test.
- TCM DID `1E1C` is shown only as a raw value because current capture evidence does not support a reliable ATF temperature conversion.
- Phone dashboard at `http://192.168.8.1/`.
- Measurements expire instead of remaining falsely live after CAN traffic stops.

## Intentionally excluded

- DTC clearing.
- Automatic bitrate probing.
- Automatic bus switching.
- Full module sweeps.
- Automatic or unrestricted DID sweeps.
- BMW and Toyota manufacturer diagnostics.

## First build

Open this folder in VS Code with PlatformIO. Select `esp32-can-x2` and run **Build** only. Do not upload until the build succeeds and the configuration has been reviewed.

The access point defaults are in `include/project_config.h`. Change the password before regular use.

## Host smoke test

From a shell with `g++` available:

```sh
./run_native_tests.sh
```
