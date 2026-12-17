# GreatScan 5B display

Derived from the preserved Waveshare_5_UI_Base for the 1024 x 600 5B.
Uses the shared protocol-v2 ESP-NOW receiver on channel 1 with validated complete snapshots, sender binding and a two-second stale timeout. Missing readings show --.

## Dashboard tools

Tap **MENU** for DPF History, Warning Limits, Drive Layout, Night Colours, Warning History, DIAL GAUGE Bands and Fuel Calibration. The dial and history tools use existing telemetry. Fuel calibration also needs the matching Autosport firmware; its controls update local calibration settings and add no CAN requests.

- **DPF History:** retains the latest eight detected soot-drop events across screen restarts. Each shows starting/ending soot, observed duration, starting odometer and whether soot stopped falling or the signal/restart interrupted tracking. Distance since the latest detected start needs a valid odometer. Durations run from the first observed drop to the last observed drop, excluding the two-minute hold. Active records checkpoint once per minute, so an interrupted record can lose its latest unsaved progress. These are estimates from falling soot, not confirmed ECU regeneration or successful-burn records. Clear history when moving to another vehicle; CLEAR asks for confirmation.
- **Warning Limits:** enables/disables four banners and saves their thresholds: coolant 105 C, transmission 120 C, fuel below 10 L and starter voltage below 12.0 V by default. These are adjustable display settings. A condition must persist for three seconds; clearing takes five seconds beyond a reset margin of 2 C, 1 L or 0.2 V. Missing/stale readings clear their warnings. Multiple warnings rotate every four seconds with a remaining-warning count. The header banner remains visible in gauge, diagnostic, graph and settings views. Enabled gauge thresholds follow the saved limits; changing layout or night preference preserves active banners.
- **Drive Layout:** tap a position, choose any active car telemetry field, then SAVE or CANCEL. Choosing a field already on Drive swaps the positions. Holding a Drive gauge for 0.8 seconds opens the same editor. The saved nine-gauge layout survives restart; the original layout remains the default.
- **Graphs:** tap any numeric gauge for the last ten minutes, sampled every two seconds even while other pages are open. BACK returns to the original page/panel. DPF graphs have a DPF HISTORY button. Time-field graphs display seconds so the current value and vertical axis use the same units. Missing readings and long sampling gaps break the line. Graphs are RAM-only, restart with the screen, and clear when the reader restarts or changes Ranger/Generic mode. A bounded 301-sample buffer uses about 125 kB of PSRAM; allocation failure leaves live gauges available and explains why the graph is unavailable.
- **Night Colours:** saves AUTO, DAY or NIGHT. AUTO follows fresh vehicle dimmer telemetry and holds the current palette when that signal is unavailable. Both gauge and diagnostic views use softer night colours. This changes displayed colours; the board's existing backlight control remains an on/off switch.
- **Warning History:** keeps the latest ten qualified coolant, transmission, low-fuel and low-starter-voltage warnings across screen restarts. Entries contain the measured value, triggering limit, odometer when available and screen uptime at capture. One entry is saved when a warning becomes active after its three-second qualification. It can qualify again after a reconnect, restart or changed limits. PREVIOUS/NEXT browse the log; CLEAR asks for confirmation. Saving retries after a storage failure, which remains visible on the history page.
- **DIAL GAUGE Bands:** adjusts boost orange/red thresholds in 0.5 psi steps, initially 18/21 psi. These are display settings, not manufacturer operating limits. Engine/transmission red bands follow the saved warning limits, with orange starting 10 C earlier. Engine temperature starts orange at 95 C and red at 105 C by default; transmission remains 110/120 C. Voltage is red below the saved low-voltage limit, orange up to 0.5 V above it, and green above that. Boost uses a 0-25 psi scale initially and expands when higher thresholds are selected.
- **Fuel Calibration:** uses two consecutive full-tank fills. With the tank full and engine stopped, choose START AT FULL and confirm. Drive normally, then fill to the same full level, enter actual pump litres and confirm APPLY FULL FILL. Use at least 5 L before calibrating. After a partial fill, start again at the next full tank. RESET FACTOR returns correction to 1.000x and stops the current measurement after confirmation.

Fuel correction is saved on the Autosport and applies to displayed fuel rate, used litres, economy and calculated range for current drive and both saved trips. Original trip measurements and distances stay intact, so resetting correction restores the original fuel totals. Tank capacity and the vehicle's fuel-level reading are unchanged. The fill measurement is independent of Trip A/B resets. Changing vehicle mode or missing fuel data for five seconds while the engine is known to be running invalidates that measurement; start again at full. Running measurements are checkpointed with trips once a minute and when the engine stops; sudden loss of power can lose up to a minute since the last checkpoint. Calibration rejects factors outside 0.5-2.0x and retains the previous setting if saving fails. The screen waits for acknowledgement and uses the existing request retry/deduplication mechanism.


The 95/105 C engine-temperature update migrates the prior saved settings record once, changing only the coolant threshold to 105 C. Existing layouts, night mode, warning switches and other thresholds are retained; later coolant-limit edits remain adjustable and survive restart.

Settings and history use separate versioned, checksum-validated NVS records. Invalid records fall back to defaults. SAVE failures remain visible in the editor instead of claiming the preference was saved. Graphs and viewing history do not start a diagnostic scan.

Run the affected host checks from the repository root:

    powershell.exe -NoProfile -ExecutionPolicy Bypass -File display5/run_tests.ps1

The render test writes software-rendered PPM previews to `.pio/features-preview/`. These verify drawing/layout and do not replace physical touch or in-vehicle acceptance.

## Dashboard layout

The screen starts in its native landscape orientation (`BoardConfig::Rotation = 0`), flipped 180 degrees from the 3 November rotated release. Touch coordinates follow the display rotation, keeping page buttons and swipe directions aligned with the dashboard.

