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
    *{box-sizing:border-box} body{margin:0;min-height:100vh;background:linear-gradient(145deg,#101820,#15242b 58%,#263139);color:var(--text);font-family:Arial,sans-serif}
    header{position:sticky;top:0;z-index:2;display:flex;align-items:center;justify-content:space-between;padding:18px;background:rgba(16,24,32,.95);border-bottom:1px solid var(--line)}
    h1{margin:0;font-size:1.35rem}.link{font-weight:800;color:var(--bad)}.link.online{color:var(--good)}
    main{width:min(100%,900px);margin:auto;padding:14px 12px 32px}.primary,.grid,.can2-reference{display:grid}.primary{grid-template-columns:repeat(4,1fr)}.grid{grid-template-columns:repeat(3,1fr)}
    .primary,.group{border:1px solid var(--line);background:var(--panel)}.hero{text-align:center;padding:24px 6px;border-right:1px solid var(--line)}.hero:last-child{border:0}
    label,.group h2,.metric span{color:var(--muted)}.hero output{display:block;color:var(--hot);font:800 clamp(1.8rem,9vw,3.1rem) Consolas,monospace;margin-top:6px}
    .can2-reference{grid-template-columns:1fr 1fr;margin-top:10px;border:1px solid var(--line);background:var(--panel)}.can2-reference div{padding:11px 14px}.can2-reference div+div{border-left:1px solid var(--line)}.can2-reference label,.can2-reference output{display:block}.can2-reference output{margin-top:5px;font:700 1rem Consolas,monospace}.can2-reference .online{color:var(--good)}
    .group{margin-top:18px;border-top:3px solid var(--hot)}.group h2{margin:0;padding:14px;border-bottom:1px solid var(--line);font-size:1rem;text-transform:uppercase}
    .metric{min-width:0;padding:14px;border-right:1px solid var(--line);border-bottom:1px solid var(--line)}.metric:nth-child(3n){border-right:0}.metric span,.metric output{display:block}.metric output{margin-top:7px;font:700 1.1rem Consolas,monospace}
    footer{text-align:center;color:var(--muted);padding:18px}.bus{font:700 .95rem Consolas,monospace;color:var(--muted)}
    @media(max-width:600px){.primary{grid-template-columns:repeat(2,1fr)}.hero:nth-child(2){border-right:0}.hero:nth-child(-n+2){border-bottom:1px solid var(--line)}.grid{grid-template-columns:repeat(2,1fr)}.metric:nth-child(3n){border-right:1px solid var(--line)}.metric:nth-child(2n){border-right:0}.can2-reference{grid-template-columns:1fr}.can2-reference div+div{border-left:0;border-top:1px solid var(--line)}}
  </style>
</head>
<body>
  <header><h1>GREATSCAN 3.5 V2</h1><span id="link" class="link">CONNECTING</span></header>
  <main>
    <section class="primary">
      <div class="hero"><label>RPM</label><output data-key="rpm">--</output></div>
      <div class="hero"><label>SPEED</label><output data-key="speed" data-unit=" km/h">--</output></div>
      <div class="hero"><label>COOLANT</label><output data-key="coolant" data-unit=" C">--</output></div>
      <div class="hero"><label>BOOST</label><output data-key="boostPsi" data-unit=" psi">--</output></div>
    </section>
    <section class="can2-reference">
      <div><label>CAN2 REFERENCE</label><output id="can2ref">--</output></div>
      <div><label>IPC ODOMETER 404C</label><output data-key="odometer" data-unit=" km">--</output></div>
    </section>
    <section class="group"><h2>Engine</h2><div class="grid">
      <div class="metric"><span>Engine load</span><output data-key="load" data-unit=" %">--</output></div>
      <div class="metric"><span>MAP</span><output data-key="map" data-unit=" kPa">--</output></div>
      <div class="metric"><span>Air charge</span><output data-key="act" data-unit=" C">--</output></div>
      <div class="metric"><span>MAF</span><output data-key="maf" data-unit=" g/s">--</output></div>
      <div class="metric"><span>Fuel rate</span><output data-key="fuelRate" data-unit=" L/h">--</output></div>
      <div class="metric"><span>Rail pressure</span><output data-key="rail" data-unit=" MPa">--</output></div>
      <div class="metric"><span>Desired pressure</span><output data-key="desiredRail" data-unit=" MPa">--</output></div>
      <div class="metric"><span>DPF soot</span><output data-key="dpf" data-unit=" %">--</output></div>
      <div class="metric"><span>EGT13 pre-DPF</span><output data-key="egt13" data-unit=" C">--</output></div>
      <div class="metric"><span>EGT12 post-DPF</span><output data-key="egt12" data-unit=" C">--</output></div>
      <div class="metric"><span>Module voltage</span><output data-key="moduleVoltage" data-unit=" V">--</output></div>
    </div></section>
    <section class="group"><h2>PCM test gauges</h2><div class="grid">
      <div class="metric"><span>Intake temperature</span><output data-key="intakeAir" data-unit=" C">--</output></div>
      <div class="metric"><span>Fuel level</span><output data-key="fuelLevel" data-unit=" %">--</output></div>
      <div class="metric"><span>Throttle</span><output data-key="throttle" data-unit=" %">--</output></div>
      <div class="metric"><span>Oil temperature</span><output data-key="oilTemp" data-unit=" C">--</output></div>
      <div class="metric"><span>Fuel temperature</span><output data-key="fuelTemp" data-unit=" C">--</output></div>
      <div class="metric"><span>Ambient temperature</span><output data-key="ambient" data-unit=" C">--</output></div>
      <div class="metric"><span>PCM supply voltage F442</span><output data-key="pcmSupplyVoltage" data-unit=" V">--</output></div>
      <div class="metric"><span>TEST-F433 raw</span><output data-key="pcmF433">--</output></div>
      <div class="metric"><span>TEST-F43C raw</span><output data-key="pcmF43C">--</output></div>
      <div class="metric"><span>TEST-033C raw</span><output data-key="pcm033C">--</output></div>
      <div class="metric"><span>TEST-035A raw</span><output data-key="pcm035A">--</output></div>
      <div class="metric"><span>TEST-03BA raw</span><output data-key="pcm03BA">--</output></div>
      <div class="metric"><span>TEST-0914 raw</span><output data-key="pcm0914">--</output></div>
      <div class="metric"><span>TEST-0915 raw</span><output data-key="pcm0915">--</output></div>
      <div class="metric"><span>TEST-9800 raw</span><output data-key="pcm9800">--</output></div>
    </div></section>
    <section class="group"><h2>Vehicle and battery test gauges</h2><div class="grid">
      <div class="metric"><span>ATF DID 1E1C raw</span><output data-key="atfRaw">--</output></div>
      <div class="metric"><span>Battery SOC</span><output data-key="batterySoc" data-unit=" %">--</output></div>
      <div class="metric"><span>Battery voltage</span><output data-key="batteryVoltage" data-unit=" V">--</output></div>
      <div class="metric"><span>Battery current</span><output data-key="batteryCurrent" data-unit=" A">--</output></div>
      <div class="metric"><span>Battery temperature</span><output data-key="batteryTemp" data-unit=" C">--</output></div>
    </div></section>
    <footer><div id="bus" class="bus">CAN1 -- | CAN2 --</div><div>Values change to -- when CAN data becomes stale.</div></footer>
  </main>
  <script>
    const outputs=[...document.querySelectorAll('output[data-key]')],link=document.getElementById('link'),bus=document.getElementById('bus'),can2ref=document.getElementById('can2ref');
    function show(el,value){el.textContent=(value===null||value===undefined)?'--':value+(el.dataset.unit||'')}
    function can2Label(d){if(!d.can2Started)return'FAILED';const m=[];if(d.can2GwmPresent)m.push('GWM');if(d.can2IpcPresent)m.push('IPC');const found=(d.can2ResponderCount??m.length)+'/2',names=m.length?' '+m.join('+'):'';if(d.can2Discovering)return'DISCOVERING '+found+names;if(d.can2DiscoveryWaiting)return'NO MODULES (RETRYING)';return(d.can2DiagnosticLive?'LIVE ':'IDLE ')+found+names}
    async function poll(){try{const r=await fetch('/api/status',{cache:'no-store'});if(!r.ok)throw 0;const d=await r.json();d.boostPsi=d.boost===null?null:(d.boost*.14503774).toFixed(1);outputs.forEach(e=>show(e,d[e.dataset.key]));const c2=can2Label(d);can2ref.textContent=c2;can2ref.className=d.can2DiagnosticLive?'online':'';link.textContent=(d.can1Traffic||d.can2Traffic)?'CAN LIVE':'NO CAN DATA';link.className=(d.can1Traffic||d.can2Traffic)?'link online':'link';bus.textContent='CAN1 '+(d.can1Traffic?'LIVE':'IDLE')+' | CAN2 '+c2}catch(e){link.textContent='WIFI OFFLINE';link.className='link';can2ref.textContent='--';can2ref.className=''}}
    poll();setInterval(poll,500);
  </script>
</body>
</html>
)HTML";
}

bool WebDashboard::begin(const StatusProvider statusProvider)
{
    if (!statusProvider)
    {
        return false;
    }
    statusProvider_ = statusProvider;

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
    server_.onNotFound([this]() { server_.send(404, "text/plain", "Not found"); });
    server_.begin();
    return true;
}

void WebDashboard::tick()
{
    server_.handleClient();
}
