# GreatScan 3.5 for Android

A Kotlin, standard Android WebView container for the ESP32 dashboard at
`http://192.168.8.1/`. Package: `com.greatscan.app`. Android 11+ (API 30),
compile/target SDK 35. No application frameworks or runtime third-party libraries.

## Install and use

1. Install `app/build/outputs/apk/debug/app-debug.apk` on the phone. Android may
   request permission for the file manager/browser to install this APK.
2. Connect to the GreatScan Wi-Fi access point using normal Android Wi-Fi Settings.
   Accept Samsung's prompt to remain connected if it reports no internet.
3. Open **GreatScan 3.5**. The app detects the ESP and displays its existing UI.
4. At the root page, **Back** opens options: enable/leave full screen, Wi-Fi Settings,
   or exit with confirmation. Swiping from a screen edge reveals system bars in
   full screen. Valid WebView history takes priority over this menu.

No accounts, cloud service, analytics, advertising, notification permission, or
internet connection are needed at runtime. First-time development builds need
internet to download Gradle/SDK dependencies.

## Build

Open this `android` directory in Android Studio. Use JDK 17 and install Android SDK
Platform 35 and Build Tools 35.0.0. Gradle 8.11.1, Android Gradle Plugin 8.9.2 and
Kotlin 2.1.20 are pinned. Android Studio creates `local.properties` for your SDK.

```powershell
.\gradlew.bat assembleDebug testDebugUnitTest lintDebug
```

On the original development machine, the downloaded tools live in ignored
`.tools/`. The convenience script selects that JDK/SDK and keeps Gradle caches local:

```powershell
.\build-local.ps1
```

Debug APK: `app/build/outputs/apk/debug/app-debug.apk` (automatically debug signed).
Unit-test report: `app/build/reports/tests/testDebugUnitTest/index.html`.
Lint report: `app/build/reports/lint-results-debug.html`.

`BuildConfig.DEBUG` is the compile-time debug switch. Debug builds enable remote
WebView inspection and show connection details on the waiting screen. Release
builds disable both. `assembleRelease` produces an unsigned release APK; a private
release signing key is deliberately not embedded in this repository. Keep the
local debug key for installing debug updates without uninstalling and losing
WebView local storage.

## Project structure / files

```text
android/
  settings.gradle.kts              repositories and app module
  build.gradle.kts                 pinned build plugins
  gradle.properties               JVM/build settings
  gradlew, gradlew.bat
  gradle/wrapper/                  reproducible Gradle launcher
  build-local.ps1                  local toolchain build helper
  app/build.gradle.kts             Android build variants and SDK configuration
  app/src/main/
    AndroidManifest.xml           permissions and launcher activity
    java/com/greatscan/app/
      MainActivity.kt             WebView, native states, lifecycle and display
      WifiConnectionMonitor.kt    Wi-Fi-specific probes and network callbacks
      GreatScanAddress.kt         exact-origin URL policy
      PageRecovery.kt             reload/preserve decision
    res/
      xml/network_security_config.xml
      xml/data_extraction_rules.xml
      values/{strings,themes,colors}.xml
      drawable/ic_gauge.xml
      mipmap-anydpi/ic_launcher.xml
  app/src/test/java/com/greatscan/app/
    GreatScanAddressTest.kt
    PageRecoveryTest.kt
  TESTING.md                      device acceptance procedure and honest status
```

## Existing firmware integration

Inspection of `../src/network/web_dashboard.cpp` found responsive HTML with
`viewport-fit=cover`, safe-area CSS and 44 px touch targets. This checkout polls
`/api/status` every 500 ms and DTC status every 650 ms while scanning. It does
**not** currently create a WebSocket, despite the original brief's description.
The wrapper changes none of those endpoints, scripts, polling rates or vehicle
logic. Standard WebView supports same-origin WebSockets if the ESP UI uses them
in a future version. There is no injected JS, native CAN decoder, JS bridge or
separate implementation of DTC operations.

## Permissions and network security

| Permission | Purpose |
| --- | --- |
| `INTERNET` | Local HTTP and WebView networking; Android uses this permission even without internet |
| `ACCESS_NETWORK_STATE` | Observe available Wi-Fi `Network` objects |
| `CHANGE_NETWORK_STATE` | Bind/unbind this application's process to the selected network |