The complete dashboard is ported from the 3.5-inch application. The bottom bar has fixed left/right page buttons and the current page name and number in the middle: `< PAGE | DIAL GAUGE 1/2 | PAGE >`. Tap an arrow to move one page, wrapping at either end. The order is DIAL GAUGE, Drive, Engine/Fuel, Battery, Trip, Trans, Vehicle, DTC, Reference and Link. The screen starts on DIAL GAUGE panel 1 after every reboot. DIAL GAUGE has two swipe panels of four large gauges; its centre label shows 1/2 or 2/2. Swipe left for panel 2 and right to return. The page arrow buttons still move between the ten named dashboard pages. Gauge grids use three columns and three rows with up to nine larger cards, except the two-by-two Battery and DIAL GAUGE layouts. Drive's nine readings fit on one panel. Engine/Fuel has two panels of nine, Reference has eleven panels, and other twelve-reading pages have nine followed by three. Swipe left across the gauges for the next reading panel and right for the previous one. Footer hints replace the reading-panel numbers and More Readings buttons. Page arrows always move between the ten named pages and open the first panel. Link uses seven gauge cards and a full VIN in the eighth card.

DIAL GAUGE is the main startup page and first navigation page. Its first panel defaults to engine coolant temperature, transmission temperature, boost in psi and starter-battery voltage, with green/orange/red scales. Panel 2 defaults to speed, RPM, pre-DPF exhaust temperature and fuel remaining. Both panels keep the same full-size two-by-two layout. Each dial fills the right side of its segment, with the digital reading on the left. At 1024 x 600 the dial diameter is 230 pixels, with 22-pixel colour bands, bold bright scale labels, heavier tick marks and a 7-pixel needle; the open lower quadrant lets it use almost the full segment height. The left-hand digital values retain their existing size and font. Missing/stale data removes the needle and shows grey --. Tap a dial for its graph. The normal Drive page and its saved nine-gauge layout remain available. Hold any DIAL GAUGE tile for 0.8 seconds to open its reading picker. Choose a reading and DIAL or DIGITAL CARD, then SAVE; CANCEL discards changes. PREVIOUS/NEXT browse the complete active gauge catalogue. Choosing a reading already in another DIAL GAUGE position on either panel swaps the readings. The eight choices and styles persist separately from the normal Drive layout, which keeps its nine-card grid. Other pages retain their existing layouts.

The two-panel layout imports existing four-slot choices and styles into panel 1 and adds four unused default readings to panel 2. Both panels are saved in one versioned, checksummed record. Editing, tapping for graphs and missing-data handling apply to the visible panel. The dial size and spacing remain the same.

Numeric dials use the reading's units and an appropriate scale, expanding for larger values. Dial timers show minutes; their graphs retain seconds and digital cards show h:mm. Large tick values use k/M suffixes. Existing coolant, ATF, boost and low-fuel/voltage colour limits follow the selected reading wherever it is placed; other numeric readings use a green scale. Categorical readings such as selector, gear and link state use digital cards. Missing/stale telemetry removes dial needles and shows --.

Boost/MAP is requested on a priority 100 ms schedule and gauge snapshots are sent every 100 ms; the screen checks for updates every 50 ms. Other readings keep their round-robin turns. Outstanding requests, timeouts and diagnostic/session work can delay the next pressure sample. Boost freshness follows the MAP sample timestamp, so unrelated PID replies cannot keep an old pressure reading live. This reader update works with the existing 5B firmware and does not require reflashing the screen.

ENGINE/FUEL preserves the original Engine readings and adds fuel level, fuel remaining, desired rail pressure, fuel temperature, commanded EGR and EGR error. Each of the 18 fields appears once within the combined page, including fuel rate, actual rail pressure, DPF soot and both EGT readings. Fuel rate and actual rail pressure retain the former Fuel page's two decimal places. The separate Fuel/DPF navigation stop is removed; diagnostic/trip routing keeps its internal IDs.

Battery contains only the car's starter voltage, charge, current and temperature in four larger cards arranged in two rows and two columns, with no extra-reading swipe or footer. Century gauges and link status are removed from Battery, Reference, Link, the Drive gauge picker and graphs. The Century charge warning is removed. Existing layouts automatically replace retired Century choices with unused car gauges; other saved gauges, warning limits, night colours and DPF history are retained.

Trans contains six readings on one panel: engaged gear, range selector, sport/manual input, output shaft speed, one ATF temperature and TCM supply voltage. The duplicate ATF temperature, ATF sensor voltage, commanded gear, TCM engine speed, TCM speed and TCM high-resolution speed are removed from Trans. Cards are 134 pixels high with no extra-reading swipe or footer.

Reference contains every reading currently broadcast by Autosport: 92 active telemetry fields plus the retained VIN, making 93 cards across eleven swipe panels. The original twelve source-reference readings remain first. Each field appears once; distinct PCM/TCM/PID/DID sources keep their own labels, and current-drive, Trip A and Trip B readings have separate prefixes. The footer shows `Readings n/11` and the available swipe directions. Each gesture moves one panel, stopping at either end; page arrows return Reference to its first panel. Missing or stale telemetry shows --. Reference displays the cached VIN without starting a read; use READ VIN on a DTC page to obtain it.

Cards and buttons share rounded corners and the same dark palette as the diagnostic views. The bottom navigation strip is 84 pixels tall, with three 76-pixel-high buttons. The Trip A/B switch is 44 pixels high, with fitted footer text that stays clear of it. Gauge cards are 134 pixels high on Drive, 117 pixels high on Trip and 122 pixels high on other pages with a footer, compared with the previous 103- or 94-pixel four-row cards. Numeric readings keep their existing precision, colours and warning thresholds.

Page navigation uses taps on release. Holding an arrow changes one page when released; dragging across the bar cancels the tap. A reading-panel swipe starts in the gauge area, moves at least 64 pixels and stays predominantly horizontal. It starts as soon as that movement is detected, without waiting for release. Short, vertical or diagonal drags and swipes over the header, footer or navigation do not change panels. Swiping past either end stays on that panel. The content slides with eased motion over 240 ms while the header, footer and navigation stay fixed. Radio processing continues throughout; the latest readings redraw when the LCD acknowledges the completed slide. Vertical list scrolling remains available within DTC.

