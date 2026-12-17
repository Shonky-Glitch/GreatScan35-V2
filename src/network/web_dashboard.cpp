#include "web_dashboard.h"

#include "web_app_assets.h"

#include <WiFi.h>

#include <project_config.h>

namespace
{
const char DASHBOARD_HTML[] PROGMEM = R"HTML(
<!doctype html>
<html lang="en">
<head>
  <meta charset="utf-8">
  <meta name="viewport" content="width=device-width,initial-scale=1,viewport-fit=cover">
  <meta name="theme-color" content="#101820">
  <meta name="mobile-web-app-capable" content="yes">
  <meta name="apple-mobile-web-app-capable" content="yes">
  <meta name="apple-mobile-web-app-status-bar-style" content="black-translucent">
  <meta name="apple-mobile-web-app-title" content="GreatScan 3.5">
  <meta name="format-detection" content="telephone=no">
  <link rel="manifest" href="/manifest.json">
  <link rel="apple-touch-icon" sizes="180x180" href="/apple-touch-icon.png">
  <title>GreatScan 3.5 V2</title>
  <style>
    :root{color-scheme:dark;--bg:#101820;--bg-mid:#15242b;--bg-end:#263139;--chrome:rgba(16,24,32,.97);--panel:#17232d;--line:#32414c;--text:#f4f1e8;--muted:#9eabb3;--hot:#ffb000;--good:#3ddc97;--bad:#ff5a5f}
    *{box-sizing:border-box}html{width:100%;max-width:100%;min-width:0;background:var(--bg);-webkit-text-size-adjust:100%}body{width:100%;max-width:100%;min-width:0;min-height:100vh;min-height:100dvh;overflow-x:hidden;margin:0;background:linear-gradient(145deg,var(--bg),var(--bg-mid) 58%,var(--bg-end));color:var(--text);font-family:Arial,sans-serif;transition:background .35s ease,color .35s ease}body.dimmed{--bg:#020405;--bg-mid:#05090c;--bg-end:#080d11;--chrome:rgba(2,4,5,.98);--panel:#090f13;--line:#17232b;--text:#b8bec2;--muted:#65717a;--hot:#9d6c00;--good:#1d845c;--bad:#a8383b}
    header{position:sticky;top:0;z-index:4;display:flex;align-items:center;justify-content:space-between;gap:10px;min-width:0;min-height:59px;padding:17px 18px;padding:calc(17px + env(safe-area-inset-top)) calc(18px + env(safe-area-inset-right)) 17px calc(18px + env(safe-area-inset-left));background:var(--chrome);border-bottom:1px solid var(--line)}
    h1{min-width:0;margin:0;font-size:1.25rem}.link{min-width:0;flex-shrink:1;color:var(--bad);font-weight:800;text-align:right;overflow-wrap:anywhere}.link.online{color:var(--good)}
    nav{position:sticky;top:59px;top:calc(59px + env(safe-area-inset-top));z-index:3;display:flex;align-items:center;gap:5px;max-width:100%;overflow-x:auto;overscroll-behavior-x:contain;padding:8px 10px;padding:8px calc(10px + env(safe-area-inset-right)) 8px calc(10px + env(safe-area-inset-left));background:var(--chrome);border-bottom:1px solid var(--line);scrollbar-width:none;-webkit-overflow-scrolling:touch}
    nav::-webkit-scrollbar{display:none}button{min-width:44px;min-height:44px;max-width:100%;padding:9px 12px;border:1px solid var(--line);border-radius:7px;background:var(--panel);color:var(--muted);font:700 .83rem Arial,sans-serif;white-space:nowrap;touch-action:manipulation;-webkit-appearance:none}nav button{display:inline-flex;flex:0 0 auto;align-items:center;justify-content:center;height:44px;margin:0;padding:0 12px;line-height:1;text-align:center;vertical-align:middle}button.active{color:#101820;background:var(--hot);border-color:var(--hot)}
    .connection-notice{padding:10px 12px;padding:10px calc(12px + env(safe-area-inset-right)) 10px calc(12px + env(safe-area-inset-left));border-bottom:1px solid var(--bad);background:var(--panel);color:var(--text);font-weight:800;text-align:center}.connection-notice[hidden]{display:none}
    main{width:min(100%,960px);max-width:100%;margin:auto;padding:12px 12px 32px;padding:12px calc(12px + env(safe-area-inset-right)) calc(32px + env(safe-area-inset-bottom)) calc(12px + env(safe-area-inset-left))}.page{display:none}.page.active{display:block}
    .primary,.grid,.reference,.trip-grid{display:grid;gap:1px;background:var(--line);border:1px solid var(--line)}.primary{grid-template-columns:repeat(3,1fr)}.grid{grid-template-columns:repeat(3,1fr)}.reference{grid-template-columns:1fr 1fr;margin-top:10px}.trip-grid{grid-template-columns:repeat(2,1fr)}
    .hero,.metric,.reference>div{min-width:0;background:var(--panel)}.hero{text-align:center;padding:20px 6px}.hero label,.metric span,.reference label,.group h2,.hint{color:var(--muted)}
    .hero output{display:block;color:var(--hot);font:800 clamp(1.7rem,8vw,2.8rem) Consolas,monospace;margin-top:6px;white-space:nowrap}.hero small,.metric small{display:block;margin-top:5px;color:#71818b;font-size:.7rem}
    .reference>div{padding:11px 14px}.reference output{display:block;margin-top:5px;font:700 1rem Consolas,monospace}.reference .online{color:var(--good)}.drive-reference .can2-under{grid-column:1/-1;text-align:center;padding:8px 14px}
    .group{margin-top:14px;border:1px solid var(--line);border-top:3px solid var(--hot);background:var(--panel)}.group h2{margin:0;padding:12px 14px;border-bottom:1px solid var(--line);font-size:.9rem;text-transform:uppercase}.group .grid{border:0}
    .metric{padding:13px}.metric span,.metric output{display:block}.metric output{margin-top:7px;font:700 1.08rem Consolas,monospace;word-break:break-word}
    .steering-visual{padding:18px 14px 20px;text-align:center}.steering-visual svg{display:block;width:min(100%,360px);height:auto;margin:auto}.steering-visual .car-shell{fill:var(--bg);stroke:var(--muted);stroke-width:3}.steering-visual .window{fill:var(--panel);stroke:var(--line);stroke-width:2}.steering-visual .axle{stroke:var(--line);stroke-width:5}.steering-visual .wheel{fill:var(--hot)}.steering-visual .rear-wheel{fill:var(--line)}.steering-visual.unavailable .front-wheel{opacity:.35}.steering-visual output{display:block;margin-top:8px;color:var(--hot);font:800 1.7rem Consolas,monospace}.steering-visual small{display:block;margin-top:5px;color:var(--muted);font-size:.72rem}
    .trip-switch{display:flex;gap:8px;margin:0 0 10px}.trip-switch button{flex:1}.trip-pane{display:none}.trip-pane.active{display:block}.trip-economy{margin-bottom:10px;border-top:3px solid var(--hot)}
    .reset{width:100%;margin-top:14px;padding:14px;color:var(--bad);background:transparent;border-color:var(--bad);touch-action:none}.reset.holding{color:#101820;background:var(--bad)}
    .dtc-warning{padding:14px;border:1px solid var(--line);border-left:4px solid var(--hot);background:var(--panel);font-weight:800}.dtc-warning.running{border-left-color:var(--bad);color:var(--bad)}
    .dtc-panel{padding:18px 14px}.dtc-panel h3{margin:0 0 8px;font-size:1.05rem}.dtc-panel p{margin:6px 0;color:var(--muted);line-height:1.45}.dtc-panel strong{color:var(--text)}
    .dtc-tag{display:inline-block;margin-bottom:12px;padding:4px 7px;border:1px solid var(--hot);border-radius:4px;color:var(--hot);font:800 .68rem Arial,sans-serif;letter-spacing:.06em}
    .dtc-action,.dtc-placeholder{width:100%;margin-top:14px;padding:14px}.dtc-action{color:#101820;background:var(--hot);border-color:var(--hot)}.dtc-placeholder:disabled{opacity:.55}
    .dtc-current{margin:14px 0;padding:12px;background:#101820;border:1px solid var(--line)}.dtc-current span{display:block;color:var(--muted);font-size:.75rem;text-transform:uppercase}.dtc-current strong{display:block;margin-top:6px;font:800 1.2rem Consolas,monospace}
    .dtc-progress{height:12px;overflow:hidden;border:1px solid var(--line);background:#101820}.dtc-progress>div{height:100%;width:0;background:var(--hot);transition:width .2s ease}.dtc-progress-label{display:flex;justify-content:space-between;margin-top:7px;color:var(--muted);font:700 .78rem Consolas,monospace}
    .dtc-summary{display:flex;justify-content:space-between;gap:12px;padding:13px 14px;border-bottom:1px solid var(--line);color:var(--muted)}.dtc-summary strong{color:var(--text)}
    .dtc-list{display:grid;gap:1px;background:var(--line)}.dtc-module{display:flex;align-items:center;justify-content:space-between;gap:12px;width:100%;padding:14px;border:0;border-radius:0;background:var(--panel);text-align:left}.dtc-module>span:first-child{min-width:0}.dtc-module strong,.dtc-module small{display:block}.dtc-module strong{color:var(--text);font:800 1rem Consolas,monospace}.dtc-module small{overflow:hidden;margin-top:4px;color:var(--muted);font-weight:400;text-overflow:ellipsis}.dtc-module .dtc-count{color:var(--muted);font:800 .86rem Consolas,monospace}.dtc-module.ok .dtc-count{color:var(--good)}.dtc-module.warning{box-shadow:inset 4px 0 var(--hot)}.dtc-module.warning .dtc-count{color:var(--hot)}.dtc-module.failed{box-shadow:inset 4px 0 var(--bad)}.dtc-module.failed .dtc-count{color:var(--bad)}
    .dtc-back{margin-bottom:10px}.dtc-detail-title{padding:16px 14px;border:1px solid var(--line);border-top:3px solid var(--hot);background:var(--panel)}.dtc-detail-title h2{margin:0;font:800 1.35rem Consolas,monospace}.dtc-detail-title p{margin:6px 0 0;color:var(--muted)}.dtc-record{margin-top:10px;padding:14px;border:1px solid var(--line);background:var(--panel)}.dtc-record h3{margin:0;color:var(--hot);font:800 1.25rem Consolas,monospace}.dtc-record p{margin:7px 0;color:var(--muted)}.dtc-record dl{display:grid;grid-template-columns:auto 1fr;gap:7px 10px;margin:12px 0 0}.dtc-record dt{color:var(--muted)}.dtc-record dd{min-width:0;margin:0;font-family:Consolas,monospace;word-break:break-word}.dtc-empty{margin-top:10px;padding:18px 14px;border:1px solid var(--line);background:var(--panel);color:var(--muted);text-align:center}
    footer{text-align:center;color:var(--muted);padding:20px 8px}.bus{font:700 .92rem Consolas,monospace}.hint{margin-top:8px;font-size:.8rem}
    @media(max-width:600px){.primary,.grid{grid-template-columns:repeat(2,1fr)}.hero{padding:18px 5px}.metric{padding:12px 10px}nav{top:58px;top:calc(58px + env(safe-area-inset-top))}}
  </style>
</head>
<body>
  <header><h1>GREATSCAN 3.5 V2</h1><span id="link" class="link">CONNECTING</span></header>
  <nav id="tabs">
    <button class="active" data-page="drive">DRIVE</button><button data-page="trip">TRIP</button><button data-page="engine">ENGINE</button><button data-page="dpf">FUEL/DPF</button><button data-page="trans">TRANS</button><button data-page="vehicle">VEHICLE</button><button data-page="dtc">DTC</button><button data-page="reference">REFERENCE</button>
  </nav>
  <div id="connectionNotice" class="connection-notice" role="status" aria-live="polite" hidden>Waiting for GreatScan 3.5</div>
  <main>
    <section id="drive" class="page active">
      <div class="primary">
        <div class="hero"><label>SPEED</label><output data-key="primarySpeed" data-decimals="1" data-unit=" km/h">--</output><small>PCM 1505</small></div>
        <div class="hero"><label>RPM</label><output data-key="rpm" data-decimals="0">--</output><small>PID 0C</small></div>
        <div class="hero"><label>BOOST</label><output data-key="boostPsi" data-decimals="1" data-unit=" psi">--</output><small>MAP − BARO</small></div>
        <div class="hero"><label>GEAR</label><output data-key="gearDisplay">--</output><small>SELECTOR · ENGAGED</small></div>
        <div class="hero"><label>COOLANT</label><output data-key="coolant" data-decimals="0" data-unit=" °C">--</output><small>PID 05</small></div>
        <div class="hero"><label>FUEL LEFT</label><output data-key="fuelRemaining" data-decimals="1" data-unit=" L">--</output><small>80 L TANK</small></div>
      </div>
      <div class="reference drive-reference">
        <div><label>ATF TEMP · TCM 1E1C</label><output data-key="tcmAtf" data-decimals="1" data-unit=" °C">--</output></div>
        <div><label>ODOMETER · IPC 404C</label><output data-key="odometer" data-decimals="1" data-unit=" km">--</output></div>
        <div class="can2-under"><label>CAN2 / IPC</label><output id="can2ref">--</output></div>
      </div>
    </section>

    <section id="trip" class="page">
      <div class="hero trip-economy"><label>INSTANT ECONOMY</label><output data-key="economyDisplay">--</output><small>SHOWS L/h WHEN STOPPED</small></div>
      <div class="trip-switch"><button class="active" data-trip="driveTrip">THIS DRIVE</button><button data-trip="tripATrip">TRIP A</button></div>
      <div id="driveTrip" class="trip-pane active">
        <div class="trip-grid">
          <div class="metric"><span>Distance</span><output data-key="driveDistance" data-decimals="1" data-unit=" km">--</output></div>
          <div class="metric"><span>Trip time</span><output data-key="driveElapsedS" data-format="duration">--</output></div>
          <div class="metric"><span>Average economy</span><output data-key="driveAverageEconomy" data-decimals="1" data-unit=" L/100 km">--</output></div>
          <div class="metric"><span>Fuel used</span><output data-key="driveFuelUsed" data-decimals="2" data-unit=" L">--</output></div>
          <div class="metric"><span>Estimated range</span><output data-key="driveRange" data-decimals="0" data-unit=" km">--</output></div>
          <div class="metric"><span>Average moving speed</span><output data-key="driveAverageSpeed" data-decimals="1" data-unit=" km/h">--</output></div>
        </div>
        <div class="group"><h2>This-drive peaks</h2><div class="grid">
          <div class="metric"><span>Maximum boost</span><output data-key="driveMaxBoostPsi" data-decimals="1" data-unit=" psi">--</output></div>
          <div class="metric"><span>Pre-DPF EGT</span><output data-key="driveMaxEgt13" data-decimals="0" data-unit=" °C">--</output></div>
          <div class="metric"><span>Post-DPF EGT</span><output data-key="driveMaxEgt12" data-decimals="0" data-unit=" °C">--</output></div>
          <div class="metric"><span>Coolant</span><output data-key="driveMaxCoolant" data-decimals="1" data-unit=" °C">--</output></div>
          <div class="metric"><span>Rail pressure</span><output data-key="driveMaxRail" data-decimals="1" data-unit=" MPa">--</output></div>
        </div></div>
      </div>
      <div id="tripATrip" class="trip-pane">
        <div class="trip-grid">
          <div class="metric"><span>Distance</span><output data-key="tripADistance" data-decimals="1" data-unit=" km">--</output></div>
          <div class="metric"><span>Trip time</span><output data-key="tripAElapsedS" data-format="duration">--</output></div>
          <div class="metric"><span>Average economy</span><output data-key="tripAAverageEconomy" data-decimals="1" data-unit=" L/100 km">--</output></div>
          <div class="metric"><span>Fuel used</span><output data-key="tripAFuelUsed" data-decimals="2" data-unit=" L">--</output></div>
          <div class="metric"><span>Estimated range</span><output data-key="tripARange" data-decimals="0" data-unit=" km">--</output></div>
          <div class="metric"><span>Average moving speed</span><output data-key="tripAAverageSpeed" data-decimals="1" data-unit=" km/h">--</output></div>
        </div>
        <div class="group"><h2>Trip A peaks</h2><div class="grid">
          <div class="metric"><span>Maximum boost</span><output data-key="tripAMaxBoostPsi" data-decimals="1" data-unit=" psi">--</output></div>
          <div class="metric"><span>Pre-DPF EGT</span><output data-key="tripAMaxEgt13" data-decimals="0" data-unit=" °C">--</output></div>
          <div class="metric"><span>Post-DPF EGT</span><output data-key="tripAMaxEgt12" data-decimals="0" data-unit=" °C">--</output></div>
          <div class="metric"><span>Coolant</span><output data-key="tripAMaxCoolant" data-decimals="1" data-unit=" °C">--</output></div>
          <div class="metric"><span>Rail pressure</span><output data-key="tripAMaxRail" data-decimals="1" data-unit=" MPa">--</output></div>
        </div></div>
        <button id="resetTrip" class="reset">HOLD TO RESET TRIP A</button>
      </div>
    </section>

    <section id="engine" class="page">
      <div class="group"><h2>Engine and air</h2><div class="grid">
        <div class="metric"><span>Engine load</span><output data-key="load" data-decimals="1" data-unit=" %">--</output><small>PID 04</small></div>
        <div class="metric"><span>MAP absolute</span><output data-key="map" data-decimals="0" data-unit=" kPa">--</output><small>PID 0B</small></div>
        <div class="metric"><span>Barometric pressure</span><output data-key="baro" data-decimals="0" data-unit=" kPa">--</output><small>PID 33</small></div>
        <div class="metric"><span>Mass airflow</span><output data-key="maf" data-decimals="2" data-unit=" g/s">--</output><small>PID 10</small></div>
        <div class="metric"><span>Throttle position</span><output data-key="throttle" data-decimals="1" data-unit=" %">--</output><small>PID 11</small></div>
        <div class="metric"><span>Intake-air temperature</span><output data-key="intakeAir" data-decimals="1" data-unit=" °C">--</output><small>PID 0F</small></div>
        <div class="metric"><span>Intercooler air temperature</span><output data-key="act" data-decimals="1" data-unit=" °C">--</output><small>PCM 051C</small></div>
        <div class="metric"><span>Engine runtime</span><output data-key="engineRuntime" data-format="duration">--</output><small>PID 1F</small></div>
        <div class="metric"><span>Control-module voltage</span><output data-key="moduleVoltage" data-decimals="2" data-unit=" V">--</output><small>PID 42</small></div>
      </div></div>
    </section>

    <section id="dpf" class="page">
      <div class="group"><h2>Fuel system and DPF</h2><div class="grid">
        <div class="metric"><span>Engine fuel rate</span><output data-key="fuelRate" data-decimals="2" data-unit=" L/h">--</output><small>PID 5E</small></div>
        <div class="metric"><span>Fuel level</span><output data-key="fuelLevel" data-decimals="1" data-unit=" %">--</output><small>PID 2F</small></div>
        <div class="metric"><span>Fuel remaining</span><output data-key="fuelRemaining" data-decimals="1" data-unit=" L">--</output><small>80 L tank</small></div>
        <div class="metric"><span>Actual rail pressure</span><output data-key="rail" data-decimals="2" data-unit=" MPa">--</output><small>PID 59</small></div>
        <div class="metric"><span>Desired rail pressure</span><output data-key="desiredRail" data-decimals="2" data-unit=" MPa">--</output><small>PCM 03DC</small></div>
        <div class="metric"><span>Fuel temperature</span><output data-key="fuelTemp" data-decimals="1" data-unit=" °C">--</output><small>PCM 0522</small></div>
        <div class="metric"><span>DPF soot load</span><output data-key="dpf" data-decimals="0" data-unit=" %">--</output><small>PCM 0579</small></div>
        <div class="metric"><span>EGT13 pre-DPF</span><output data-key="egt13" data-decimals="0" data-unit=" °C">--</output><small>PCM 03F5</small></div>
        <div class="metric"><span>EGT12 post-DPF</span><output data-key="egt12" data-decimals="0" data-unit=" °C">--</output><small>PCM 03F6</small></div>
        <div class="metric"><span>Commanded EGR</span><output data-key="commandedEgr" data-decimals="1" data-unit=" %">--</output><small>PID 2C</small></div>
        <div class="metric"><span>EGR error</span><output data-key="egrError" data-decimals="1" data-unit=" %">--</output><small>PID 2D</small></div>
      </div></div>
    </section>

    <section id="trans" class="page">
      <div class="group"><h2>Transmission</h2><div class="grid">
        <div class="metric"><span>Actual engaged gear</span><output data-key="engagedGear" data-format="gear">--</output><small>PCM 1E1F</small></div>
        <div class="metric"><span>Commanded gear</span><output data-key="commandedGear" data-format="gear">--</output><small>TCM 1E12</small></div>
        <div class="metric"><span>Range selector</span><output data-key="rangeSelector" data-format="range">--</output><small>TCM 1E23</small></div>
        <div class="metric"><span>Sport/manual input</span><output data-key="shiftInput" data-format="shift">--</output><small>TCM 1E18</small></div>
        <div class="metric"><span>Output-shaft speed</span><output data-key="outputShaft" data-decimals="0" data-unit=" rpm">--</output><small>TCM 1E1B</small></div>
        <div class="metric"><span>ATF temperature</span><output data-key="tcmAtf" data-decimals="1" data-unit=" °C">--</output><small>TCM 1E1C</small></div>
        <div class="metric"><span>Temperature-sensor voltage</span><output data-key="tcmTempSensorVoltage" data-decimals="3" data-unit=" V">--</output><small>TCM 1E1D · not ATF °C</small></div>
        <div class="metric"><span>TCM supply voltage</span><output data-key="tcmVoltage" data-decimals="3" data-unit=" V">--</output><small>TCM F442</small></div>
        <div class="metric"><span>TCM high-resolution speed</span><output data-key="tcmSpeedHigh" data-decimals="1" data-unit=" km/h">--</output><small>TCM 1505</small></div>
      </div></div>
    </section>

    <section id="vehicle" class="page">
      <div class="reference">
        <div><label>CAN2 / IPC</label><output class="can2-copy">--</output></div>
        <div><label>ODOMETER · IPC 404C</label><output data-key="odometer" data-decimals="1" data-unit=" km">--</output></div>
      </div>
      <div class="group"><h2>Vehicle and starter battery</h2><div class="grid">
        <div class="metric"><span>Battery state of charge</span><output data-key="batterySoc" data-decimals="0" data-unit=" %">--</output><small>BdyCM 4028</small></div>
        <div class="metric"><span>Battery voltage</span><output data-key="batteryVoltage" data-decimals="2" data-unit=" V">--</output><small>BdyCM 402A</small></div>
        <div class="metric"><span>Battery current</span><output data-key="batteryCurrent" data-decimals="1" data-unit=" A">--</output><small>BdyCM 402B</small></div>
        <div class="metric"><span>Battery temperature</span><output data-key="batteryTemp" data-decimals="1" data-unit=" °C">--</output><small>BdyCM 4029</small></div>
        <div class="metric"><span>Outside-air temperature</span><output data-key="outsideAir" data-decimals="1" data-unit=" °C">--</output><small>PCM DD05</small></div>
        <div class="metric"><span>Ambient temperature</span><output data-key="ambient" data-decimals="1" data-unit=" °C">--</output><small>PID 46</small></div>
        <div class="metric"><span>Distance with MIL on</span><output data-key="distanceMilOn" data-decimals="0" data-unit=" km">--</output><small>PID 21</small></div>
        <div class="metric"><span>Distance since codes cleared</span><output data-key="distanceSinceClear" data-decimals="0" data-unit=" km">--</output><small>PID 31</small></div>
        <div class="metric"><span>Automatic screen dimmer</span><output data-key="cornerLampDim" data-format="dimmer">--</output><small>IPC 61A5 · CORNER LAMP</small></div>
      </div></div>
      <div class="group"><h2>Steering</h2>
        <div id="steeringVisual" class="steering-visual unavailable">
          <svg viewBox="0 0 320 190" role="img" aria-label="Top view of front-wheel steering angle">
            <line class="axle" x1="70" y1="48" x2="250" y2="48"/>
            <line class="axle" x1="70" y1="145" x2="250" y2="145"/>
            <rect class="rear-wheel" x="49" y="122" width="24" height="48" rx="7"/>
            <rect class="rear-wheel" x="247" y="122" width="24" height="48" rx="7"/>
            <path class="car-shell" d="M112 12 Q160 0 208 12 L228 55 L218 160 Q160 181 102 160 L92 55 Z"/>
            <path class="window" d="M119 38 Q160 28 201 38 L211 76 H109 Z"/>
            <path class="window" d="M109 88 H211 L205 142 Q160 156 115 142 Z"/>
            <g id="frontWheelLeft" class="front-wheel"><rect class="wheel" x="49" y="24" width="24" height="48" rx="7"/></g>
            <g id="frontWheelRight" class="front-wheel"><rect class="wheel" x="247" y="24" width="24" height="48" rx="7"/></g>
          </svg>
          <output data-key="steeringAngle" data-decimals="1" data-unit=" °">--</output>
          <small>STEERING WHEEL ANGLE · PSCM 3302</small>
        </div>
      </div>
    </section>

    <section id="dtc" class="page">
      <div id="dtcOverview">
        <div id="dtcEngineWarning" class="dtc-warning">Full scan recommended with engine OFF</div>
        <div id="dtcState" class="group" aria-live="polite"></div>
        <div class="group"><h2>Generic OBD faults</h2><div class="dtc-panel">
          <p>Read stored, pending and permanent emissions codes on CAN1. Park with ignition on and engine off.</p>
          <button id="startObdDtc" class="dtc-action">READ OBD CODES</button>
          <button id="cancelDtc" class="dtc-back">STOP CURRENT SCAN</button>
          <p id="obdDtcMessage" aria-live="polite">No OBD scan started.</p>
          <div id="obdDtcResults"></div>
          <p><a href="/api/dtc/trace.csv" download="greatscan-dtc-trace.csv">Download latest diagnostic frame log</a></p>
          <p>The log keeps the latest 512 diagnostic frames. Download it after each scan; the next scan replaces it.</p>
        </div></div>
        <div class="group"><h2>Saved scans</h2><div class="dtc-panel">
          <p id="dtcSavedMessage" aria-live="polite" style="overflow-wrap:anywhere">Latest successful full scan is kept across restarts.</p>
          <button id="viewSavedDtc" class="dtc-action">SAVED SCANS &middot; LATEST SUCCESSFUL</button>
          <button id="viewLiveDtc" class="dtc-back" hidden>BACK TO CURRENT SCAN</button>
        </div></div>
      </div>
      <div id="dtcDetail" hidden>
        <button id="dtcBack" class="dtc-back">‹ BACK TO SCAN</button>
        <div id="dtcDetailTitle" class="dtc-detail-title"></div>
        <div id="dtcDetailRecords"></div>
      </div>
    </section>

    <section id="reference" class="page">
      <div class="group"><h2>PCM confirmed DID references</h2><div class="grid">
        <div class="metric"><span>High-resolution speed</span><output data-key="speedHigh" data-decimals="1" data-unit=" km/h">--</output><small>PCM 1505</small></div>
        <div class="metric"><span>Coolant temperature</span><output data-key="pcmCoolant" data-decimals="1" data-unit=" °C">--</output><small>PCM F405</small></div>
        <div class="metric"><span>Engine RPM</span><output data-key="pcmRpm" data-decimals="0">--</output><small>PCM F40C</small></div>
        <div class="metric"><span>Vehicle speed</span><output data-key="pcmSpeed" data-decimals="0" data-unit=" km/h">--</output><small>PCM F40D</small></div>
        <div class="metric"><span>Intake-air temperature</span><output data-key="pcmIntake" data-decimals="1" data-unit=" °C">--</output><small>PCM F40F</small></div>
        <div class="metric"><span>Ambient-air temperature</span><output data-key="pcmAmbient" data-decimals="1" data-unit=" °C">--</output><small>PCM F446</small></div>
        <div class="metric"><span>Engine fuel rate</span><output data-key="pcmFuelRate" data-decimals="2" data-unit=" L/h">--</output><small>PCM F45E</small></div>
      </div></div>
      <div class="group"><h2>TCM confirmed DID references</h2><div class="grid">
        <div class="metric"><span>High-resolution speed</span><output data-key="tcmSpeedHigh" data-decimals="1" data-unit=" km/h">--</output><small>TCM 1505</small></div>
        <div class="metric"><span>Engine RPM</span><output data-key="tcmRpm" data-decimals="0">--</output><small>TCM F40C</small></div>
        <div class="metric"><span>Vehicle speed</span><output data-key="tcmSpeed" data-decimals="0" data-unit=" km/h">--</output><small>TCM F40D</small></div>
        <div class="metric"><span>Standard vehicle speed</span><output data-key="speed" data-decimals="0" data-unit=" km/h">--</output><small>PID 0D</small></div>
        <div class="metric"><span>Standard ambient temperature</span><output data-key="ambient" data-decimals="1" data-unit=" °C">--</output><small>PID 46</small></div>
      </div></div>
    </section>

    <footer><div id="bus" class="bus">CAN1 -- | CAN2 --</div><div class="hint">Values change to -- when diagnostic data becomes stale.</div></footer>
  </main>
  <script>
    const outputs=[...document.querySelectorAll('output[data-key]')],link=document.getElementById('link'),connectionNotice=document.getElementById('connectionNotice'),bus=document.getElementById('bus'),can2ref=document.getElementById('can2ref'),steeringVisual=document.getElementById('steeringVisual'),frontWheelLeft=document.getElementById('frontWheelLeft'),frontWheelRight=document.getElementById('frontWheelRight'),themeColor=document.querySelector('meta[name="theme-color"]');
    const rangeNames={70:'P',60:'R',50:'N',46:'D',10:'S'},shiftNames={458752:'D',196608:'S',65536:'S−',131072:'S+'};
    const DtcModuleState=Object.freeze({NotScanned:'notScanned',Scanning:'scanning',NoDtcs:'noDtcs',DtcsPresent:'dtcsPresent',NoResponse:'noResponse',Error:'error'});
    const dtcStateEl=document.getElementById('dtcState'),dtcOverview=document.getElementById('dtcOverview'),dtcDetail=document.getElementById('dtcDetail'),dtcDetailTitle=document.getElementById('dtcDetailTitle'),dtcDetailRecords=document.getElementById('dtcDetailRecords'),dtcEngineWarning=document.getElementById('dtcEngineWarning');
    let viewingSavedDtc=false,savedDtcRequest=0;
    let dtcModules=[],dtcScan={phase:'notScanned',completed:0,total:14,moduleIndex:0,currentModule:'',message:''},dtcPollBusy=false;
    function duration(value){if(value===null||value===undefined)return'--';const seconds=Math.max(0,Math.round(value)),h=Math.floor(seconds/3600),m=Math.floor(seconds%3600/60),s=seconds%60;return h?`${h}:${String(m).padStart(2,'0')}:${String(s).padStart(2,'0')}`:`${m}:${String(s).padStart(2,'0')}`}
    function gear(value){return Number.isFinite(value)&&value>=1&&value<=10?String(Math.round(value)):'--'}
    function formatted(el,value){if(value===null||value===undefined)return'--';if(el.dataset.format==='duration')return duration(value);if(el.dataset.format==='gear')return gear(value);if(el.dataset.format==='range')return rangeNames[value]||'--';if(el.dataset.format==='shift')return shiftNames[value]||'--';if(el.dataset.format==='dimmer')return value===1?'DIM':'DAY';if(typeof value==='number'&&el.dataset.decimals!==undefined)value=value.toFixed(Number(el.dataset.decimals));return value+(el.dataset.unit||'')}
    function show(el,value){el.textContent=formatted(el,value)}
    function updateSteeringGraphic(value){const valid=typeof value==='number'&&Number.isFinite(value),angle=valid?Math.max(-32,Math.min(32,-value*32/600)):0;frontWheelLeft.setAttribute('transform',`rotate(${angle} 61 48)`);frontWheelRight.setAttribute('transform',`rotate(${angle} 259 48)`);steeringVisual.classList.toggle('unavailable',!valid)}
    function updateDimming(value){if(value===null||value===undefined)return;const dimmed=value===1;document.body.classList.toggle('dimmed',dimmed);themeColor.setAttribute('content',dimmed?'#020405':'#101820')}
    function can2Label(d){if(!d.can2Started)return'FAILED';const m=[];if(d.can2GwmPresent)m.push('GWM');if(d.can2IpcPresent)m.push('IPC');const found=(d.can2ResponderCount??m.length)+'/2',names=m.length?' '+m.join('+'):'';if(d.can2Discovering)return'DISCOVERING '+found+names;if(d.can2DiscoveryWaiting)return'NO MODULES (RETRYING)';return(d.can2DiagnosticLive?'LIVE ':'IDLE ')+found+names}
    function derive(d){d.primarySpeed=d.speedHigh??d.speed;d.boostPsi=d.boost===null?null:d.boost*.14503774;d.driveMaxBoostPsi=d.driveMaxBoost===null?null:d.driveMaxBoost*.14503774;d.tripAMaxBoostPsi=d.tripAMaxBoost===null?null:d.tripAMaxBoost*.14503774;const selector=rangeNames[d.rangeSelector],engaged=gear(d.engagedGear);d.gearDisplay=selector?(engaged!=='--'&&(selector==='D'||selector==='S')?selector+' · '+engaged:selector):engaged;d.economyDisplay=d.instantEconomy!==null?Number(d.instantEconomy).toFixed(1)+' L/100 km':(d.engineRunning&&d.fuelRate!==null?Number(d.fuelRate).toFixed(2)+' L/h':'--')}
    function escapeHtml(value){return String(value??'').replace(/[&<>"']/g,character=>({'&':'&amp;','<':'&lt;','>':'&gt;','"':'&quot;',"'":'&#39;'}[character]))}
    function dtcStateLabel(module){if(module.readUnsupported)return'UNSUPPORTED';if(module.state===DtcModuleState.NoDtcs)return'0 DTC';if(module.state===DtcModuleState.DtcsPresent)return module.dtcCount+' DTC';if(module.state===DtcModuleState.NoResponse)return'NO RESPONSE';if(module.state===DtcModuleState.Error)return'ERROR';if(module.state===DtcModuleState.Scanning)return'SCANNING';return'NOT SCANNED'}
    function dtcStateClass(state){if(state===DtcModuleState.NoDtcs)return'ok';if(state===DtcModuleState.DtcsPresent)return'warning';if(state===DtcModuleState.NoResponse||state===DtcModuleState.Error)return'failed';return''}
    function renderDtcOverview(){
      if(dtcScan.phase==='scanning'){
        const percent=dtcScan.total?Math.round(dtcScan.completed*100/dtcScan.total):0;
        dtcStateEl.innerHTML=`<h2>Full vehicle scan</h2><div class="dtc-panel"><span class="dtc-tag">READ ONLY · LIVE VEHICLE</span><h3>Scanning module ${dtcScan.moduleIndex} of ${dtcScan.total}</h3><div class="dtc-current"><span>Current module</span><strong>${escapeHtml(dtcScan.currentModule)}</strong></div><div class="dtc-progress" role="progressbar" aria-valuemin="0" aria-valuemax="100" aria-valuenow="${percent}"><div style="width:${percent}%"></div></div><div class="dtc-progress-label"><span>PROGRESS</span><strong>${percent}%</strong></div><p>${escapeHtml(dtcScan.message||'Reading confirmed PX2 modules. You can continue using the other pages.')}</p></div>`;
        return;
      }
      if(dtcScan.phase==='complete'){
        const totalDtcs=dtcModules.reduce((sum,module)=>sum+module.dtcCount,0),responded=dtcModules.filter(module=>module.state!==DtcModuleState.NoResponse&&module.state!==DtcModuleState.Error).length;
        const rows=dtcModules.map(module=>`<button class="dtc-module ${dtcStateClass(module.state)}" data-dtc-module="${escapeHtml(module.moduleName)}"><span><strong>${escapeHtml(module.moduleName)}</strong><small>${escapeHtml(module.fullName)}</small></span><span class="dtc-count">${escapeHtml(dtcStateLabel(module))}</span></button>`).join('');
        dtcStateEl.innerHTML=`<h2>${viewingSavedDtc?'Latest saved scan':'Scan complete'}</h2><div class="dtc-summary"><span><strong>${responded}/${dtcScan.total}</strong> responded</span><span><strong>${totalDtcs}</strong> DTC</span></div><div class="dtc-list">${rows}</div><div class="dtc-panel"><span class="dtc-tag">READ ONLY · CLEARING DISABLED</span><p>${escapeHtml(dtcScan.message||'')}</p><p>Ford PX2 &middot; Engine ${escapeHtml(dtcScan.engineState||'unknown')} &middot; RPM ${dtcScan.rpm??'unavailable'} &middot; Odometer ${dtcScan.odometerKm??'unavailable'}</p>${viewingSavedDtc?'':'<button id="startDtcScan" class="dtc-action">RESCAN</button>'}</div>`;
      }else if(dtcScan.phase==='error'){
        dtcStateEl.innerHTML=`<h2>DTC scan error</h2><div class="dtc-panel"><p>${escapeHtml(dtcScan.message||'The scan could not be started.')}</p><button id="startDtcScan" class="dtc-action">TRY AGAIN</button></div>`;
      }else{
        dtcStateEl.innerHTML='<h2>DTC scan</h2><div class="dtc-panel"><span class="dtc-tag">PHASE 2 · READ ONLY</span><h3>Ignition ON<br>Engine OFF</h3><p>For best full-module access.</p><p>The scan reads only the 14 confirmed PX2 modules. DTC clearing is not implemented.</p><button id="startDtcScan" class="dtc-action">START FULL SCAN</button></div>';
      }
      const startButton=document.getElementById('startDtcScan');if(startButton)startButton.addEventListener('click',startFullDtcScan);
      document.querySelectorAll('[data-dtc-module]').forEach(button=>button.addEventListener('click',()=>openModuleDtcDetails(button.dataset.dtcModule)));
    }
    async function pollDtc(){if(dtcPollBusy||viewingSavedDtc)return;dtcPollBusy=true;try{const response=await fetch('/api/dtc/status',{cache:'no-store'});if(!response.ok)throw 0;const data=await response.json();if(viewingSavedDtc)return;dtcModules=Array.isArray(data.modules)?data.modules:[];dtcScan={...dtcScan,...data,message:data.message||''};renderDtcOverview()}catch(error){if(viewingSavedDtc)return;if(dtcScan.phase!=='scanning'){dtcScan={...dtcScan,phase:'error',message:'The DTC backend is unavailable.'};renderDtcOverview()}else{dtcScan={...dtcScan,message:'Waiting for the DTC backend…'};renderDtcOverview()}}finally{dtcPollBusy=false}}
    async function startFullDtcScan(){if(viewingSavedDtc)return;closeModuleDtcDetails();dtcScan={...dtcScan,phase:'scanning',completed:0,moduleIndex:1,currentModule:'Preparing…',message:'Starting read-only scan…'};renderDtcOverview();try{const response=await fetch('/api/dtc/scan',{method:'POST'});if(!response.ok&&response.status!==409)throw 0;await pollDtc()}catch(error){dtcScan={...dtcScan,phase:'error',message:'The read-only scan could not be started.'};renderDtcOverview()}}
    document.getElementById('viewSavedDtc').addEventListener('click',async()=>{
      const message=document.getElementById('dtcSavedMessage');
      const request=++savedDtcRequest;
      viewingSavedDtc=true;document.getElementById('viewLiveDtc').hidden=false;
      message.textContent='Loading saved scan...';
      try{
        const response=await fetch('/api/dtc/saved/latest',{cache:'no-store'});
        if(!response.ok)throw Error('Saved scan could not be loaded');
        const data=await response.json();
        if(request!==savedDtcRequest)return;
        if(data.available===false)throw Error(data.message);
        dtcModules=data.modules;dtcScan=data;closeModuleDtcDetails();renderDtcOverview();
        message.textContent='Saved '+(data.epochSeconds?new Date(data.epochSeconds*1000).toLocaleString():'with date/time unavailable')+' | Scan '+data.sessionId;
      }catch(error){if(request!==savedDtcRequest)return;message.textContent=error.message;viewingSavedDtc=false;document.getElementById('viewLiveDtc').hidden=true;pollDtc()}
    });
    document.getElementById('viewLiveDtc').addEventListener('click',()=>{
      ++savedDtcRequest;viewingSavedDtc=false;closeModuleDtcDetails();document.getElementById('viewLiveDtc').hidden=true;
      document.getElementById('dtcSavedMessage').textContent='Latest successful full scan is kept across restarts.';pollDtc();
    });
    function dtcStatusText(record,mask){
      const raw='0x'+Number(record.statusByte).toString(16).toUpperCase().padStart(2,'0');
      if(record.statusByte & (~mask & 255))return raw;
      const flags=['testFailed','testFailedThisOperationCycle','pendingDTC','confirmedDTC','testNotCompletedSinceLastClear','testFailedSinceLastClear','testNotCompletedThisOperationCycle','warningIndicatorRequested'];
      return [raw,...flags.filter((_,bit)=>record.statusByte & (1<<bit))].join(' / ');
    }
    function openModuleDtcDetails(moduleName){
      const module=dtcModules.find(item=>item.moduleName===moduleName);if(!module)return;
      const hex=value=>'0x'+Number(value).toString(16).toUpperCase().padStart(2,'0');
      dtcDetailTitle.innerHTML=`<h2>${escapeHtml(module.moduleName)}</h2><p>${escapeHtml(module.fullName)}</p><p>${escapeHtml(dtcStateLabel(module))}</p><p>CAN${module.bus} &middot; ${escapeHtml(module.requestId)} &rarr; ${escapeHtml(module.responseId)}</p><p style="overflow-wrap:anywhere">Scan: ${escapeHtml(dtcScan.sessionId||'--')}</p><p>${dtcScan.epochSeconds?escapeHtml(new Date((dtcScan.epochSeconds+((module.completedMs-dtcScan.startedMs)>>>0)/1000)*1000).toISOString()):'Date/time unavailable'} &middot; uptime ${module.completedMs} ms</p>`;
      dtcDetailRecords.innerHTML=(module.dtcs||[]).map(record=>`<article class="dtc-record"><h3>${escapeHtml(record.code)}</h3><p>${escapeHtml(record.description||'Description unavailable')}</p><dl><dt>Status</dt><dd>${escapeHtml(dtcStatusText(record,module.availabilityMask))}</dd><dt>Raw</dt><dd>${escapeHtml(record.raw)}</dd><dt>Status mask</dt><dd>${hex(module.availabilityMask)}</dd></dl><details><summary>Description reference</summary><p>${escapeHtml(record.descriptionSource||'UNKNOWN')}</p></details></article>`).join('');
      if(!module.dtcs?.length)dtcDetailRecords.innerHTML=`<div class="dtc-empty">${escapeHtml(module.message||dtcStateLabel(module))}</div>`;
      if(module.truncated)dtcDetailRecords.innerHTML+='<div class="dtc-empty">Incomplete DTC record data. This scan cannot replace the baseline.</div>';
      dtcDetailRecords.innerHTML+=`<article class="dtc-record"><h3>Raw ECU response</h3><p style="overflow-wrap:anywhere">${escapeHtml(module.rawResponse||'No payload received')}</p><p>Read status mask: ${hex(module.requestStatusMask)}</p><p>Clearing disabled: a confirmed PX2 clear request is required.</p></article>`;
      dtcOverview.hidden=true;dtcDetail.hidden=false;
    }
    function closeModuleDtcDetails(){dtcDetail.hidden=true;dtcOverview.hidden=false}
    function updateDtcEngineWarning(rpm){const running=typeof rpm==='number'&&rpm>0;dtcEngineWarning.textContent=running?'ENGINE RUNNING — full module access may be limited':'Full scan recommended with engine OFF';dtcEngineWarning.classList.toggle('running',running)}
    document.getElementById('dtcBack').addEventListener('click',closeModuleDtcDetails);
    window.GreatScanDtc={DtcModuleState,startFullDtcScan,pollDtc,openModuleDtcDetails};
    async function poll(){try{const response=await fetch('/api/status',{cache:'no-store'});if(!response.ok)throw 0;const d=await response.json();derive(d);outputs.forEach(el=>show(el,d[el.dataset.key]));updateSteeringGraphic(d.steeringAngle);updateDimming(d.cornerLampDim);updateDtcEngineWarning(d.rpm);const c2=can2Label(d);can2ref.textContent=c2;can2ref.className=d.can2DiagnosticLive?'online':'';document.querySelectorAll('.can2-copy').forEach(el=>{el.textContent=c2;el.className='can2-copy '+(d.can2DiagnosticLive?'online':'')});connectionNotice.hidden=true;link.textContent=(d.can1Traffic||d.can2Traffic)?'CAN LIVE':'NO CAN DATA';link.className=(d.can1Traffic||d.can2Traffic)?'link online':'link';bus.textContent='CAN1 '+(d.can1Traffic?'LIVE':'IDLE')+' | CAN2 '+c2}catch(error){connectionNotice.hidden=false;link.textContent='WAITING';link.className='link';can2ref.textContent='--';can2ref.className='';document.querySelectorAll('.can2-copy').forEach(el=>{el.textContent='--';el.className='can2-copy'})}}
    document.querySelectorAll('#tabs button').forEach(button=>button.addEventListener('click',()=>{document.querySelectorAll('#tabs button').forEach(item=>item.classList.toggle('active',item===button));document.querySelectorAll('.page').forEach(page=>page.classList.toggle('active',page.id===button.dataset.page));if(button.dataset.page==='dtc')pollDtc()}));
    document.querySelectorAll('.trip-switch button').forEach(button=>button.addEventListener('click',()=>{document.querySelectorAll('.trip-switch button').forEach(item=>item.classList.toggle('active',item===button));document.querySelectorAll('.trip-pane').forEach(pane=>pane.classList.toggle('active',pane.id===button.dataset.trip))}));
    const reset=document.getElementById('resetTrip');let resetTimer=null;function cancelReset(){if(resetTimer)clearTimeout(resetTimer);resetTimer=null;reset.classList.remove('holding')}function startReset(event){event.preventDefault();cancelReset();reset.classList.add('holding');resetTimer=setTimeout(async()=>{resetTimer=null;try{const response=await fetch('/api/trip/reset',{method:'POST'});if(!response.ok)throw 0;reset.textContent='TRIP A RESET';poll()}catch(error){reset.textContent='RESET FAILED'}reset.classList.remove('holding');setTimeout(()=>reset.textContent='HOLD TO RESET TRIP A',1500)},1200)}reset.addEventListener('pointerdown',startReset);['pointerup','pointercancel','pointerleave'].forEach(name=>reset.addEventListener(name,cancelReset));
    let obdScanActive=false,obdPollBusy=false;
    const obdMessage=document.getElementById('obdDtcMessage'),obdResults=document.getElementById('obdDtcResults');
    async function pollObdDtc(){
      if(obdPollBusy)return;obdPollBusy=true;
      const hex=value=>'0x'+Number(value).toString(16).toUpperCase().padStart(2,'0');
      try{
        const response=await fetch('/api/dtc/obd/status',{cache:'no-store'});if(!response.ok)throw Error('OBD backend unavailable');
        const data=await response.json();obdScanActive=data.phase==='scanning';
        obdMessage.textContent=`${data.phase||'notScanned'} · ${data.completedModes||0}/3 modes · log overwritten frames: ${data.traceDroppedFrames||0}`;
        document.getElementById('startObdDtc').disabled=obdScanActive;
        obdResults.innerHTML=(data.modules||[]).map(module=>`<details><summary>${escapeHtml(module.moduleName)} · ${escapeHtml(module.responseId)}</summary>${(module.results||[]).map(result=>`<article class="dtc-record"><h3>${escapeHtml(result.category)} · ${escapeHtml(result.state)}</h3><p>${escapeHtml((result.codes||[]).join(', ')||(result.state==='noDtcs'?'No codes reported':'No valid code list'))}</p>${result.negativeResponseCode?`<p>NRC ${hex(result.negativeResponseCode)}: ${escapeHtml(result.negativeResponseName)}</p>`:''}<p style="overflow-wrap:anywhere">Raw: ${escapeHtml(result.rawResponse||'No complete response')}</p></article>`).join('')}</details>`).join('');
      }catch(error){obdMessage.textContent='Unable to read OBD scan status; retry or check connection.'}finally{obdPollBusy=false}
    }
    document.getElementById('startObdDtc').addEventListener('click',async()=>{
      try{const response=await fetch('/api/dtc/obd/scan',{method:'POST'});if(!response.ok)throw Error('Busy or CAN1 unavailable');obdScanActive=true;await pollObdDtc()}
      catch(error){obdMessage.textContent='Scan not started: another scan/export is active, CAN1 is unavailable, or connection failed.'}
    });
    document.getElementById('cancelDtc').addEventListener('click',async()=>{
      try{const response=await fetch('/api/dtc/cancel',{method:'POST'});if(!response.ok)throw Error('Cancel failed');await pollObdDtc();await pollDtc()}
      catch(error){obdMessage.textContent='Stop request failed; check connection.'}
    });
    renderDtcOverview();poll();pollDtc();pollObdDtc();setInterval(poll,500);setInterval(()=>{if(dtcScan.phase==='scanning')pollDtc();if(obdScanActive)pollObdDtc()},650);
  </script>
</body>
</html>
)HTML";
}

bool WebDashboard::begin(
    const StatusProvider statusProvider,
    const ActionHandler resetTripAHandler,
    const StatusProvider dtcStatusProvider,
    const ActionHandler startDtcScanHandler,
    const StatusProvider savedDtcProvider,
    const StatusProvider obdStatusProvider,
    const ActionHandler startObdHandler,
    const ActionHandler cancelDiagnosticHandler,
    const StatusProvider diagnosticTraceProvider)
{
    if (!statusProvider || !resetTripAHandler || !dtcStatusProvider || !startDtcScanHandler || !savedDtcProvider ||
        !obdStatusProvider || !startObdHandler || !cancelDiagnosticHandler || !diagnosticTraceProvider)
    {
        return false;
    }
    statusProvider_ = statusProvider;
    resetTripAHandler_ = resetTripAHandler;
    dtcStatusProvider_ = dtcStatusProvider;
    startDtcScanHandler_ = startDtcScanHandler;
    savedDtcProvider_ = savedDtcProvider;
    obdStatusProvider_ = obdStatusProvider;
    startObdHandler_ = startObdHandler;
    cancelDiagnosticHandler_ = cancelDiagnosticHandler;
    diagnosticTraceProvider_ = diagnosticTraceProvider;

    WiFi.mode(WIFI_AP);
    const IPAddress address(ProjectConfig::kApIpA, ProjectConfig::kApIpB, ProjectConfig::kApIpC, ProjectConfig::kApIpD);
    const IPAddress subnet(255, 255, 255, 0);
    if (!WiFi.softAPConfig(address, address, subnet))
    {
        return false;
    }
    if (!WiFi.softAP(ProjectConfig::kApSsid, ProjectConfig::kApPassword, 1))
    {
        return false;
    }

    server_.on("/", HTTP_GET, [this]() {
        server_.sendHeader("Cache-Control", "no-cache");
        server_.send_P(200, "text/html; charset=utf-8", DASHBOARD_HTML);
    });
    server_.on("/manifest.json", HTTP_GET, [this]() {
        server_.sendHeader("Cache-Control", "public, max-age=3600");
        server_.send_P(200, "application/manifest+json", WEB_APP_MANIFEST);
    });
    server_.on("/apple-touch-icon.png", HTTP_GET, [this]() {
        server_.sendHeader("Cache-Control", "public, max-age=86400");
        server_.send_P(200, "image/png", reinterpret_cast<const char *>(APPLE_TOUCH_ICON), sizeof(APPLE_TOUCH_ICON));
    });
    server_.on("/icon-192.png", HTTP_GET, [this]() {
        server_.sendHeader("Cache-Control", "public, max-age=86400");
        server_.send_P(200, "image/png", reinterpret_cast<const char *>(WEB_APP_ICON_192), sizeof(WEB_APP_ICON_192));
    });
    server_.on("/icon-512.png", HTTP_GET, [this]() {
        server_.sendHeader("Cache-Control", "public, max-age=86400");
        server_.send_P(200, "image/png", reinterpret_cast<const char *>(WEB_APP_ICON_512), sizeof(WEB_APP_ICON_512));
    });
    server_.on("/api/status", HTTP_GET, [this]() {
        server_.sendHeader("Cache-Control", "no-store, no-cache, must-revalidate, max-age=0");
        server_.send(200, "application/json", statusProvider_());
    });
    server_.on("/api/trip/reset", HTTP_POST, [this]() {
        server_.sendHeader("Cache-Control", "no-store");
        if (resetTripAHandler_())
            server_.send(204, "text/plain", "");
        else
            server_.send(500, "text/plain", "Trip reset failed");
    });
    server_.on("/api/dtc/saved/latest", HTTP_GET, [this]() {
        server_.sendHeader("Cache-Control", "no-store");
        server_.send(200, "application/json", savedDtcProvider_());
    });
    server_.on("/api/dtc/status", HTTP_GET, [this]() {
        server_.sendHeader("Cache-Control", "no-store, no-cache, must-revalidate, max-age=0");
        server_.send(200, "application/json", dtcStatusProvider_());
    });
    server_.on("/api/dtc/scan", HTTP_POST, [this]() {
        server_.sendHeader("Cache-Control", "no-store");
        if (startDtcScanHandler_())
            server_.send(202, "application/json", "{\"accepted\":true}");
        else
            server_.send(409, "application/json", "{\"accepted\":false,\"message\":\"A DTC scan is already running\"}");
    });
    server_.on("/api/dtc/obd/status", HTTP_GET, [this]() {
        server_.sendHeader("Cache-Control", "no-store");
        server_.send(200, "application/json", obdStatusProvider_());
    });
    server_.on("/api/dtc/obd/scan", HTTP_POST, [this]() {
        server_.sendHeader("Cache-Control", "no-store");
        const bool accepted = startObdHandler_();
        server_.send(accepted ? 202 : 409, "application/json", accepted ? "{\"accepted\":true}" : "{\"accepted\":false}");
    });
    server_.on("/api/dtc/cancel", HTTP_POST, [this]() {
        server_.sendHeader("Cache-Control", "no-store");
        cancelDiagnosticHandler_();
        server_.send(200, "application/json", "{\"stopped\":true}");
    });
    server_.on("/api/dtc/trace.csv", HTTP_GET, [this]() {
        server_.sendHeader("Cache-Control", "no-store");
        server_.sendHeader("Content-Disposition", "attachment; filename=greatscan-dtc-trace.csv");
        server_.send(200, "text/csv", diagnosticTraceProvider_());
    });
    server_.onNotFound([this]() { server_.send(404, "text/plain", "Not found"); });
    server_.begin();
    return true;
}

void WebDashboard::tick()
{
    server_.handleClient();
}
