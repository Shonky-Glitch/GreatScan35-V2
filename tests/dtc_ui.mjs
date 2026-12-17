import assert from 'node:assert/strict';
import {readFile} from 'node:fs/promises';
import vm from 'node:vm';

const source = await readFile(new URL('../src/network/web_dashboard.cpp', import.meta.url), 'utf8');
const script = source.match(/<script>([\s\S]*?)<\/script>/)[1];
const elements = new Map();
function element() {
  return {innerHTML:'', textContent:'', hidden:false, dataset:{}, handlers:{},
    classList:{toggle(){},add(){},remove(){}}, setAttribute(){},
    addEventListener(name, handler){this.handlers[name]=handler;}};
}
for (const match of source.matchAll(/id="([^"]+)"/g)) elements.set(match[1], element());
const module = {moduleName:'BdyCM',fullName:'Body Control Module',state:'dtcsPresent',
  dtcCount:1,bus:1,requestId:'0x726',responseId:'0x72e',completedMs:500,
  availabilityMask:0xCA,requestStatusMask:0x8F,rawResponse:'59 02 CA C2 53 87 0A',
  dtcs:[{code:'U0253:87',statusByte:0x0A,raw:'C2 53 87 0A'}]};
const scan = {phase:'complete',completed:14,total:14,sessionId:'current',startedMs:100,
  epochSeconds:null,modules:[module],engineState:'unknown',rpm:null,odometerKm:null};
let saved = {...scan,sessionId:'saved'}, savedFetch;
const requests = [];
const context = vm.createContext({console,window:{},Date,setTimeout,clearTimeout,setInterval(){},
  document:{getElementById:id=>elements.get(id)||null,querySelectorAll:()=>[],
    querySelector:()=>element(),body:element()},
  fetch:async(url,options)=>{
    requests.push({url,options});
    if(url==='/api/dtc/saved/latest' && savedFetch)return savedFetch;
    return {ok:true,json:async()=>url==='/api/status'?{}:url==='/api/dtc/saved/latest'?saved:scan};
  }});
vm.runInContext(script,context);
const settle = async()=>{for(let i=0;i<10;i++)await Promise.resolve();};
await settle();
const evaluate=code=>vm.runInContext(code,context);
evaluate("openModuleDtcDetails('BdyCM')");
assert.match(elements.get('dtcDetailTitle').innerHTML,/0x726/);
assert.match(elements.get('dtcDetailRecords').innerHTML,/confirmedDTC/);
assert.match(elements.get('dtcDetailRecords').innerHTML,/Description unavailable/);
assert.match(elements.get('dtcDetailRecords').innerHTML,/59 02 CA C2 53 87 0A/);
module.dtcs.push({code:'P0218:49',description:'Transmission <Fluid> "Overtemperature"',
  descriptionSource:'FORD_REFERENCE',statusByte:8,raw:'02 18 49 08'});
const secondModule={...module,moduleName:'PCM',requestId:'0x7e0',responseId:'0x7e8',
  dtcs:[{...module.dtcs[1],statusByte:4,raw:'02 18 49 04'}]};
scan.modules.push(secondModule);
evaluate("openModuleDtcDetails('BdyCM')");
assert.match(elements.get('dtcDetailRecords').innerHTML,/P0218:49/);
assert.match(elements.get('dtcDetailRecords').innerHTML,/Transmission &lt;Fluid&gt;/);
assert.match(elements.get('dtcDetailRecords').innerHTML,/FORD_REFERENCE/);
assert.match(elements.get('dtcDetailRecords').innerHTML,/U0253:87/); // Miss remains visible beside hit.
assert.match(elements.get('dtcDetailRecords').innerHTML,/02 18 49 08/);
evaluate("openModuleDtcDetails('PCM')");
assert.match(elements.get('dtcDetailRecords').innerHTML,/02 18 49 04/);
assert.doesNotMatch(elements.get('dtcDetailRecords').innerHTML,/02 18 49 08/);
assert.match(elements.get('dtcDetailTitle').innerHTML,/0x7e0/);
assert.equal(evaluate('dtcStatusText({statusByte:4},0xCA)'),'0x04');
assert.match(evaluate('dtcStatusText({statusByte:4},0xFF)'),/pendingDTC/);
assert.equal(evaluate("dtcStateLabel({state:'noResponse',dtcCount:0})"),'NO RESPONSE');
assert.equal(evaluate("dtcStateLabel({state:'error',dtcCount:0})"),'ERROR');
assert.equal(evaluate("dtcStateLabel({state:'error',readUnsupported:true,dtcCount:0})"),'UNSUPPORTED');
await elements.get('viewSavedDtc').handlers.click();
assert.equal(evaluate('dtcScan.sessionId'),'saved');
evaluate("openModuleDtcDetails('BdyCM')");
assert.match(elements.get('dtcDetailRecords').innerHTML,/FORD_REFERENCE/);
assert.match(elements.get('dtcDetailRecords').innerHTML,/P0218:49/);
assert.match(elements.get('dtcState').innerHTML,/Latest saved scan/);
assert.doesNotMatch(elements.get('dtcState').innerHTML,/id="startDtcScan"/);
const count=requests.length;
await evaluate('pollDtc()');
await evaluate('startFullDtcScan()');
assert.equal(requests.length,count); // Viewing a saved scan cannot initiate diagnostics.
await elements.get('viewLiveDtc').handlers.click();
await settle();
assert.equal(evaluate('dtcScan.sessionId'),'current');
saved={available:false,message:'No saved baseline available'};
await elements.get('viewSavedDtc').handlers.click();
await settle();
assert.equal(evaluate('viewingSavedDtc'),false);
assert.match(elements.get('dtcSavedMessage').textContent,/No saved baseline/);
// An old saved response arriving after BACK must never replace the current scan.
let resolveSaved;
savedFetch=new Promise(resolve=>{resolveSaved=resolve;});
const loading=elements.get('viewSavedDtc').handlers.click();
await elements.get('viewLiveDtc').handlers.click();
resolveSaved({ok:true,json:async()=>({...scan,sessionId:'stale-saved'})});
await loading;await settle();
assert.equal(evaluate('dtcScan.sessionId'),'current');
evaluate('updateDtcEngineWarning(800)');
assert.match(elements.get('dtcEngineWarning').textContent,/ENGINE RUNNING/);
assert.equal(requests.some(request=>/clear/i.test(request.url)),false);
console.log('DTC UI tests passed: details, status masks, saved/current navigation, unavailable baseline, response race, no writes.');