Navigation retains its 168 KiB PSRAM buffer and existing button behavior. The LCD uses its two existing SRAM bounce buffers, fed from an application-owned PSRAM image. The first buffered page allocates one reusable full-screen incoming image (1,228,800 bytes), shared by live updates, swipes and diagnostics. For a swipe, it copies the stationary header/footer/navigation and draws the incoming gauges off screen. The outgoing image remains frozen. The bounce callback composes the moving gauge rows directly into SRAM, latching each position at the start of a complete LCD frame. Completion swaps the backing images after acknowledgement; no gauge-region copy runs for each animation frame or into the image being presented. The next live update synchronizes the spare image before drawing. If the incoming-image allocation fails, the swipe changes readings without animation. No blocking delays are used for the transition.

Live gauge updates now clear and redraw values in the spare image, including warning-colour changes, steering, header/footer and page buttons. The LCD switches to the completed image at a frame boundary, so a fast value never exposes its cleared background. Only native pixel spans changed since the preceding swap are copied into the spare image for its next use; a full copy is needed when the spare image is first allocated or the entire page changes. Idle polls do not present another frame. Touch and radio polling continue while presentation is pending, with the newest telemetry used after acknowledgement. Allocation failure retains direct drawing.

Drive shows Speed, RPM and Boost; Coolant, Transmission and Engaged Gear; then Fuel Left, Pre-DPF exhaust temperature and DPF soot load. Engaged Gear shows P, R or N from the range selector, or D-1, D-2 and so on using the PCM engaged gear independently of the TCM command. Sport uses S-1, S-2 and so on. Its reading turns red when a valid range selector reports S or the sport/manual input reports S, S- or S+, and returns to its motion colour in Drive. P/R/N remain visible without a valid forward-gear reading. Missing/invalid engaged gear in D/S or stale telemetry show grey --; without a known selector, a valid engaged gear appears as a whole number. The other Drive readings retain one decimal place and their existing metric colours. Odometer remains on Vehicle and Link; Trip Economy and Range remain on Trip. Steering angle is available on Vehicle.

Entering Trip opens Trip A. The footer button SHOW TRIP B / SHOW TRIP A switches the displayed trip and returns to its first panel. Swipe left for the remaining peak and moving-time readings for that trip, and right to return. Tap the bottom-middle page name (TRIP A / RESET or TRIP B / RESET) to open reset for the displayed trip, then hold the confirmation button for two seconds. Trip A and Trip B retain the Autosport's independent persistence and accounting. Instant economy and a swipe hint appear in the trip footer.

DTC reuses the existing decoder, descriptions, module profiles and ESP-NOW request/retry handling. View current or saved scans, select any of the fourteen modules, and switch between decoded codes, raw replies and scan context. Scroll lists vertically. A full scan requires its on-screen confirmation. Returning to DTC cancels any unfinished scan confirmation. Viewing results only queries stored state; there is no code-clearing control. Cached results remain visible with a link-lost/stale label when disconnected.

Ford DTC and OBD redraws, including up/down scrolling and confirmation screens, render into the shared incoming PSRAM image. The diagnostic content is cleared off screen, and the LCD latches the completed image at its next frame boundary. The outgoing image stays intact while drawing; the header and page buttons retain their pixels. Touch and radio polling continue while presentation is pending, with intervening scroll movements combined into the next redraw. Page changes wait for the buffer handoff before drawing. This reuses the horizontal-slide buffer and has a direct-draw fallback if its allocation fails.

The OBD DTC screen page is removed. DTC and Reference are now adjacent in navigation; Reference is page 9/10 and Link is page 10/10. The Ford DTC page and its READ VIN button remain available. Existing internal page IDs, telemetry and diagnostic request IDs are retained.

The Autosport still supports read-only standard OBD fault and VIN reads through its USB commands (`dtc obd`, `vin read`, `dtc results` and `dtc log`). Select a saved vehicle mode through USB with `vehicle ranger` or `vehicle generic`; see [READ_ONLY_DTC.md](../READ_ONLY_DTC.md). This screen update does not change the Autosport's selected mode.

The Steering view animates the wheel from PSCM 3302. Transmission selector, CAN2 status and time fields retain their original formatted representations on the additional pages. Reference exposes the duplicate PCM/TCM metrics. Link reports CAN1 traffic and GWM/IPC presence, plus barometric pressure and engine runtime.

The compact header reads SHONKYMCSHONK at the top left and fits on one line. Set `UiConfig::DashboardTitle` to change this display name. Labels, units, navigation, status, confirmation messages, VINs and Ford/OBD text use antialiased Arial Rounded MT Bold at seven native sizes. The 151,462-byte glyph coverage table stays in flash, with no runtime font allocation; regenerate it with `tools/generate_smooth_font.ps1`. Text measurements use the same proportional glyph metrics as drawing, and edges blend against the actual card, button or page background, including buffered navigation and slide images.

Gauge numbers retain their 72-pixel Arial Rounded MT Bold source glyphs and existing precision/colours. Long readings now interpolate glyph coverage when reduced to fit beside their units, smoothing the edges of smaller odometer and other extended values. Native-size numerals keep their original coverage. The numeric glyph generator is `tools/generate_reading_font.ps1`.

Reading colours identify metric groups: cyan for motion and engine inputs, coral for temperatures, green for fuel/DPF/charge levels, blue for electrical readings, purple for RPM/trip/distance and amber for pressure. Missing or stale readings are grey. Colours are defined in `include/ui/UiTheme.h`.

DPF soot turns red on Drive, Engine/Fuel and Reference when a valid percentage falls. It stays red between whole-percent drops, returning to green on a rise or after two minutes without another drop (`UiConfig::DpfFallingHoldMs`). Tracking continues while other pages are open and resets on missing/stale soot, link loss, Autosport restart or Generic OBD mode. This indicates falling soot as a burn cue; the telemetry does not contain a confirmed regeneration-active signal.

Coolant (including its PCM reference) turns red at the saved high-coolant limit, 105 C by default. Fuel left turns red below the saved low-fuel limit, initially 10 L, and estimated range below 80 km for Trip A, Trip B and This Drive. The normal colour returns when the reading leaves its alert condition. Thresholds use the actual telemetry value; colour changes redraw even when the rounded display text stays the same.

