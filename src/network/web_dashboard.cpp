#include "web_dashboard.h"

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
  <title>GreatScan 3.5 V2</title>
  <style>
    :root{color-scheme:dark;--bg:#101820;--panel:#17232d;--line:#32414c;--text:#f4f1e8;--muted:#9eabb3;--hot:#ffb000;--good:#3ddc97;--bad:#ff5a5f}
    *{box-sizing:border-box}body{margin:0;min-height:100vh;background:linear-gradient(145deg,#101820,#15242b 58%,#263139);color:var(--text);font-family:Arial,sans-serif}
    header{position:sticky;top:0;z-index:4;display:flex;align-items:center;justify-content:space-between;padding:17px 18px;background:rgba(16,24,32,.97);border-bottom:1px solid var(--line)}
    h1{margin:0;font-size:1.25rem}.link{font-weight:800;color:var(--bad)}.link.online{color:var(--good)}
    nav{position:sticky;top:59px;z-index:3;display:flex;gap:5px;overflow-x:auto;padding:8px 10px;background:rgba(16,24,32,.97);border-bottom:1px solid var(--line);scrollbar-width:none}
    nav::-webkit-scrollbar{display:none}button{font:700 .83rem Arial,sans-serif;color:var(--muted);background:var(--panel);border:1px solid var(--line);border-radius:7px;padding:9px 12px;white-space:nowrap}button.active{color:#101820;background:var(--hot);border-color:var(--hot)}
    main{width:min(100%,960px);margin:auto;padding:12px 12px 32px}.page{display:none}.page.active{display:block}
    .primary,.grid,.reference,.trip-grid{display:grid;gap:1px;background:var(--line);border:1px solid var(--line)}.primary{grid-template-columns:repeat(3,1fr)}.grid{grid-template-columns:repeat(3,1fr)}.reference{grid-template-columns:1fr 1fr;margin-top:10px}.trip-grid{grid-template-columns:repeat(2,1fr)}
    .hero,.metric,.reference>div{min-width:0;background:var(--panel)}.hero{text-align:center;padding:20px 6px}.hero label,.metric span,.reference label,.group h2,.hint{color:var(--muted)}
    .hero output{display:block;color:var(--hot);font:800 clamp(1.7rem,8vw,2.8rem) Consolas,monospace;margin-top:6px;white-space:nowrap}.hero small,.metric small{display:block;margin-top:5px;color:#71818b;font-size:.7rem}
    .reference>div{padding:11px 14px}.reference output{display:block;margin-top:5px;font:700 1rem Consolas,monospace}.reference .online{color:var(--good)}
    .group{margin-top:14px;border:1px solid var(--line);border-top:3px solid var(--hot);background:var(--panel)}.group h2{margin:0;padding:12px 14px;border-bottom:1px solid var(--line);font-size:.9rem;text-transform:uppercase}.group .grid{border:0}
    .metric{padding:13px}.metric span,.metric output{display:block}.metric output{margin-top:7px;font:700 1.08rem Consolas,monospace;word-break:break-word}
    .trip-switch{display:flex;gap:8px;margin:0 0 10px}.trip-switch button{flex:1}.trip-pane{display:none}.trip-pane.active{display:block}.trip-economy{margin-bottom:10px;border-top:3px solid var(--hot)}
    .reset{width:100%;margin-top:14px;padding:14px;color:var(--bad);background:transparent;border-color:var(--bad);touch-action:none}.reset.holding{color:#101820;background:var(--bad)}
    footer{text-align:center;color:var(--muted);padding:20px 8px}.bus{font:700 .92rem Consolas,monospace}.hint{margin-top:8px;font-size:.8rem}
    @media(max-width:600px){.primary,.grid{grid-template-columns:repeat(2,1fr)}.hero{padding:18px 5px}.metric{padding:12px 10px}nav{top:58px}}
  </style>
</head>
<body>
  <header><h1>GREATSCAN 3.5 V2</h1><span id="link" class="link">CONNECTING</span></header>
  <nav id="tabs">
    <button class="active" data-page="drive">DRIVE</button><button data-page="trip">TRIP</button><button data-page="engine">ENGINE</button><button data-page="dpf">FUEL/DPF</button><button data-page="trans">TRANS</button><button data-page="vehicle">VEHICLE</button><button data-page="reference">REFERENCE</button>
  </nav>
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
      <div class="reference">
        <div><label>CAN2 / IPC</label><output id="can2ref">--</output></div>
        <div><label>ODOMETER · IPC 404C</label><output data-key="odometer" data-decimals="1" data-unit=" km">--</output></div>
      </div>
      <div class="group"><h2>Driving detail</h2><div class="grid">
        <div class="metric"><span>Actual engaged gear</span><output data-key="engagedGear" data-format="gear">--</output><small>PCM 1E1F</small></div>
        <div class="metric"><span>Commanded gear</span><output data-key="commandedGear" data-format="gear">--</output><small>TCM 1E12</small></div>
        <div class="metric"><span>Range selector</span><output data-key="rangeSelector" data-format="range">--</output><small>TCM 1E23</small></div>
        <div class="metric"><span>Instant economy</span><output data-key="economyDisplay">--</output></div>
        <div class="metric"><span>Fuel rate</span><output data-key="fuelRate" data-decimals="2" data-unit=" L/h">--</output></div>
        <div class="metric"><span>Outside temperature</span><output data-key="outsideAir" data-decimals="1" data-unit=" °C">--</output><small>PCM DD05</small></div>
      </div></div>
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
      <div class="group"><h2>Vehicle and battery</h2><div class="grid">
        <div class="metric"><span>Battery state of charge</span><output data-key="batterySoc" data-decimals="0" data-unit=" %">--</output><small>BdyCM 4028</small></div>
        <div class="metric"><span>Battery voltage</span><output data-key="batteryVoltage" data-decimals="2" data-unit=" V">--</output><small>BdyCM 402A</small></div>
        <div class="metric"><span>Battery current</span><output data-key="batteryCurrent" data-decimals="1" data-unit=" A">--</output><small>BdyCM 402B</small></div>
        <div class="metric"><span>Battery temperature</span><output data-key="batteryTemp" data-decimals="1" data-unit=" °C">--</output><small>BdyCM 4029</small></div>
        <div class="metric"><span>Outside-air temperature</span><output data-key="outsideAir" data-decimals="1" data-unit=" °C">--</output><small>PCM DD05</small></div>
        <div class="metric"><span>Ambient temperature</span><output data-key="ambient" data-decimals="1" data-unit=" °C">--</output><small>PID 46</small></div>
        <div class="metric"><span>Distance with MIL on</span><output data-key="distanceMilOn" data-decimals="0" data-unit=" km">--</output><small>PID 21</small></div>
        <div class="metric"><span>Distance since codes cleared</span><output data-key="distanceSinceClear" data-decimals="0" data-unit=" km">--</output><small>PID 31</small></div>
      </div></div>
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
    const outputs=[...document.querySelectorAll('output[data-key]')],link=document.getElementById('link'),bus=document.getElementById('bus'),can2ref=document.getElementById('can2ref');
    const rangeNames={70:'P',60:'R',50:'N',46:'D',10:'S'},shiftNames={458752:'D',196608:'S',65536:'S−',131072:'S+'};
    function duration(value){if(value===null||value===undefined)return'--';const seconds=Math.max(0,Math.round(value)),h=Math.floor(seconds/3600),m=Math.floor(seconds%3600/60),s=seconds%60;return h?`${h}:${String(m).padStart(2,'0')}:${String(s).padStart(2,'0')}`:`${m}:${String(s).padStart(2,'0')}`}
    function gear(value){return Number.isFinite(value)&&value>=1&&value<=10?String(Math.round(value)):'--'}
    function formatted(el,value){if(value===null||value===undefined)return'--';if(el.dataset.format==='duration')return duration(value);if(el.dataset.format==='gear')return gear(value);if(el.dataset.format==='range')return rangeNames[value]||'--';if(el.dataset.format==='shift')return shiftNames[value]||'--';if(typeof value==='number'&&el.dataset.decimals!==undefined)value=value.toFixed(Number(el.dataset.decimals));return value+(el.dataset.unit||'')}
    function show(el,value){el.textContent=formatted(el,value)}
    function can2Label(d){if(!d.can2Started)return'FAILED';const m=[];if(d.can2GwmPresent)m.push('GWM');if(d.can2IpcPresent)m.push('IPC');const found=(d.can2ResponderCount??m.length)+'/2',names=m.length?' '+m.join('+'):'';if(d.can2Discovering)return'DISCOVERING '+found+names;if(d.can2DiscoveryWaiting)return'NO MODULES (RETRYING)';return(d.can2DiagnosticLive?'LIVE ':'IDLE ')+found+names}
    function derive(d){d.primarySpeed=d.speedHigh??d.speed;d.boostPsi=d.boost===null?null:d.boost*.14503774;d.driveMaxBoostPsi=d.driveMaxBoost===null?null:d.driveMaxBoost*.14503774;d.tripAMaxBoostPsi=d.tripAMaxBoost===null?null:d.tripAMaxBoost*.14503774;const selector=rangeNames[d.rangeSelector],engaged=gear(d.engagedGear);d.gearDisplay=selector?(engaged!=='--'&&(selector==='D'||selector==='S')?selector+' · '+engaged:selector):engaged;d.economyDisplay=d.instantEconomy!==null?Number(d.instantEconomy).toFixed(1)+' L/100 km':(d.engineRunning&&d.fuelRate!==null?Number(d.fuelRate).toFixed(2)+' L/h':'--')}
    async function poll(){try{const response=await fetch('/api/status',{cache:'no-store'});if(!response.ok)throw 0;const d=await response.json();derive(d);outputs.forEach(el=>show(el,d[el.dataset.key]));const c2=can2Label(d);can2ref.textContent=c2;can2ref.className=d.can2DiagnosticLive?'online':'';document.querySelectorAll('.can2-copy').forEach(el=>{el.textContent=c2;el.className='can2-copy '+(d.can2DiagnosticLive?'online':'')});link.textContent=(d.can1Traffic||d.can2Traffic)?'CAN LIVE':'NO CAN DATA';link.className=(d.can1Traffic||d.can2Traffic)?'link online':'link';bus.textContent='CAN1 '+(d.can1Traffic?'LIVE':'IDLE')+' | CAN2 '+c2}catch(error){link.textContent='WIFI OFFLINE';link.className='link';can2ref.textContent='--';can2ref.className='';document.querySelectorAll('.can2-copy').forEach(el=>{el.textContent='--';el.className='can2-copy'})}}
    document.querySelectorAll('#tabs button').forEach(button=>button.addEventListener('click',()=>{document.querySelectorAll('#tabs button').forEach(item=>item.classList.toggle('active',item===button));document.querySelectorAll('.page').forEach(page=>page.classList.toggle('active',page.id===button.dataset.page))}));
    document.querySelectorAll('.trip-switch button').forEach(button=>button.addEventListener('click',()=>{document.querySelectorAll('.trip-switch button').forEach(item=>item.classList.toggle('active',item===button));document.querySelectorAll('.trip-pane').forEach(pane=>pane.classList.toggle('active',pane.id===button.dataset.trip))}));
    const reset=document.getElementById('resetTrip');let resetTimer=null;function cancelReset(){if(resetTimer)clearTimeout(resetTimer);resetTimer=null;reset.classList.remove('holding')}function startReset(event){event.preventDefault();cancelReset();reset.classList.add('holding');resetTimer=setTimeout(async()=>{resetTimer=null;try{const response=await fetch('/api/trip/reset',{method:'POST'});if(!response.ok)throw 0;reset.textContent='TRIP A RESET';poll()}catch(error){reset.textContent='RESET FAILED'}reset.classList.remove('holding');setTimeout(()=>reset.textContent='HOLD TO RESET TRIP A',1500)},1200)}reset.addEventListener('pointerdown',startReset);['pointerup','pointercancel','pointerleave'].forEach(name=>reset.addEventListener(name,cancelReset));
    poll();setInterval(poll,500);
  </script>
</body>
</html>
)HTML";
}

bool WebDashboard::begin(const StatusProvider statusProvider, const ActionHandler resetTripAHandler)
{
    if (!statusProvider || !resetTripAHandler)
    {
        return false;
    }
    statusProvider_ = statusProvider;
    resetTripAHandler_ = resetTripAHandler;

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

    server_.on("/", HTTP_GET, [this]() { server_.send_P(200, "text/html", DASHBOARD_HTML); });
    server_.on("/api/status", HTTP_GET, [this]() {
        server_.sendHeader("Cache-Control", "no-store");
        server_.send(200, "application/json", statusProvider_());
    });
    server_.on("/api/trip/reset", HTTP_POST, [this]() {
        if (resetTripAHandler_())
            server_.send(204, "text/plain", "");
        else
            server_.send(500, "text/plain", "Trip reset failed");
    });
    server_.onNotFound([this]() { server_.send(404, "text/plain", "Not found"); });
    server_.begin();
    return true;
}

void WebDashboard::tick()
{
    server_.handleClient();
}