These are normal install-time permissions. No location, nearby Wi-Fi, SSID access,
Wi-Fi scan, storage, notifications, wake lock, or cellular configuration permission
is requested. Wi-Fi selection is delegated to `ACTION_WIFI_SETTINGS`.

The network security config denies cleartext by default and grants it only to
the literal host `192.168.8.1`, without subdomains. The WebView navigation/resource
policy narrows this to HTTP port 80 and rejects user-info, lookalike hosts and
privileged schemes. Only external HTTP(S) main-frame links are handed to Android's
browser. External subresources are blocked. SSL errors are cancelled. File/content
access, mixed content and third-party cookies are disabled; no native JS bridge
is exposed. This is an address-based local trust boundary, not cryptographic ESP
authentication: the existing device serves unauthenticated HTTP.

## How Wi-Fi and cellular coexist

The monitor registers for existing Wi-Fi networks without requiring INTERNET or
VALIDATED capability. It probes the existing `/manifest.json` using
`Network.openConnection()`, which selects Wi-Fi explicitly even if cellular is the
phone's default network. It requires HTTP 200 and a GreatScan manifest name,
does not follow redirects and caps the response at 8 KiB.

When found, `ConnectivityManager.bindProcessToNetwork(network)` selects that Wi-Fi
for subsequent GreatScan app sockets, including the WebView's local requests.
WebView has no public per-request `Network` selector; the dedicated app process
contains only local GreatScan traffic. This binding does not affect Spotify,
messaging, the external browser, or any other application's default network.
The app does not change global routes, mobile-data settings, or Wi-Fi configuration.
Binding is released when the connection is lost or the activity is destroyed.
While temporarily backgrounded, it is retained for existing WebView sockets;
polling/timers are paused and foreground routing is rechecked on return.

Android/Samsung still decides whether to keep no-internet Wi-Fi and cellular
simultaneously active. This app cannot guarantee another application's internet
connection, override a VPN/lockdown policy, or force Samsung to retain an AP.
No Samsung-specific issue has been verified yet; see the device test checklist.

SDK 35 is intentional for this private initial build. Android's documentation
states that targeting SDK 37+ requires the new `ACCESS_LOCAL_NETWORK` runtime
permission. Review and implement its supported permission flow before increasing
the target to 37; the current target does not opt into that requirement.

## Connection recovery and display

- Initial native screen: GreatScan title, subtitle, Connecting; then ESP FOUND /
  Loading GreatScan with no artificial delay.
- The small manifest is checked every 5 seconds while healthy, or 2.5 seconds
  after a failed check. Connect/read timeouts are 1.8 seconds each; probes run on
  one worker, never the UI thread. Network callbacks trigger an earlier check.
- Failure conceals stale gauges and shows native Retry / Wi-Fi Settings controls.
  The existing page remains alive so its own polling/reconnect logic can recover.
- Recovery on the same network reveals the retained page; a different `Network`
  loads the root once so old sockets are replaced. A failed main document is
  retried on a successful later probe. A 15-second main-page timeout prevents an
  indefinite loading screen. Healthy checks do not reload the page.
- Health probes check ESP HTTP availability, not live CAN/ECU health or the
  page's socket state. The existing UI continues to report CAN/data/backend state.
- Backgrounding pauses WebView timers/probes; returning verifies connectivity
  before showing gauges. Rotation retains the WebView. Android process eviction
  starts a fresh root page; persistent WebView local storage remains available.
- JavaScript, DOM storage, normal cookies, responsive viewport and touch handlers
  are enabled. No cache/local-storage clearing occurs. Pinch zoom and overscroll
  are disabled. Text follows system font scaling (85–200%). Both orientations work.
- Native insets protect cutouts, system bars and the keyboard. Full screen uses
  transient bars revealed by swipe. Screen-on is set only for a visible connected
  dashboard and cleared while waiting/backgrounded.

## Android references

- [Process binding](https://developer.android.com/reference/android/net/ConnectivityManager#bindProcessToNetwork(android.net.Network))
- [Network observation](https://developer.android.com/develop/connectivity/network-ops/reading-network-state)
- [System-mediated Wi-Fi requests](https://developer.android.com/develop/connectivity/wifi/wifi-bootstrap)
- [Network security config](https://developer.android.com/privacy-and-security/security-config)
- [WebView](https://developer.android.com/develop/ui/views/layout/webapps/webview)
- [Local network permission](https://developer.android.com/privacy-and-security/local-network-permission)