Transmission fluid temperature turns amber from 110 C up to 120 C, and red at 120 C or above. These are display warnings only; they do not command or alter the transmission's own protection system.

This application enables native USB CDC for the screen currently connected as COM8. Use the USB-labelled connector for upload and serial diagnostics:

    pio run -d display5 -t upload --upload-port COM8

Autosport is currently COM6. USB ports may change after reconnection. Serial is 115200 baud; [DISPLAY] messages report radio startup and live snapshot sequences. Hardware initialization retains the base's PSRAM, expander, RGB, touch and backlight checks.

## Hardware validation

The five dashboard tools were built and uploaded to COM6 on 10 November 2026 with flash hashes verified. Model/touch checks passed for NVS validation/failure/reload, DPF history and interrupted events, warning delay/reset margins, custom gauge swapping/save/cancel, graph sampling/gaps/time units and automatic/manual night colours. Ford DTC, OBD, widget fitting, all eleven Reference panels and buffered LCD update checks passed. Production-rendered previews were inspected for menus, warning limits, layout/picker, graphs, history and night colours. Final startup passed PSRAM, display, touch and backlight checks, reported `storage=READY trends=READY history=0 night=0`, and received LIVE telemetry at sequence 30622. The build uses 1,764,207 bytes of application flash and 54,100 bytes of static RAM. The prior firmware, final firmware/hash and build/upload/boot logs are in `.pio/pre-five-features-2026-11-10/`; previews are in `.pio/features-preview/`. Physical touch acceptance, vehicle dimmer transitions and detected-burn history remain in-vehicle/user checks.

The falling-soot colour update was built and uploaded to COM6 on 10 November 2026 with flash hashes verified. Startup passed PSRAM, display, touch and backlight checks, followed by LIVE telemetry at sequence 14746. Host UI tests cover falling/rising soot, the two-minute hold, missing data, link loss, restart, Generic mode, clock rollover and consistent colours across Drive, Engine/Fuel and Reference. The build uses 1,747,639 bytes of application flash and 53,668 bytes of static RAM. The previous firmware and upload/boot logs are in `.pio/pre-dpf-soot-colour-2026-11-10/`. Colour behaviour during a vehicle burn remains a vehicle check.

The Drive selector/engaged-gear correction was uploaded to COM6 on 10 November 2026 with flash hashes verified. Host UI checks passed for P/R/N, D-1 through D-6, independent commanded gear, selector-only redraws, Sport colour changes and missing/stale readings. Production-rendered previews confirmed P, R, N, D-1, D-6 and red S-4 fit the existing card. The firmware uses 1,747,323 bytes of application flash and 53,652 bytes of static RAM. After upload, LIVE telemetry advanced through sequences 3527, 3551 and 3575. Physical selector transitions remain a vehicle check. The previous firmware and upload/serial logs are in `.pio/pre-gear-selector-2026-11-10/`; previews are in `.pio/gear-selector-preview/`.

The full Reference catalogue was uploaded to COM6 on 4 November 2026 with flash hashes verified. Compile-time and host checks confirmed each of the 97 telemetry fields exactly once plus VIN, unique titles and the original twelve reference sources retained first. UI tests passed for all eleven panels in both directions, correct animation direction beyond panel two, edge stops, stale/missing readings, VIN rendering and returning to the first panel on page entry. Tests using the production UI, drawing code and LCD callback rendered all eleven panels, reproduced identical images on return, preserved header/navigation pixels and made no control requests. Long labels and the complete VIN were visually checked in software-rendered samples. Startup passed PSRAM, display, touch and backlight checks, followed by three LIVE snapshots at sequences 27295, 27319 and 27343. The build uses 1,746,899 bytes of application flash and 53,652 bytes of static RAM. Physical swipe acceptance remains a user check. Backups and build/upload/boot logs are in `.pio/pre-reference-catalogue-2026-11-04/`; rendered panels are in `.pio/reference-preview/`.

The Steering page and its wheel renderer were removed, and the ten-page dashboard uploaded to COM6 on 4 November 2026 with flash hashes verified. Host UI tests passed for page order and wraparound in both directions, updated numbering, Trip controls and all remaining views. Startup passed PSRAM, display, touch and backlight checks; after initial telemetry waiting, LIVE snapshots reached sequences 22063 and 22087. The build uses 1,744,375 bytes of application flash and 53,652 bytes of static RAM. Backups and build/upload/boot logs are in `.pio/pre-remove-steering-2026-11-04/`.

The This Drive page was removed and the eleven-page dashboard uploaded to COM6 on 4 November 2026 with flash hashes verified. Host UI tests passed for page order and wraparound in both directions, updated numbering, Trip controls and all remaining views. Startup passed PSRAM, display, touch and backlight checks, followed by three LIVE snapshots at sequences 20064, 20088 and 20112. The build uses 1,749,255 bytes of application flash and 53,668 bytes of static RAM. Backups and build/upload/boot logs are in `.pio/pre-remove-this-drive-2026-11-04/`.

The Trans cleanup was uploaded to COM6 on 4 November 2026 with flash hashes verified. Host UI tests confirmed exactly six distinct fields with one ATF temperature, the five requested gauges removed, taller card bounds, no extra Trans swipe panel and working navigation. Startup passed PSRAM, display, touch and backlight checks, followed by three LIVE snapshots at sequences 18150, 18174 and 18198. The build uses 1,749,367 bytes of application flash and 53,668 bytes of static RAM. Backups and build/upload/boot logs are in `.pio/pre-trans-cleanup-2026-11-04/`.

The Battery cleanup was uploaded to COM6 on 4 November 2026 with flash hashes verified. Host UI tests confirmed all eight battery fields, removal of the four unrelated cards, taller card bounds, no extra Battery swipe panel and working page navigation. Startup passed PSRAM, display, touch and backlight checks, followed by three LIVE snapshots at sequences 14766, 14783 and 14814. The build uses 1,749,491 bytes of application flash and 53,668 bytes of static RAM. Backups and build/upload/boot logs are in `.pio/pre-battery-cleanup-2026-11-04/`.

