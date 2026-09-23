# Working web dashboard and Century BLE checkpoint

Restore tag: `KNOWN_GOOD_CENTURY_BLE_WEB_2026_09_23`

This checkpoint preserves GreatScan's existing web dashboard, Android WebView
app source, CAN/trip/diagnostic firmware and the Century C12-100XLi+ BLE monitor,
before starting the Waveshare ESP-NOW dashboard work.

## Verification at this checkpoint

- ESP32-S3 build succeeded and was uploaded to the Autosport Labs board on COM8.
- The board received 41 valid battery replies during the observed run:
  13.25 V, 0.000 A, 22 C and 95% SOC.
- Full GATT discovery resolved the initial battery service lookup failure.
- Protocol tests pass for 74 original replies, five app-verified current and
  temperature samples, and three SOC samples, plus malformed/fragmented packets.
- Existing native CAN/trip smoke tests passed during this implementation.
- Reconnect tests and concurrent live vehicle CAN/Wi-Fi/BLE testing remain pending.
- Android build/lint/unit-test history and outstanding hardware acceptance tests
  are recorded in `android/TESTING.md`; the Android app was not revalidated here.

Temperature is displayed only when the four observed bytes agree and are below
128. Sub-zero temperature encoding, individual sensor roles and a positive
charging-current comparison remain unverified. The standard Bluetooth battery
level is deliberately not used: it stayed at 100% while the actual charge fell.

The later battery update attempt was reported as likely failed. The returned
version string remained `V01-T06-F012001`, and follow-up packets still matched
the decoder. Recheck the protocol after a future successful battery update.

## Restore without discarding later work

Commit or stash any local changes first, then create a separate restore branch:

```sh
git fetch origin --tags
git switch -c restore-century-web KNOWN_GOOD_CENTURY_BLE_WEB_2026_09_23
pio run -e esp32-can-x2
```

After identifying the connected ESP port (COM8 in this test), upload:

```sh
pio run -e esp32-can-x2 -t upload --upload-port COM8
```

Close the Century app and nRF Connect before the ESP connects to the battery.
Retain `include/greatscan_local.h`: it holds the tested battery's private address
and is intentionally not published. On a new checkout, copy the example header
and enter the battery address before building. AP defaults remain in
`include/project_config.h` and were already public before this checkpoint.
A local copy of the exact uploaded binary and local header is retained in
`.pio/restore-century-web-2026-09-23/` on the original development PC.
The sibling `waveshare-ui` project is unchanged and
is not part of this repository's checkpoint. Build caches, phone diagnostic
reports, SDK downloads, signing keys and local Android settings are excluded.
