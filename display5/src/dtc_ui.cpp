#include "dtc_ui.h"
#include "display_link.h"
#include "ui/UiTheme.h"
#include "../../src/core/dtc_database.h"
namespace DtcUi {
namespace {
const uint16_t &Bg=UiTheme::Dark.background,&Panel=UiTheme::Dark.card,&Line=UiTheme::Dark.border,
               &Muted=UiTheme::Dark.secondaryText,&Cyan=UiTheme::Dark.active,&White=UiTheme::Dark.primaryText,&Amber=UiTheme::Dark.warning;
DisplayControl::Response view{};
bool have=false,saved=false,detail=false,dirty=true,confirm=false;
bool generic=false;
uint8_t module=0,mode=0;
int offset=0,maxOffset=0;
uint32_t nextQuery=0,lastHash=0,lastReply=0;
const char* states[]={"Not scanned","Scanning...","No DTCs","DTCs found","No response","Error"};
void button(DtcGraphics& t,int x,int y,int w,const String& text,bool active=false) {
 t.fillRoundRect(x,y,w,32,5,active?Line:Panel);t.setTextDatum(MC_DATUM);t.setTextColor(active?Cyan:White,active?Line:Panel);t.drawString(text,x+w/2,y+16,2);
}
int wrap(DtcGraphics& t,const String& text,int y,uint16_t colour) {
 t.setTextDatum(TL_DATUM);t.setTextColor(colour,Bg);String line;
 for(unsigned at=0;at<text.length();) {
  int end=text.indexOf(' ',at);if(end<0) end=text.length();String word=text.substring(at,end);
  if(t.textWidth(line+" "+word,2)>444 && line.length()) {t.drawString(line,18,y,2);y+=18;line="";}
  if(line.length()) line+=' ';line+=word;at=end+1;
 }
 if(line.length()) {t.drawString(line,18,y,2);y+=18;}return y;
}
void query() {
 if(!DisplayLink::busy() && DisplayLink::request(DisplayControl::Query,module,saved)) nextQuery=millis()+1000;
}
}
void enter() {confirm=false;dirty=true;nextQuery=0;}
void scroll(int dy) {if(confirm)return;const int next=constrain(offset+dy,0,maxOffset);if(next!=offset){offset=next;dirty=true;}}
void touch(int x,int y) {
 if(confirm) {
  if(y>=192 && y<=234) {
   if(x>=240 && DisplayLink::request(DisplayControl::StartScan)) {saved=false;have=false;detail=false;offset=0;nextQuery=millis()+1000;}
   confirm=false;dirty=true;
  }return;
 }
 if(y>=247 && y<=273 && x>=372) {
  DisplayLink::request(DisplayControl::StartVin);dirty=true;return;
 }
 if(y>=55 && y<=89) {
  if(detail) {if(x<100){detail=false;offset=0;}else {mode=x<225?0:x<350?1:2;offset=0;}}
  else if(x<235) {if(!generic) confirm=true;} else {saved=!saved;have=false;offset=0;nextQuery=0;}
  dirty=true;return;
 }
 if(!detail && y>=96 && y<221 && have && view.available) {
  const int index=(y-96+offset)/38;
  if(index>=0 && index<int(FordPx2Profile::ModuleCount)) {module=index;detail=true;mode=0;offset=0;have=false;nextQuery=0;dirty=true;}
 }
}
void tick(DtcGraphics& t,const Telemetry::Packet& packet,bool live,bool force) {
 const bool newGeneric=packet.flags&Telemetry::GenericObdMode;
 if(newGeneric!=generic) {generic=newGeneric;dirty=true;if(generic) {confirm=false;if(!saved) detail=false;offset=0;}}
 DisplayControl::Response response;
 if(DisplayLink::result(response)) {
  if(response.action==DisplayControl::Query && response.saved==saved && response.module==module) {
   // Ignore transport sequence/ack IDs when deciding whether the content changed.
   const uint32_t hash=Telemetry::crc32(reinterpret_cast<const uint8_t*>(&response)+offsetof(DisplayControl::Response,available),sizeof(response)-offsetof(DisplayControl::Response,available));
   if(!have || hash!=lastHash) dirty=true;
   view=response;have=true;lastHash=hash;lastReply=millis();
  } else {nextQuery=0;dirty=true;}
 }
 if(live && !confirm && int32_t(millis()-nextQuery)>=0) query();
 static bool oldLive=false;
 const bool fresh=live && have && uint32_t(millis()-lastReply)<5000;
 if(fresh!=oldLive) {dirty=true;oldLive=fresh;}
 if(!dirty && !force) return;dirty=false;
 DtcGraphics::Frame frame(t,Bg);
 if(confirm) {
  t.setTextDatum(MC_DATUM);t.setTextColor(White,Bg);t.drawString("Read all 14 modules?",240,89,4);
  t.setTextColor(Amber,Bg);t.drawString("Engine OFF recommended",240,123,2);
  const String rpm=live && Telemetry::has(packet,Telemetry::Rpm)?String(packet.values[Telemetry::Rpm],0):"unknown";
  t.drawString("Current RPM: "+rpm,240,146,2);t.setTextColor(Muted,Bg);t.drawString("Reads codes only. No code clearing.",240,170,2);
  button(t,12,195,216,"CANCEL");button(t,248,195,220,"START SCAN",true);return;
 }
 if(detail) {button(t,8,56,90,"BACK");button(t,104,56,117,"CODES",mode==0);button(t,226,56,117,"RAW",mode==1);button(t,348,56,124,"CONTEXT",mode==2);}
 else {button(t,8,56,224,generic?"RANGER ONLY":"READ FULL SCAN");button(t,240,56,232,saved?"SAVED / SHOW CURRENT":"CURRENT / SHOW SAVED",saved);}
 t.setViewport(0,96,480,125,false);
 t.setTextDatum(TL_DATUM);t.setTextColor(Muted,Bg);
 if(generic && !saved) {wrap(t,"Ford scans require Ranger mode. Use the OBD DTC page for other makes.",110,Muted);maxOffset=0;}
 else if(!live && !have) {t.drawString("Waiting for Autosport...",18,110,2);maxOffset=0;}
 else if(!have) {t.drawString("Loading scan results...",18,110,2);maxOffset=0;}
 else if(!view.available) {wrap(t,view.message,110,Amber);maxOffset=0;}
 else if(!detail) {
  for(size_t i=0;i<FordPx2Profile::ModuleCount;++i) {
   const int y=96+int(i)*38-offset;if(y+36<96 || y>220) continue;
   t.fillRoundRect(8,y,464,34,4,Panel);t.setTextDatum(TL_DATUM);t.setTextColor(White,Panel);t.drawString(FordPx2Profile::Modules[i].route.name,18,y+9,2);
   const auto& m=view.modules[i];t.setTextDatum(TR_DATUM);t.setTextColor(m.state==2?Cyan:Amber,Panel);
   t.drawString(String(states[m.state])+(m.count?" ("+String(m.count)+")":""),461,y+9,2);
  }
  maxOffset=FordPx2Profile::ModuleCount*38-125;
 } else {
  const auto& route=FordPx2Profile::Modules[module];const auto& m=view.modules[module];
  int y=100-offset;
  y=wrap(t,String(route.route.name)+" / "+route.fullName,y,Cyan);
  y=wrap(t,String(states[m.state])+(m.truncated?" / TRUNCATED":""),y+4,Amber);
  if(m.error) {
   const char* errors[]={"","Negative response","Malformed response","Transmit failed","Access timeout","Response-pending timeout","Transport timeout","Response too large","Cancelled"};
   y=wrap(t,String(m.error<9?errors[m.error]:"Unknown read error")+" / NRC 0x"+String(m.nrc,HEX),y,Amber);
   if(m.error==1) y=wrap(t,ObdDtc::negativeResponseName(m.nrc),y,Amber);
  }
  if(mode==0) {
   DtcReport report;const auto parsed=parseDtcReport(view.raw,view.rawLength,report);
   if(parsed==DtcParseResult::Complete) {
    for(size_t i=0;i<report.storedCount;++i) {
     const auto& r=report.records[i];char code[12],status[256];formatDtcCode(r,code,sizeof(code));formatDtcStatus(r.status,report.availabilityMask,status,sizeof(status));
     const auto description=lookupDtcDescription(r);
     y=wrap(t,String(code)+" / status 0x"+String(r.status,HEX),y+12,White);
     y=wrap(t,description.text,y,White);y=wrap(t,String("Source: ")+dtcDescriptionSourceName(description.source),y,Muted);
     y=wrap(t,status,y,Muted);
    }
   } else if(view.rawLength) y=wrap(t,"Raw response could not be decoded",y,Amber);
  } else if(mode==1) {
   y=wrap(t,"CAN "+String(int(route.route.bus)+1)+" / request 0x"+String(route.route.requestId,HEX)+" / response 0x"+String(route.route.responseId,HEX),y+8,Muted);
   y=wrap(t,"UDS 19 02 8F / raw reply (hex)",y,Muted);
   String raw;for(size_t i=0;i<view.rawLength;++i){char b[4];snprintf(b,sizeof(b),"%02X ",view.raw[i]);raw+=b;}y=wrap(t,raw.length()?raw:"No response bytes",y+8,White);
  } else {
   const auto& c=view.context;
   y=wrap(t,"Session: "+String(c.sessionId),y+8,White);
   y=wrap(t,String(saved?"Saved successful scan":"Current scan")+" / Ford PX2",y,White);
   y=wrap(t,"Start uptime: "+String(c.startedMs/1000)+" s / module completed: "+String(view.completedMs/1000)+" s",y,Muted);
   y=wrap(t,"RPM: "+String(c.rpmAvailable?String(c.rpm,0):"unknown")+" / odometer: "+String(c.odometerAvailable?String(c.odometerKm,1):"unknown"),y,White);
   y=wrap(t,c.epochSeconds?"UTC epoch: "+String((unsigned long)c.epochSeconds):"Wall-clock time was unavailable",y,Muted);
   for(int i=0;i<2;++i) y=wrap(t,"CAN "+String(i+1)+": "+String(c.canStarted[i]?"started":"not started")+" / TX errors "+String(c.canTxErrors[i])+" / timeouts "+String(c.canTimeouts[i])+" / last RX "+String(c.canLastRxMs[i])+" ms",y,Muted);
   y=wrap(t,view.message,y+8,Muted);
  }
  maxOffset=max(0,y+offset-221);
 }
 t.resetViewport();const int clippedOffset=constrain(offset,0,maxOffset);if(clippedOffset!=offset) {offset=clippedOffset;dirty=true;}
 t.setTextDatum(MC_DATUM);t.setTextColor(fresh?Muted:Amber,Bg);
 String footer=!live?"LINK LOST":!fresh && have?"Results stale - waiting for refresh":DisplayLink::busy() && !have?"Waiting for scan response...":have && view.phase==1?"SCANNING "+String(view.completed)+"/14 - engine off recommended":have && view.phase==2?(saved?"SAVED SCAN / scroll to explore":"SCAN COMPLETE / scroll to explore"):"Read-only diagnostics / scroll to explore";
 t.drawString(footer,240,233,2);
 String vin=DisplayLink::vinText();if(vin.length()==17) vin="LAST VIN: "+vin;
 if(vin.length()>39) vin=vin.substring(0,36)+"...";
 t.setTextDatum(TL_DATUM);t.drawString(vin,8,254,2);
 t.fillRoundRect(372,247,100,26,5,Panel);t.setTextDatum(MC_DATUM);t.setTextColor(Cyan,Panel);t.drawString("READ VIN",422,260,2);
}
}