The Engine/Fuel merge was built and uploaded to COM6 on 4 November 2026 with flash hashes verified. The combined page has 18 unique fields across two nine-card panels, with the separate Fuel stop removed from twelve-page navigation. Host UI tests passed for exact field coverage, uniqueness, both swipe panels, forward/backward navigation, Trip controls and DTC/OBD routing. Production drawing/LCD callback tests also passed. Startup passed PSRAM, display, touch and backlight checks; live snapshots advanced from 12778 to 12826 with a brief stale interval between them. The normal build uses 1,749,559 bytes of application flash and 53,668 bytes of static RAM. Physical panel acceptance remains a user check. Backups and build/upload/boot logs are in `.pio/pre-engine-fuel-merge-2026-11-04/`.

The Drive card was changed to ENGAGED GEAR and uploaded to COM6 on 4 November 2026 with flash hashes verified. The existing UI suite passed with independent engaged/commanded values, Sport colour changes, missing/invalid gear and stale telemetry. The red Sport indication and buffered gauge redraws are retained. Startup passed PSRAM, display, touch and backlight checks. Live snapshots reached sequences 9324 and 9348; a stale interval was recorded, followed by recovered LIVE sequence 9586. The normal build uses 1,749,699 bytes of application flash and 53,668 bytes of static RAM. Physical engaged-gear values remain a vehicle check. Backups and build/upload/boot/follow-up logs are in `.pio/pre-engaged-gear-2026-11-04/`.

The fast-gauge flicker fix was built and uploaded to COM6 on 4 November 2026 with flash hashes verified, restoring the normal firmware after a local drawing benchmark. Host tests exercised the production DisplayManager drawing and LCD callback for frozen visible pixels during clearing/rendering, shorter readings, warning colours, idle polls, navigation, slide/DTC buffer reuse, allocation fallback and all four rotations. UI, Ford DTC and OBD suites passed. Six synthetic three-gauge updates completed; after the initial full-page synchronization, each copied 176,400 bytes instead of 1,228,800 and took 40.9–41.5 ms including synchronization, rendering and presentation. The first update after the full-page repaint took 166 ms. Idle polling presented no frame. No diagnostic read was started. The normal build uses 1,749,675 bytes of application flash and 53,668 bytes of static RAM. Startup passed PSRAM, display, touch and backlight checks, followed by three LIVE snapshots at sequences 6616, 6640 and 6664. Physical gauge appearance remains a user check. Prior firmware/sources and build/upload/timing/boot logs are in `.pio/pre-gauge-refresh-2026-11-04/`; rendered samples are in `.pio/gauge-refresh-preview/`.

On 4 November 2026, the screen was flipped another 180 degrees to rotation 0 and uploaded to COM6 with flash hashes verified. Existing coordinate-mapping checks passed against the display5 headers. Startup passed PSRAM, display, touch and backlight checks. The link briefly reported STALE, then recovered to three consecutive LIVE snapshots at sequences 1180, 1204 and 1228. Physical touch/button alignment remains a user check. The prior binary/configuration and upload/boot/follow-up logs are in `.pio/pre-flip-180-2026-11-04/`.

The 180-degree rotation was built and uploaded to COM6 on 3 November 2026 with flash hashes verified. Existing coordinate-mapping checks passed against the display5 headers, including inverse drawing/touch transforms; scanout tests passed for all four rotations and both swipe directions. Startup passed PSRAM, display, touch and backlight checks, with three LIVE snapshots advancing from sequence 5624 to 5672. Physical touch/button alignment remains a user check. The prior binary/configuration and build/upload/boot logs are in `.pio/pre-rotate-180-2026-11-03/`.

The commanded-gear/Sport-colour update and expanded DTC references were built and uploaded on 3 November 2026 to COM6 and COM8, with flash hashes verified. Drive uses whole-number commanded gear; host UI tests passed for independent engaged/commanded values, colour-only Sport transitions, S/S-/S+ inputs, returning to Drive, missing commands and stale telemetry. DTC database, Ford display and OBD display tests also passed. The 5B build uses 1,748,883 bytes of application flash and 51,268 bytes of static RAM. Startup passed PSRAM, display, touch and backlight checks; three LIVE snapshots advanced from sequence 338 to 381 with reader boot ID 2212163822. Physical gear/Sport acceptance remains a vehicle check. Backups and logs are in `.pio/pre-dtc-reference-details-2026-11-03/`.

The DTC/OBD scroll-flicker fix was built and uploaded to COM6 on 3 November 2026 with flash hashes verified, using the normal firmware after the timing run. Host tests passed for scrolling in both directions, idle redraw suppression, confirmation-frame completion, allocation fallback, continued touch handling and queued page changes during presentation. Scanout tests cover direct frame swaps published midway through an LCD frame and prevent buffer reuse before acknowledgement. Rendered checks kept visible pixels unchanged during painting and preserved all header/navigation pixels. The hardware timing run completed six synthetic scroll updates, taking 125–127 ms to draw off screen and 20–41 ms to present at the next frame boundary. No diagnostic scan was started. Final startup passed PSRAM, display, touch and backlight checks; live snapshots advanced from sequence 13671 to 13719, with one brief stale interval recorded between them. Physical up/down scrolling remains a user check. The previous binary/source backups and timing/boot logs are in `.pio/pre-dtc-scroll-buffer-2026-11-03/`; rendered frames are in `.pio/dtc-scroll-preview/`.

The SHONKYMCSHONK/smooth-lettering release was built and uploaded to COM6 on 3 November 2026 with flash hashes verified. The normal firmware uses 1,747,867 bytes of application flash and 51,260 bytes of static RAM. Font coverage/blending, seven native sizes, clipped writes, widget fitting, all-page navigation/swipes, Ford DTC and OBD tests passed. Software-rendered previews were checked for the longer header, smooth card labels/units/navigation, Trip footer, diagnostic controls, the complete VIN and filtered odometer digits. Startup passed PSRAM, display, touch and backlight checks; three LIVE snapshots advanced from sequence 9963 to 10011. Physical text/gesture acceptance remains a user check. The prior application binary and relevant sources are retained in `.pio/pre-smooth-lettering-2026-11-03/`, alongside the final boot log; preview images are in `.pio/smooth-preview/`.

