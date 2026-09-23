# GreatScan Android acceptance tests

## Automated checks

Verified on 15 September 2026:

- `assembleDebug` and `assembleRelease`: successful.
- `testDebugUnitTest`: 6 tests, 0 failures, 0 errors.
- `lintDebug` and `lintRelease`: no issues found.
- Debug APK signature: verified with Android `apksigner` (v2 signature).
- Packaged application: `com.greatscan.app`, version `3.5.0`, minimum API 30,
  target API 35. Debug package is installable; release package is unsigned.
- Release `BuildConfig.DEBUG` is false; release APK is not debuggable.
- Packaged network security XML denies default cleartext and permits only
  `192.168.8.1`, without subdomains.
- Firmware source/configuration diff: unchanged.

The compiler also reports deprecation notices for the platform inset setter
(used for Android 11–14 compatibility) and `ConnectivityManager.allNetworks`.
These remain supported at the selected SDK; Android lint reports no issues.

Run `./gradlew testDebugUnitTest lintDebug assembleDebug` (Windows: `gradlew.bat`).
The six JVM tests cover exact-origin URL security, privileged URL blocking,
startup, repeated healthy checks, same-network recovery, different-network
recovery and failed-page retry decisions. They do not simulate Android networking
or prove WebView's on-device routing.

## Hardware acceptance — pending

No Android device/emulator was connected during initial implementation. None of
the following hardware scenarios has been claimed as passed. Use the Samsung
S23+ and the existing ESP firmware; record Android, One UI and Android System
WebView versions. Use a passenger/operator or a stationary vehicle for checks.

| # | Procedure | Expected |
| --- | --- | --- |
| 1 | Connect to GreatScan, open app | Connecting → ESP FOUND → existing dashboard, no added delay |
| 2 | Open with Wi-Fi off or on an unrelated AP | Native Waiting screen, Retry and Wi-Fi Settings; no browser error |
| 3 | From #2 connect to GreatScan while app remains open | Network callback/probe detects it; dashboard opens automatically |
| 4 | Reboot ESP while viewing DRIVE or DTC | Native reconnect state; app survives; same-network page resumes, new network reloads once |
| 5 | Lock/unlock phone | No crash; connectivity rechecked before gauges appear; same live page retained |
| 6 | Switch to another app for 30 seconds and return | Timers resume; no repeated full load on unchanged healthy network |
| 7 | Keep GreatScan Wi-Fi connected without internet; use Spotify/browser/messages over cellular | GreatScan remains reachable; other apps use cellular where Samsung permits; app does not change mobile-data settings |
| 8 | Interrupt live page transport | Current HTTP polling recovers automatically; if testing future WebSocket firmware, verify its own reconnect handler restores data |
| 9 | Open DTC; run existing read-only scan and saved-result flow | Same endpoint requests/results as browser; no duplicate scan POST on reconnect |
| 10 | Compare DRIVE against Chrome with live CAN | Existing 500 ms request cadence and comparable gauge responsiveness; record results |

## Additional checks

- Rotate portrait/landscape, enable large font size, test gesture and three-button
  navigation. Check all controls near the cutout and screen edges.
- Use Back for full screen, swipe to expose Android bars, leave full screen, and
  confirm exit dialog. Verify Settings/external browser remains navigable.
- Verify normal screen timeout while waiting and backgrounded; dashboard stays
  awake while connected.
- Reboot/reopen app and check page-owned local storage persists.
- Test unavailable `/`, HTTP 500, a slow/hung page, loss during page load, and a
  WebView renderer crash. Native states must recover without error-page exposure.
- Verify that Wi-Fi settings navigation and external HTTPS links do not route
  the external browser through the GreatScan app binding.
- Inspect `chrome://inspect` only for debug builds. Confirm release merged
  manifest is not debuggable and remote WebView inspection is off.
- Test release and Android 17 compatibility when upgrading the target SDK;
  add/request ACCESS_LOCAL_NETWORK before targeting API 37+.

## Useful commands

```powershell
adb devices
adb install -r app/build/outputs/apk/debug/app-debug.apk
adb shell am start -n com.greatscan.app/.MainActivity
adb shell dumpsys connectivity
```

Do not clear the app's data between persistence tests. A factory reset/uninstall
removes its local WebView storage; a same-key APK update should preserve it.
