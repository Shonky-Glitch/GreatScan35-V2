#include "dashboard.h"
#include "display_link.h"
#include "dtc_ui.h"
#include <cmath>
namespace Dashboard {
using namespace Telemetry;
namespace {
constexpr uint16_t Bg=0x0842,Panel=0x10c4,Border=0x2187,Muted=0x94d3,Cyan=0x3e7f,White=0xef7d,Green=0x5ef2,Amber=0xfdaa;
constexpr int GaugeTop=34, GaugeBandHeight=105, GaugeHeight=100, TransferHeight=21;
TFT_eSPI* screen=nullptr;
TFT_eSprite* sprite=nullptr;
TFT_eSprite* gaugeCache[12]={};
TFT_eSprite* tabCache=nullptr;
bool gaugeCacheReady=false,tabCacheReady=false,cacheDirty=true,tabCacheDirty=true;
uint16_t cacheColours[16]={},cachePixels[16]={};
// The UI uses six exact colours. Four-bit indexed artwork keeps the full
// carousel cached without reducing RGB565 colour accuracy or exhausting RAM.
void copyCached(TFT_eSprite& cache,int width,int sx,int sy,int height) {
 const auto* source=static_cast<const uint8_t*>(cache.getPointer());
 auto* destination=static_cast<uint16_t*>(sprite->getPointer());
 for(int y=0;y<height;++y) {
  const uint8_t* row=source+(sy+y)*(width/2);
  for(int x=0;x<480;++x) {
   const int pixel=sx+x;const uint8_t packed=row[pixel/2];
   *destination++=cachePixels[(pixel&1)?packed&15:packed>>4];
  }
 }
}
bool spriteReady=false,dirty=true,resetModal=false,resetSent=false,scrolled=true,tabsDirty=true;
bool tripB=false;
int scrollX=0,tabOffset=0;
uint8_t current=0;
String oldValues[24],oldFooter,oldStatus;
int brightness=-1;
const char* names[]={"DRIVE","TRIP","ENGINE","BATTERY","FUEL/DPF","TRANS","VEHICLE","DTC","STEERING","REFERENCE","THIS DRIVE","LINK"};
const uint8_t tileCounts[]={6,12,12,12,12,12,12,0,0,12,12,6};
struct Tile { Field field; const char* label; const char* unit; uint8_t decimals; };
const Tile drive[]={
 {Speed,"SPEED","km/h",0},{Rpm,"ENGINE","rpm",0},{BoostPsi,"BOOST","psi",1},
 {Atf,"ATF TEMP","deg C",1},{Coolant,"COOLANT","deg C",0},{FuelRemaining,"FUEL LEFT","litres",1}};
const Tile trip[]={
 {DriveDistance,"DISTANCE","km",1},{DriveSeconds,"TRIP TIME","hours : minutes",0},{DriveEconomy,"AVG. ECONOMY","L/100 km",1},
 {DriveFuel,"FUEL USED","litres",2},{DriveRange,"EST. RANGE","km",0},{DriveSpeed,"AVG. MOVING","km/h",1}};
const Tile peaks[]={
 {DrivePeakBoost,"MAX BOOST","psi",1},{DrivePeakPre,"MAX PRE-DPF","deg C",0},{DrivePeakPost,"MAX POST-DPF","deg C",0},
 {DrivePeakCoolant,"MAX COOLANT","deg C",1},{DrivePeakRail,"MAX RAIL","MPa",1},{DriveMovingSeconds,"MOVING TIME","hours : minutes",0}};
const Tile engine[]={
 {Load,"ENGINE LOAD","%",1},{Map,"MAP ABSOLUTE","kPa",0},{Baro,"BAROMETRIC","kPa",0},
 {Maf,"MASS AIRFLOW","g/s",2},{Throttle,"THROTTLE","%",1},{Intake,"INTAKE AIR","deg C",1},
 {ChargeAir,"INTERCOOLER AIR","deg C",1},{EngineSeconds,"ENGINE RUNTIME","hours : minutes",0},{ModuleVoltage,"MODULE VOLTAGE","volts",2},
 {Coolant,"COOLANT","deg C",1},{Rpm,"ENGINE","rpm",0},{BoostPsi,"BOOST","psi",1}};
const Tile battery[]={
 {AuxVoltage,"CENTURY","volts",2},{AuxCurrent,"CENTURY CURRENT","amps",3},{AuxSoc,"CENTURY CHARGE","%",0},
 {AuxTemp,"CENTURY TEMP","deg C",0},{StarterVoltage,"STARTER","volts",2},{StarterSoc,"STARTER CHARGE","%",0},
 {StarterVoltage,"STARTER VOLTAGE","volts",2},{StarterSoc,"STARTER CHARGE","%",0},{StarterCurrent,"STARTER CURRENT","amps",1},
 {StarterTemp,"STARTER TEMP","deg C",1},{ModuleVoltage,"PCM VOLTAGE","volts",2},{CenturyState,"CENTURY LINK","Bluetooth",0}};
const Tile fuel[]={
 {FuelRate,"FUEL RATE","L/h",2},{FuelLevel,"FUEL LEVEL","%",1},{FuelRemaining,"FUEL LEFT","litres / 80 L tank",1},
 {Rail,"ACTUAL RAIL","MPa",2},{DesiredRail,"DESIRED RAIL","MPa",2},{FuelTemp,"FUEL TEMP","deg C",1},
 {Dpf,"DPF SOOT LOAD","%",0},{EgtPre,"PRE-DPF EGT","deg C",0},{EgtPost,"POST-DPF EGT","deg C",0},
 {Egr,"COMMANDED EGR","%",1},{EgrError,"EGR ERROR","%",1},{FuelRate,"FUEL RATE","L/h",2}};
const Tile trans[]={
 {Gear,"ENGAGED GEAR","selected / engaged",0},{CommandedGear,"COMMANDED GEAR","gear",0},{Selector,"RANGE SELECTOR","range",0},
 {ShiftInput,"SPORT / MANUAL","selector input",0},{OutputShaft,"OUTPUT SHAFT","rpm",0},{Atf,"ATF TEMP","deg C",1},
 {AtfSensorVoltage,"ATF SENSOR","volts - not temp",3},{TcmVoltage,"TCM SUPPLY","volts",3},{TcmHighSpeed,"TCM HIGH-RES","km/h",1},
 {TcmRpm,"TCM ENGINE","rpm",0},{TcmSpeed,"TCM SPEED","km/h",0},{Atf,"ATF TEMP","deg C",1}};
const Tile vehicle[]={
 {Odometer,"ODOMETER","km",1},{OutsideAir,"OUTSIDE AIR","deg C",1},{Ambient,"AMBIENT AIR","deg C",1},
 {DistanceMil,"DISTANCE / MIL","km with MIL on",0},{DistanceClear,"SINCE CLEAR","km",0},{Dimmer,"AUTO DIMMER","IPC dash signal",0},
 {StarterVoltage,"STARTER","volts",2},{StarterSoc,"STARTER CHARGE","%",0},{StarterCurrent,"STARTER CURRENT","amps",1},
 {StarterTemp,"STARTER TEMP","deg C",1},{Steering,"STEERING WHEEL","degrees",1},{Can2State,"CAN2 / IPC","diagnostic link",0}};
const Tile reference[]={
 {PcmHighSpeed,"PCM 1505","high-res km/h",1},{PcmCoolant,"PCM F405","coolant deg C",1},{PcmRpm,"PCM F40C","rpm",0},
 {PcmSpeed,"PCM F40D","speed km/h",0},{PcmIntake,"PCM F40F","intake deg C",1},{PcmAmbient,"PCM F446","ambient deg C",1},
 {PcmFuelRate,"PCM F45E","fuel L/h",2},{TcmHighSpeed,"TCM 1505","high-res km/h",1},{TcmRpm,"TCM F40C","rpm",0},
 {TcmSpeed,"TCM F40D","speed km/h",0},{StandardSpeed,"PID 0D","speed km/h",0},{Ambient,"PID 46","ambient deg C",1}};
const Tile linkTiles[]={
 {Can2State,"CAN2 / IPC","diagnostic status",0},{CenturyState,"CENTURY LINK","Bluetooth",0},{Dimmer,"AUTO DIMMER","day / night",0},
 {Speed,"VEHICLE SPEED","km/h",1},{Rpm,"ENGINE","rpm",0},{Odometer,"ODOMETER","km",1}};
String number(const Packet& p,Field f,bool live,unsigned d=0) { return live && has(p,f) ? String(p.values[f],d):"--"; }
String selector(float v) {
 switch(int(v)) { case 70:return "P";case 60:return "R";case 50:return "N";case 46:return "D";case 10:return "S";default:return "--"; }
}
String formatted(const Packet& p,const Tile& t,bool live) {
 if(!live || (!has(p,t.field) && !(t.field==Gear && has(p,Selector)))) return "--";
 const float v=p.values[t.field];
 if(t.field==Gear) {
  String s=has(p,Selector)?selector(p.values[Selector]):"--";
  String g=has(p,Gear) && v>=1 && v<=10?String(v,0):"--";
  return s=="D" || s=="S" ? s+(g=="--"?"":" "+g) : s!="--"?s:g;
 }
 if(t.field==CommandedGear) return v>=1 && v<=10?String(v,0):"--";
 if(t.field==Selector) return selector(v);
 if(t.field==ShiftInput) { switch(int(v)) { case 458752:return "D";case 196608:return "S";case 65536:return "S-";case 131072:return "S+";default:return "--"; } }
 if(t.field==Dimmer) return v==1?"NIGHT":"DAY";
 if(t.field==Can2State) { const int flags=int(v);return !(flags&1)?"FAILED":flags&2?"SEARCH":flags&4?"RETRY":flags&32?"LIVE":"IDLE"; }
 if(t.field==CenturyState) {
  const char* state[]={"OFF","CONNECT","DISCOVER","LIVE","RETRY","ERROR"};
  if(int(v)==3 && !(p.flags&CenturyConnected)) return "STALE";
  return int(v)>=0 && int(v)<6?state[int(v)]:"--";
 }
 if(t.field==TripBSeconds || t.field==TripBMovingSeconds || t.field==DriveSeconds || t.field==TripSeconds || t.field==DriveMovingSeconds || t.field==TripMovingSeconds || t.field==EngineSeconds) {
  const uint32_t m=uint32_t(fmaxf(0,fminf(v,4.0e9f))/60); char text[24];snprintf(text,sizeof(text),"%lu:%02lu",(unsigned long)(m/60),(unsigned long)(m%60));return text;
 }
 return number(p,t.field,live,t.decimals);
}
Tile tileAt(int i) {
 if(current==0) return drive[i];
 if(current==1) {
  Tile t=i>=6?peaks[i%6]:trip[i%6];
  t.field=Field(t.field+(i>=6?(tripB?TripBPeakBoost:TripPeakBoost)-DrivePeakBoost:(tripB?TripBDistance:TripDistance)-DriveDistance));
  return t;
 }
 if(current==10)return i>=6?peaks[i%6]:trip[i%6];
 const Tile* list=current==2?engine:current==3?battery:current==4?fuel:current==5?trans:current==6?vehicle:current==9?reference:linkTiles;
 return list[i];
}
int cardX(int i) {return 8+((i/6)*3+i%3)*156-scrollX;}
int cardY(int i) {return GaugeTop+2+((i%6)/3)*GaugeBandHeight;}
int maxScroll() {return max(0,int((tileCounts[current]+1)/2)*156-468);}
void button(int x,int y,int w,int h,const String& label,bool active=false) {
 screen->fillRoundRect(x,y,w,h,6,active?Border:Panel);
 screen->setTextDatum(MC_DATUM);screen->setTextColor(active?Cyan:White,active?Border:Panel);screen->drawString(label,x+w/2,y+h/2,2);
}
void drawTabs() {
 auto paint=[&](auto& g,int originY,int offset,int width) {
  g.fillRect(0,originY,width,40,Bg);
  for(int i=0;i<12;++i) {
   const int x=i*120-offset;if(x+120<=0 || x>=width)continue;
   const uint16_t colour=i==current?Border:Panel;
   g.fillRoundRect(x+4,originY+2,112,34,6,colour);
   g.setTextDatum(MC_DATUM);g.setTextColor(i==current?Cyan:White,colour);
   g.drawString(i==1 && current==1?(tripB?"TRIP B":"TRIP A"):names[i],x+60,originY+19,2);
  }
 };
 if(tabCacheReady && spriteReady) {
  if(tabCacheDirty){paint(*tabCache,0,0,1440);tabCacheDirty=false;}
  for(int row=0;row<40;row+=TransferHeight) {
   const int height=min(TransferHeight,40-row);
   copyCached(*tabCache,1440,tabOffset,row,height);sprite->pushSprite(0,280+row,0,0,480,height);
  }
 } else if(spriteReady) {
  for(int row=0;row<40;row+=TransferHeight) {
   paint(*sprite,-row,tabOffset,480);sprite->pushSprite(0,280+row,0,0,480,min(TransferHeight,40-row));
  }
 }
 else {screen->setViewport(0,280,480,40,false);paint(*screen,280,tabOffset,480);screen->resetViewport();}
 tabsDirty=false;
}
void frame() {
 cacheDirty=true;tabCacheDirty=true;
 screen->fillScreen(Bg);screen->setTextDatum(TL_DATUM);screen->setTextColor(White,Bg);screen->drawString("GREATSCAN",10,8,4);
 drawTabs();for(auto& text:oldValues)text="";oldStatus="";oldFooter="";scrolled=true;
}
template<class Graphics> void paintTile(Graphics& g,int x,int y,const Tile& tile,const String& value) {
 g.fillRoundRect(x,y,152,GaugeHeight,8,Panel);g.drawRoundRect(x,y,152,GaugeHeight,8,Border);
 g.setTextDatum(TL_DATUM);g.setTextSize(1);g.setTextColor(Muted,Panel);g.drawString(tile.label,x+9,y+7,2);
 g.setTextDatum(MC_DATUM);g.setTextColor(value=="--"?Muted:Cyan,Panel);
 g.setFreeFont(value.length()<=3?&FreeSansBold24pt7b:&FreeSansBold18pt7b);
 if(g.textWidth(value)>134)g.setTextFont(4);if(g.textWidth(value)>134)g.setTextFont(2);
 g.drawString(value,x+76,y+51);g.setTextFont(2);g.setTextColor(Muted,Panel);g.drawString(tile.unit,x+76,y+87,2);
}
void drawGauges(const Packet& p,bool live) {
 uint8_t bands=scrolled?3:0;

 for(int i=0;i<tileCounts[current];++i) {
  const int x=cardX(i);const bool visible=x+152>0 && x<480;
  if(!gaugeCacheReady && !visible)continue;
  const Tile tile=tileAt(i);const String value=formatted(p,tile,live);
  if(cacheDirty || value!=oldValues[i]) {
   if(visible)bands|=1u<<((i%6)/3);oldValues[i]=value;
   if(gaugeCacheReady) {
    gaugeCache[i]->fillSprite(Bg);
    paintTile(*gaugeCache[i],0,0,tile,value);
   }
  }
 }
 cacheDirty=false;
 for(int band=0;band<2;++band) {
  if(!(bands&(1u<<band)))continue;
  for(int row=0;row<GaugeBandHeight;row+=TransferHeight) {
   const int height=min(TransferHeight,GaugeBandHeight-row);
   const int y=GaugeTop+band*GaugeBandHeight+row;
   if(spriteReady && gaugeCacheReady) {
    auto* pixels=static_cast<uint16_t*>(sprite->getPointer());
    const uint16_t background=cachePixels[Bg&15];
    for(int j=0;j<480*height;++j)pixels[j]=background;
    for(int i=0;i<tileCounts[current];++i) {
     const int x=cardX(i),cy=cardY(i);const int left=max(0,x),right=min(480,x+152);
     const int top=max(y,cy),bottom=min(y+height,cy+GaugeHeight);
     if(left>=right || top>=bottom)continue;
     const auto* source=static_cast<const uint8_t*>(gaugeCache[i]->getPointer());
     for(int yy=top;yy<bottom;++yy) {
      const uint8_t* line=source+(yy-cy)*76;
      uint16_t* target=pixels+(yy-y)*480+left;
      for(int xx=left-x;xx<right-x;++xx) {
       const uint8_t packed=line[xx/2];*target++=cachePixels[(xx&1)?packed&15:packed>>4];
      }
     }
    }
    sprite->pushSprite(0,y,0,0,480,height);
   } else {
    auto paint=[&](auto& g,int originY) {
     g.fillRect(0,originY,480,height,Bg);
     for(int i=0;i<tileCounts[current];++i) {
      const int x=cardX(i),cy=cardY(i);
      if(x+152<=0 || x>=480 || cy+GaugeHeight<=y || cy>=y+height)continue;
      paintTile(g,x,originY+cy-y,tileAt(i),oldValues[i]);
     }
    };
    if(spriteReady){paint(*sprite,0);sprite->pushSprite(0,y,0,0,480,height);}
    else {screen->setViewport(0,y,480,height,false);paint(*screen,y);screen->resetViewport();}
   }
  }
 }
 scrolled=false;
}
void changePage(int next) {current=next;scrollX=0;dirty=true;resetModal=false;resetSent=false;if(current==7)DtcUi::enter();}
void tap(int x,int y) {
 if(resetModal) {if(y>=190 && y<=235 && x<230){resetModal=false;dirty=true;}return;}
 if(y>=280) {
  const int next=constrain((x+tabOffset)/120,0,11);
  if(next==1)tripB=current==1?!tripB:false;
  changePage(next);return;
 }
 if(current==7) {DtcUi::touch(x,y);return;}
 if(current==1 && y>=244 && x>=345) {resetModal=true;dirty=true;resetSent=false;}
}
void steering(const Packet& p,bool live) {
 const String value=number(p,Steering,live,1);
 if(value==oldValues[0]) return;oldValues[0]=value;
 screen->fillRect(0,54,480,190,Bg);
 const bool valid=live && has(p,Steering);const float angle=valid?p.values[Steering]*0.01745329252f:0;
 screen->drawCircle(144,149,77,valid?Cyan:Muted);screen->drawCircle(144,149,73,valid?Cyan:Muted);screen->fillCircle(144,149,15,Panel);
 for(int i=0;i<3;++i) {const float a=angle+i*2.0943951f;screen->drawLine(144,149,144+int(70*sinf(a)),149-int(70*cosf(a)),valid?Cyan:Muted);}
 screen->setTextDatum(MC_DATUM);screen->setTextColor(Cyan,Bg);screen->drawString(value,345,137,4);
 screen->setTextColor(Muted,Bg);screen->drawString("degrees",345,169,2);screen->drawString("STEERING WHEEL",345,105,2);
}
}
void begin(TFT_eSPI& graphics) {
 screen=&graphics;
 for(int i=0;i<16;++i)cacheColours[i]=Bg;
 for(uint16_t colour:{Bg,Panel,Border,Muted,Cyan,White})cacheColours[colour&15]=colour;
 for(int i=0;i<16;++i)cachePixels[i]=(cacheColours[i]>>8)|(cacheColours[i]<<8);
 sprite=new TFT_eSprite(screen);sprite->setColorDepth(16);spriteReady=sprite->createSprite(480,TransferHeight)!=nullptr;
 gaugeCacheReady=spriteReady;
 for(int i=0;i<12;++i) {
  gaugeCache[i]=new TFT_eSprite(screen);gaugeCache[i]->setColorDepth(4);
  if(!spriteReady || !gaugeCache[i]->createSprite(152,GaugeHeight))gaugeCacheReady=false;
  else gaugeCache[i]->createPalette(cacheColours,16);
 }
 tabCache=new TFT_eSprite(screen);tabCache->setColorDepth(4);
 if(spriteReady && ESP.getFreeHeap()>80000)tabCacheReady=tabCache->createSprite(1440,40)!=nullptr;
 if(tabCacheReady)tabCache->createPalette(cacheColours,16);
 Serial.printf("[DISPLAY] strip=%d gaugeCache=%d tabCache=%d heap=%u\n",spriteReady,gaugeCacheReady,tabCacheReady,ESP.getFreeHeap());
}
uint8_t page() {return current;}
uint8_t renderMode() {return (spriteReady?1:0)|(gaugeCacheReady?2:0)|(tabCacheReady?4:0);}
void touch(int x,int y,bool pressed) {
 static bool down=false,moved=false,holdDone=false;static int axis=0;static int startX=0,startY=0,lastX=0,lastY=0;static uint32_t started=0;
 if(pressed && !down) {startX=lastX=x;startY=lastY=y;started=millis();moved=false;holdDone=false;axis=0;}
 if(pressed) {
  if(!moved && (abs(x-startX)>12 || abs(y-startY)>12)) {
   moved=true;axis=abs(x-startX)>=abs(y-startY)?1:2;
  }
  if(moved && !resetModal) {
   if(startY>=280 && axis==1) {const int next=constrain(tabOffset+lastX-x,0,960);if(next!=tabOffset){tabOffset=next;tabsDirty=true;}}
   else if(current==7) {if(startY>=96 && startY<244 && axis==2)DtcUi::scroll(lastY-y);}
   else if(startY>=GaugeTop && startY<244 && axis==1) {const int next=constrain(scrollX+lastX-x,0,maxScroll());if(next!=scrollX){scrollX=next;scrolled=true;}}
  }
  lastX=x;lastY=y;
  if(resetModal && !moved && !holdDone && x>=245 && y>=190 && y<=235 && uint32_t(millis()-started)>=2000) {
   holdDone=true;resetSent=DisplayLink::request(tripB?DisplayControl::ResetTripB:DisplayControl::ResetTrip);resetModal=false;dirty=true;
  }
 }
 if(!pressed && down && !moved && !holdDone && uint32_t(millis()-started)<1200)tap(lastX,lastY);
 down=pressed;
}
void tick(const Packet& p,bool live) {
 bool force=dirty;
 if(dirty) {frame();dirty=false;}
 else if(tabsDirty)drawTabs();
 const String status=!DisplayLink::ready()?"RADIO ERROR":!live?"WAITING":p.flags&(Can1Traffic|Can2Traffic)?"CAN LIVE":"LINK OK / CAN IDLE";
 if(status!=oldStatus) {screen->fillRect(208,3,264,29,Bg);screen->setTextDatum(MR_DATUM);screen->setTextColor(live?Green:Amber,Bg);screen->drawString(status,470,18,2);oldStatus=status;}
 const int nextBrightness=live && (p.flags&Dimmed)?55:230;if(nextBrightness!=brightness) {ledcWrite(0,nextBrightness);brightness=nextBrightness;}
 if(resetModal) {
  if(force) {
   screen->fillRect(0,54,480,220,Bg);screen->setTextDatum(MC_DATUM);screen->setTextColor(White,Bg);
   screen->drawString(tripB?"Reset Trip B?":"Reset Trip A?",240,95,4);screen->drawString("This clears the selected trip totals and peaks.",240,135,2);
   screen->drawString("The other trip and This Drive are kept.",240,159,2);button(12,190,216,45,"CANCEL");button(245,190,223,45,"HOLD 2s TO RESET",true);
  }
  return;
 }
 if(current==7) {DtcUi::tick(*screen,p,live,force);return;}
 if(current==8) steering(p,live);
 else drawGauges(p,live);
 String footer;
 const bool resetButton=current==1;
 if(!live) footer="Waiting for Autosport telemetry...";
 else if(current==0) footer="GEAR "+formatted(p,Tile{Gear,"","",0},live)+"    ODO "+number(p,Odometer,live,1)+" km";
 else if(current==1) footer=resetSent?DisplayLink::message():has(p,InstantEconomy)?"NOW "+number(p,InstantEconomy,live,1)+" L/100 km":"NOW "+number(p,FuelRate,live,2)+" L/h";
 else if(current==3) footer="Century: negative amps = discharging";
 else if(current==8) footer="PSCM 3302 / steering-wheel angle";
 else if(current==11) {
  int flags=has(p,Can2State)?int(p.values[Can2State]):0;
  footer="CAN1 "+String(p.flags&Can1Traffic?"LIVE":"IDLE")+"  GWM "+String(flags&8?"FOUND":"--")+"  IPC "+String(flags&16?"FOUND":"--");
 } else footer="Slide gauges and tabs sideways";
 if(footer!=oldFooter || force) {
  screen->fillRect(0,244,480,30,Bg);screen->setTextDatum(MC_DATUM);screen->setTextColor(Muted,Bg);
  if(resetButton)screen->setViewport(0,244,342,30,false);
  if(current==0 && live) {
   // Anchor each reading below a gauge-column divider instead of centring one string.
   screen->drawString("GEAR "+formatted(p,Tile{Gear,"","",0},live),162,260,2);
   screen->drawString("ODO "+number(p,Odometer,live,1)+" km",318,260,2);
  } else screen->drawString(footer,resetButton?172:240,260,2);
  screen->resetViewport();
  if(resetButton) button(348,246,124,27,tripB?"RESET TRIP B":"RESET TRIP A");oldFooter=footer;
 }
}
}