The user accepted the page-button presses and reported that the remaining swipe issue was jerky/flickering animation. The scanout-based swipe fix was built and uploaded to COM6 on 3 November 2026 with flash hashes verified; the final upload uses the normal `waveshare_5b` environment without the benchmark. The timing build completed three slides in both directions with eight LCD frames per transition (306–315 ms including the final frame/swap acknowledgement). Maximum slide bounce-buffer fill was 416 microseconds; the previous implementation copied each content frame in roughly 74 ms. Restoring the driver's normal cache prefetch kept page drawing around 296–308 ms. Host tests passed for complete-frame position latching, all four rotations, both directions, fixed chrome, split scan lines, safe backing-buffer reuse and easing, plus page buttons, live readings, Ford/OBD controls and widget fitting. Final startup passed PSRAM, display, touch and backlight checks, followed by three LIVE snapshots advancing from sequence 6590 to 6638. Physical swipe appearance remains a user check. The prior binary and source backups, timing logs and final boot log are in the root `.pio/pre-scanout-swipes-2026-11-03/`.

The swipe/taller-navigation release was built and uploaded on COM6 on 3 November 2026 with flash hashes verified. UI tests passed for directional swipes, invalid-drag rejection, both panel edges, intermediate animation frames, current telemetry after a slide, ignored touches during animation, buffer-allocation fallback and the 76-pixel navigation buttons. Slide-composition and widget-fitting tests passed, and rendered previews confirmed that header, footer and navigation pixels stay fixed during the animation. Boot checks passed for PSRAM, display, touch and backlight, followed by live ESP-NOW sequence 20106. Physical swipe/animation acceptance remains a user check. The previous firmware is retained in the root `.pio/pre-swipe-readings-2026-11-03/`.

The all-gauge 3x3 release was built and uploaded on COM6 on 3 November 2026 with flash hashes verified. Gauge/navigation/trip, Ford DTC, OBD and widget text-fitting tests passed. Software-rendered previews were inspected for the main and extra-reading panels, diagnostic controls and the full VIN card. Boot checks passed for PSRAM, display, touch and backlight, followed by a live ESP-NOW snapshot at sequence 17255. The user had accepted the preceding Drive-only 3x3 layout; physical acceptance of the other updated screens remains a user check. The previous firmware is retained in the root `.pio/pre-all-gauges-3x3-2026-11-03/`.

The previous three-tab screen release was uploaded on COM6 with flash hashes verified. Boot diagnostics confirmed 8,388,608 bytes PSRAM and successful display, touch and backlight initialization. ESP-NOW channel 1 received complete live snapshots with advancing sequences and the Century-connected flag set. The user confirmed that release's display and touch operation.

The Autosport firmware was also rebuilt and uploaded on COM8 with hashes verified. Following its restart, the screen recovered from stale status and received live snapshots under the new boot nonce, with sequence advancing from 40 to 63.

On the original Windows bench the Autosport build used the pinned 6.8.1 platform and Arduino 2.0.17 in an isolated tool cache. The local `.pio/autosport-upload.ini` selects installed tool packages to bypass the occupied global cache. Both uploads used UTF-8 Python output to avoid the Windows console encoding error. Build products, device-specific deployment backups and logs under `.pio/` are local records excluded from the public repository.

Vehicle readings and sustained road-test performance remain to be checked in the vehicle.

## Port verification

The full port's firmware build passed. Host tests use simulated touch and radio responses to check colour changes across rounded-number boundaries, independent trip mappings, the two-second reset hold, cancellation, disconnected resets, page-button routing and wraparound, drag rejection, DTC scan confirmation/cancellation, saved-result selection and retaining results on link loss. Existing telemetry/control and native smoke test executables also passed. These tests do not replace visual/gesture acceptance of all twelve views or a vehicle diagnostic scan.

The full port was uploaded on COM6 with hashes verified. Its boot checks passed for PSRAM, display, touch and backlight; the live ESP-NOW snapshot reported sequence 10908 with Century connected. The previous screen binary is retained locally in `.pio/pre-full-port/`.

The restored three-tab layout was subsequently built and uploaded on COM6 with hashes verified. Updated host UI tests passed for the original card order, taller cards, Drive/Engine/Battery selection, trip controls, swiping to DTC and all alert thresholds. Boot diagnostics again passed PSRAM, display, touch and backlight checks, and reported live ESP-NOW sequence 13285 with Century connected. Visual acceptance of this restored layout remains a user check.

The prior swipe implementation was built and uploaded on COM6 with hashes verified. Boot checks passed with live ESP-NOW sequence 14731. The user still found swiping glitchy, so fixed page buttons replace it. The current host tests pass for page order in both directions, wraparound, button layout, one change per hold/release, ignoring swipes while keeping readings live, Trip A/B switching, reset confirmation and DTC entry/scrolling.

The page-button release was built and uploaded on COM6 with hashes verified. PSRAM, display, touch and backlight checks passed, followed by a live ESP-NOW snapshot at sequence 20712 with Century connected. Physical page-button operation remains a user check.

The OBD release was built and uploaded to both COM8 (Autosport) and COM6 (5B), with flash hashes verified. Native smoke, OBD/ISO-TP/trace, Century, diagnostic database and telemetry/control tests passed, along with the Ford/OBD dashboard tests and web contract checks. The reader-to-display test exercises all 24 ECU/category selections through the actual snapshot builder and fragmented receiver. The 5B UI tests cover all thirteen pages, Ford error labels, OBD confirmation, per-ECU/category code isolation, raw/context views, stop requests and retained results on link loss. Hardware boot checks passed, the screen received live snapshots under the new Autosport boot nonce, and the Century monitor resumed live readings. USB `dtc status` showed both scans not started; `dtc log` completed an empty export. No vehicle diagnostic read was started during these checks. Physical OBD-page acceptance and vehicle fault-read validation remain to be done. Pre-integration application binaries are retained in the root `.pio/pre-obd/`.

