import assert from 'node:assert/strict';
import {readFile} from 'node:fs/promises';
import vm from 'node:vm';
const source=await readFile(new URL('../src/network/web_dashboard.cpp',import.meta.url),'utf8');
const script=source.match(/<script>([\s\S]*?)<\/script>/)[1];
const elements=new Map();
const element=()=>({innerHTML:'',textContent:'',hidden:false,disabled:false,dataset:{},handlers:{},
  classList:{toggle(){},add(){},remove(){}},setAttribute(){},addEventListener(event,handler){this.handlers[event]=handler;}});
for(const match of source.matchAll(/id="([^"]+)"/g))elements.set(match[1],element());
const result={category:'stored',state:'dtcsPresent',codes:['P0133'],rawResponse:'43 01 01 33',negativeResponseCode:0};
const obd={phase:'complete',completedModes:3,traceDroppedFrames:8,modules:[
  {moduleName:'PCM',responseId:'0x7e8',results:[result,{category:'pending',state:'noResponse',codes:[],rawResponse:''},
    {category:'permanent',state:'unsupported',negativeResponseCode:0x11,negativeResponseName:'serviceNotSupported',codes:[],rawResponse:'7F 0A 11'}]},
  {moduleName:'TCM',responseId:'0x7e9',results:[{category:'stored',state:'noDtcs',codes:[],rawResponse:'43 00'}]}
]};
let accepted=true,networkError=false; const requests=[];
const context=vm.createContext({console,window:{},Date,setTimeout,clearTimeout,setInterval(){},
  document:{getElementById:id=>elements.get(id)||null,querySelectorAll:()=>[],querySelector:()=>element(),body:element()},
  fetch:async(url,options)=>{
    requests.push({url,options}); if(networkError)throw Error('offline');
    if(url==='/api/dtc/obd/scan')return {ok:accepted};
    if(url==='/api/dtc/cancel'){obd.phase='cancelled';return {ok:true};}
    return {ok:true,json:async()=>url==='/api/dtc/obd/status'?obd:url==='/api/status'?{}:{phase:'notScanned',modules:[]}};
  }});
vm.runInContext(script,context);
const settle=async()=>{for(let i=0;i<12;i++)await Promise.resolve();};await settle();
assert.match(elements.get('obdDtcResults').innerHTML,/P0133/);
assert.match(elements.get('obdDtcResults').innerHTML,/TCM/);
assert.match(elements.get('obdDtcResults').innerHTML,/pending · noResponse/);
assert.match(elements.get('obdDtcResults').innerHTML,/permanent · unsupported/);
assert.match(elements.get('obdDtcResults').innerHTML,/serviceNotSupported/);
assert.match(elements.get('obdDtcResults').innerHTML,/No codes reported/);
assert.match(elements.get('obdDtcMessage').textContent,/overwritten frames: 8/);
obd.phase='scanning';await elements.get('startObdDtc').handlers.click();
assert.equal(elements.get('startObdDtc').disabled,true);
assert(requests.some(x=>x.url==='/api/dtc/obd/scan'&&x.options.method==='POST'));
accepted=false;await elements.get('startObdDtc').handlers.click();
assert.match(elements.get('obdDtcMessage').textContent,/Scan not started/);
await elements.get('cancelDtc').handlers.click();
assert.match(elements.get('obdDtcMessage').textContent,/cancelled/);
assert.equal(elements.get('startObdDtc').disabled,false);
result.codes=['<script>bad</script>'];
await vm.runInContext('pollObdDtc()',context);
assert.match(elements.get('obdDtcResults').innerHTML,/&lt;script&gt;/);
networkError=true;await vm.runInContext('pollObdDtc()',context);
assert.match(elements.get('obdDtcMessage').textContent,/Unable to read/);
assert(!requests.some(x=>/clear|reset|security/.test(x.url)));
console.log('OBD UI tests passed: ECU separation, category/state distinctions, raw data, log loss, scan, cancel, failure, escaping.');