From the repository root, run the UI tests using the locally installed Zig compiler:

    $env:ZIG_GLOBAL_CACHE_DIR = Join-Path (Get-Location) '.pio/zig-cache'
    & ./.pio/test-tools/ziglang/zig.exe c++ -target x86_64-windows-gnu -std=c++17 -Idisplay5/tests/stubs -Idisplay5/include display5/tests/ui_port_test.cpp display5/src/ui/UiScreens.cpp display5/src/ui/UiFeatures.cpp display5/src/ui/DashboardFeatures.cpp display5/src/ui/NavigationBar.cpp display5/src/ui/UiTheme.cpp src/core/obd_vin.cpp src/core/isotp.cpp -o .pio/ui_port_test.exe
    & ./.pio/ui_port_test.exe
    & ./.pio/test-tools/ziglang/zig.exe c++ -target x86_64-windows-gnu -std=c++17 -Idisplay5/tests/stubs -Idisplay5/include display5/tests/dtc_port_test.cpp display5/src/dtc_ui.cpp display5/src/dtc_shared.cpp display5/src/ui/UiTheme.cpp -o .pio/dtc_port_test.exe
    & ./.pio/dtc_port_test.exe
    & ./.pio/test-tools/ziglang/zig.exe c++ -target x86_64-windows-gnu -std=c++17 -Idisplay5/tests/stubs -Idisplay5/include display5/tests/obd_port_test.cpp display5/src/obd_ui.cpp display5/src/dtc_shared.cpp display5/src/ui/UiTheme.cpp -o .pio/obd_port_test.exe
    & ./.pio/obd_port_test.exe
    & ./.pio/test-tools/ziglang/zig.exe c++ -target x86_64-windows-gnu -std=c++17 -Idisplay5/tests/render_stubs -Idisplay5/include -Idisplay5/tests/stubs display5/tests/buffered_update_test.cpp display5/src/core/DisplayManager.cpp display5/src/ui/UiWidgets.cpp display5/src/ui/NavigationBar.cpp display5/src/ui/UiTheme.cpp -o .pio/buffered_frame_test.exe
    & ./.pio/buffered_frame_test.exe
    & ./.pio/test-tools/ziglang/zig.exe c++ -target x86_64-windows-gnu -std=c++17 -Idisplay5/tests/render_stubs -Idisplay5/include -Idisplay5/tests/stubs display5/tests/reference_render_test.cpp display5/src/core/DisplayManager.cpp display5/src/ui/UiScreens.cpp display5/src/ui/UiFeatures.cpp display5/src/ui/DashboardFeatures.cpp display5/src/ui/UiWidgets.cpp display5/src/ui/NavigationBar.cpp display5/src/ui/UiTheme.cpp -o .pio/reference_render_test.exe
    & ./.pio/reference_render_test.exe
    & ./.pio/test-tools/ziglang/zig.exe c++ -target x86_64-windows-gnu -std=c++17 -Idisplay5/tests/stubs -Idisplay5/include display5/tests/widgets_test.cpp display5/src/ui/UiWidgets.cpp display5/src/ui/UiTheme.cpp -o .pio/widgets_test.exe
    & ./.pio/widgets_test.exe
    & ./.pio/test-tools/ziglang/zig.exe c++ -target x86_64-windows-gnu -std=c++17 -Idisplay5/include display5/tests/slide_test.cpp -o .pio/slide_test.exe
    & ./.pio/slide_test.exe
    & ./.pio/test-tools/ziglang/zig.exe c++ -target x86_64-windows-gnu -std=c++17 -O2 -Idisplay5/include display5/tests/slide_scanout_test.cpp -o .pio/slide_scanout_test.exe
    & ./.pio/slide_scanout_test.exe
    & ./.pio/test-tools/ziglang/zig.exe c++ -target x86_64-windows-gnu -std=c++17 -O2 -Idisplay5/include display5/tests/smooth_text_test.cpp -o .pio/smooth_text_test.exe
    & ./.pio/smooth_text_test.exe

## VIN read

The Ford DTC page has a READ VIN button beneath the list. Turn ignition on and tap it after any fault scan finishes. The same standard OBD Mode 09 PID 02 read operates in Ranger and Generic mode over CAN1 (11-bit, 500 kbit/s). The full 17-character response also appears on Link, labelled VIN / LAST READ. Viewing pages fetches retained state over ESP-NOW and does not start a CAN VIN read. VIN does not select a vehicle profile automatically.

The VIN is retained only in RAM. A new read immediately clears the previous value; a profile change or Autosport reboot clears it too. Missing/unsupported, failed, cancelled or conflicting replies show a status instead of a VIN. Link loss hides the cached value. VIN is the most recent explicit read, not a VIN attached to the historical saved Ford scan; read it again after moving to another vehicle. Requests use independent ISO-TP channels per ECU, bounded response/pending timeouts, character validation and agreement checks. The new control actions are 9 (start VIN) and 10 (query VIN), without changing the 547-byte response layout.

USB commands on the Autosport are `vin read` and `vin status`; `dtc cancel` also cancels an active VIN read. VIN reads and fault scans run one at a time. `dtc log` exports the latest diagnostic trace, including a VIN read.

Host VIN tests cover functional requests/flow-control gating, segmented replies, ECU agreement/conflict, wrong PID, malformed frames, pending responses/timeouts, transmit failure, cancellation, clearing on reread and clock wrap. The 5B tests cover both buttons, the Link card and the real display-link cache with framed replies, fixed-length extraction, boot/profile changes, disconnection and command serialization.

The VIN release was uploaded to COM8 and COM6 on 14 October 2026 with application hashes verified. The first COM8 attempt stopped responding mid-write; the complete retry succeeded. Screen startup passed PSRAM, RGB display, GT911 touch and backlight checks and received live ESP-NOW snapshots. On the USB bench, an explicit Generic VIN read emitted `7DF: 02 09 02 00 00 00 00 00`, completed with no VIN response, and blocked a concurrent OBD fault-scan request. No fault scan started. Ranger mode was restored and the VIN read state cleared. Actual vehicle VIN content and physical control acceptance remain vehicle/user checks.

The Century-removal release was uploaded on 16 December 2026 to the Autosport
(COM6) and 5B (COM8), with both application flash hashes verified. The prior
application images and upload/verification logs are saved locally in
`.pio/pre-century-removal-upload/`. The screen received eleven LIVE snapshots
through a 55-second USB observation, advancing from sequence 225 to 463 under
one Autosport boot ID, with no Century retries or ESP-NOW queue failures logged.
The installed screen image contains none of the former Century gauge, link or
warning labels. Physical page appearance and sustained vehicle operation remain
user checks.

The OBD DTC page-removal release was uploaded to the 5B on COM8 on 16 December
2026 with its application flash hash verified. UI navigation/touch and buffered
LCD checks passed for all nine pages, DTC-to-Reference navigation in both
directions, page numbering and wraparound. A 22-second serial observation
confirmed live, advancing telemetry after upload. The previously installed
screen firmware and build/upload/verification logs are retained in
`.pio/pre-remove-obd-page-2026-12-16/`.

The Drive 2 / warning-history / fuel-calibration release was uploaded on
16 December 2026 to the Autosport on COM6 and 5B on COM8, with both application
flash hashes verified. Native smoke, diagnostic, VIN, mode, fuel-math and
telemetry/control tests passed. Screen checks passed for the ten-page navigation,
all dial colour boundaries and stale-data behaviour, adjustable-band persistence,
warning capture/reload/clear, full-fill confirmation and engine/link blocking,
radio command encoding/acknowledgement, buffered drawing and production-rendered
previews. A 40-second USB observation received 8 LIVE screen samples, advancing
from sequence 318 to 484 under one reader boot ID. `fuel status` reported
1.000x, no active fill measurement and no missing-data flag. No Century retries
or ESP-NOW queue failures were logged. Installed/prior images, build/upload logs
and the deployment record are in `.pio/pre-drive2-warning-fuel-2026-12-16/`.
Actual pump calibration requires the user's two full fills; physical dial/touch
acceptance and sustained vehicle operation remain user checks.

Fuel control actions 11-14 query, start, apply and reset calibration. Apply encodes
pump litres in tenths across the existing module/saved bytes; old actions retain
their original selection rules. The 24-byte request, 547-byte response and gauge
telemetry layout remain unchanged. Calibration state uses a validated 16-byte
payload in the response and its own checksummed NVS record on the Autosport.

The enlarged right-hand Drive 2 dials were uploaded to COM8 on 16 December 2026
with the application flash hash verified. Native-size dials are 230 pixels in
diameter (previously 156), with larger scale labels, digital values on the left
and clipped interior clearing that keeps card gaps and navigation intact. Widget
bounds and production-rendered update checks passed; serial verification showed
live, advancing telemetry for 22 seconds after upload. Prior/final screen images
and verification logs are in `.pio/pre-large-right-dials-2026-12-16/`.

The boost-response and bolder-dial release was uploaded on 17 December 2026 to
the Autosport on COM6 and 5B on COM8, with both application flash hashes verified.
Boost now uses priority 100 ms MAP polling and 100 ms telemetry scheduling;
pressure freshness retains the MAP timestamp. The dial bands, ticks, scale
labels and needles are bolder, with the left-hand digital readings unchanged
pixel-for-pixel in the rendered preview. All nine native test groups passed,
along with widget bounds, production-rendered features and buffered dial sweeps
compared against clean full redraws. A 27-second USB check passed screen startup
and received five LIVE samples, advancing from sequence 44 to 226 under one
reader boot ID, with no ESP-NOW queue failures. No vehicle CAN data was present
on this bench; actual boost response under load remains a vehicle check.
Verified prior/current images, logs, preview and deployment details are retained
in `.pio/pre-boost-response-2026-12-17/`.

The Drive 2 startup / 95-105 C engine-band / interchangeable-gauge update was
uploaded to the 5B on COM8 on 17 December 2026, with its application flash hash
independently verified. Drive 2 is page 1/10 and opens after restart. Its four
positions support held-tile reading selection, dial/card choice, swap, SAVE and
CANCEL, with a separate checksummed saved layout. Other page grids retain their
existing sizes. Five host check groups passed: settings/model, UI touch and
navigation, all-field widget bounds, buffered LCD redraws and production feature
rendering. Checks include persistence, failed-save retry, stale data, timer units,
dynamic scales and graph routing after changing a reading. A 22-second USB check
passed PSRAM, display, touch and backlight startup, confirmed the 95/105 C engine
bands and default four-dial layout, and received four LIVE samples from sequence
13646 to 13781 under one reader boot ID. Saved images, logs and previews are in
`.pio/pre-drive2-interchangeable-2026-12-17/`. The earlier band/startup release
also passed two physical restarts; its records are in
`.pio/pre-drive2-main-95-105-2026-12-17/`. Physical held-tile acceptance remains
a user check.

The two-panel expansion and DIAL GAUGE rename were uploaded to COM8 on
17 December 2026, with application flash hashes independently verified. The
startup page now shows DIAL GAUGE 1/2 or 2/2, with four 488 x 210 tiles per panel
and eight configurable readings in total. Existing four-slot selections/styles
import into panel 1; panel 2 starts with unused defaults. Model and full UI
checks passed for migration, saved second-panel styles, swiping at the bottom
of the cards, edge stops, graphs, editing, cross-panel swaps, restart and returning
from other pages. Production LCD previews preserve card sizes and gaps and
return to identical first-panel pixels after a swipe back. The two-panel build
passed two hardware restarts; the renamed build passed startup and a 17-second
LIVE-link check, with all eight fields/styles matching the pre-rename layout.
Backups, deployment records and previews are in
`.pio/pre-drive2-two-panels-2026-12-17/` and
`.pio/pre-dial-gauge-name-2026-12-17/`. Physical swipe/tile acceptance remains
a user check.
