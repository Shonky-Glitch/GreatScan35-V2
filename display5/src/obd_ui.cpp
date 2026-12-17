#include "obd_ui.h"
#include "display_link.h"
#include "ui/UiTheme.h"
#include "../../src/core/dtc_database.h"
namespace ObdUi {
namespace {
const uint16_t &Bg=UiTheme::Dark.background,&Panel=UiTheme::Dark.card,&Line=UiTheme::Dark.border,
               &Muted=UiTheme::Dark.secondaryText,&Cyan=UiTheme::Dark.active,&White=UiTheme::Dark.primaryText,&Amber=UiTheme::Dark.warning;
const char* categories[]={"STORED","PENDING","PERMANENT"};
const char* states[]={"Not scanned","Waiting...","No response","No DTCs","DTCs found","Unsupported","Read rejected","Malformed reply","Reply too large","Transport timeout","Pending timeout","Transmit failed","Cancelled"};
DisplayControl::Response view{};
bool have=false,detail=false,dirty=true,confirm=false,oldFresh=false;
bool modeConfirm=false,generic=false;
uint8_t ecu=0,category=0,detailMode=0;
int offset=0,maxOffset=0;
uint32_t nextQuery=0,lastHash=0,lastReply=0;
String notice;
void button(DtcGraphics& t,int x,int w,const String& text,bool active=false,int y=56) {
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
String ecuName(unsigned index) {
 if(generic) return "ECU "+String(index+1)+" / 0x"+String(0x7E8+index,HEX);
 return String(index==0?"PCM":index==1?"TCM":"OBD ECU")+" / 0x"+String(0x7E8+index,HEX);
}
String stateName(uint8_t state) {return state<13?states[state]:"Unknown state";}
void query() {
 if(!DisplayLink::busy() && DisplayLink::request(DisplayControl::QueryObd,ecu*ObdDtc::ModeCount+category)) nextQuery=millis()+1000;
}
}
void enter() {confirm=modeConfirm=false;dirty=true;nextQuery=0;notice="";}
void scroll(int dy) {if(confirm || modeConfirm)return;const int next=constrain(offset+dy,0,maxOffset);if(next!=offset){offset=next;dirty=true;}}
void touch(int x,int y) {
 if(x<0 || x>=480) return;
 if(modeConfirm) {
  if(y>=239 && y<=271) {modeConfirm=false;dirty=true;}
  else if(y>=192 && y<=234 && (x<232 || x>=248)) {
   if(DisplayLink::request(DisplayControl::SetVehicleMode,x<232?VehicleProfile::GenericObd:VehicleProfile::Ranger)) notice="Waiting for mode acknowledgement...";
   else notice=DisplayLink::message();
   modeConfirm=false;dirty=true;nextQuery=millis()+1000;
  }
  return;
 }
 if(confirm) {
  if(y>=192 && y<=234) {
   if(x>=240 && DisplayLink::request(DisplayControl::StartObdScan)) {
    have=false;detail=false;offset=0;nextQuery=millis()+1000;notice="Waiting for scan acknowledgement...";
   }
   confirm=false;dirty=true;
  }return;
 }
 if(y>=247 && y<=273 && x>=372) {
  DisplayLink::request(DisplayControl::StartVin);dirty=true;return;
 }
 if(y>=55 && y<=89) {
  if(detail) {
   if(x<100) {detail=false;offset=0;}
   else {detailMode=x<225?0:x<350?1:2;offset=0;}
  } else if(x<120) confirm=true;
  else if(x<236) {
   if(DisplayLink::request(DisplayControl::CancelScan)) {nextQuery=millis()+1000;notice="Waiting for stop acknowledgement...";}
  } else if(x<352) {category=(category+1)%ObdDtc::ModeCount;have=false;offset=0;nextQuery=0;notice="";}
  else modeConfirm=true;
  dirty=true;return;
 }
 if(!detail && y>=96 && y<221 && have && view.available) {
  const int index=(y-96+offset)/38;
  if(index>=0 && index<int(ObdDtc::EcuCount)) {ecu=index;detail=true;detailMode=0;offset=0;have=false;nextQuery=0;notice="";dirty=true;}
 }
}
void tick(DtcGraphics& t,const Telemetry::Packet& packet,bool live,bool force) {
 const bool newGeneric=packet.flags&Telemetry::GenericObdMode;
 if(newGeneric!=generic) {generic=newGeneric;dirty=true;}
 DisplayControl::Response response;
 if(DisplayLink::result(response)) {
  if(response.action==DisplayControl::QueryObd && response.module==ecu*ObdDtc::ModeCount+category) {
   const uint32_t hash=Telemetry::crc32(reinterpret_cast<const uint8_t*>(&response)+offsetof(DisplayControl::Response,available),sizeof(response)-offsetof(DisplayControl::Response,available));
   if(!have || hash!=lastHash) dirty=true;
   view=response;have=true;lastHash=hash;lastReply=millis();notice="";
  } else if(response.action==DisplayControl::StartObdScan || response.action==DisplayControl::CancelScan || response.action==DisplayControl::SetVehicleMode) {
   if(response.action==DisplayControl::SetVehicleMode && response.accepted) {have=false;detail=false;offset=0;}
   notice=response.message;nextQuery=0;dirty=true;
  } else {nextQuery=0;dirty=true;}
 }
 if(live && !confirm && !modeConfirm && int32_t(millis()-nextQuery)>=0) query();
 const bool fresh=live && have && uint32_t(millis()-lastReply)<5000;
 if(fresh!=oldFresh) {dirty=true;oldFresh=fresh;}
 if(!dirty && !force) return;dirty=false;
 DtcGraphics::Frame frame(t,Bg);
 if(modeConfirm) {
  t.setTextDatum(MC_DATUM);t.setTextColor(White,Bg);t.drawString("Select vehicle mode",240,89,4);
  t.setTextColor(Muted,Bg);t.drawString("Generic: standard OBD fault reads",240,123,2);
  t.drawString("Ranger: Ford gauges and module scans",240,146,2);
  t.drawString("Stops scans. Saved for the next startup.",240,170,2);
  button(t,12,216,"GENERIC OBD",generic,195);button(t,248,220,"RANGER",!generic,195);
  button(t,168,144,"CANCEL",false,239);return;
 }
 if(confirm) {
  t.setTextDatum(MC_DATUM);t.setTextColor(White,Bg);t.drawString("Read OBD fault codes?",240,89,4);
  t.setTextColor(Amber,Bg);t.drawString("Ignition ON / engine OFF",240,123,2);
  const String rpm=live && Telemetry::has(packet,Telemetry::Rpm)?String(packet.values[Telemetry::Rpm],0):"unknown";
  t.drawString("Current RPM: "+rpm,240,146,2);t.setTextColor(Muted,Bg);t.drawString("Stored, pending and permanent. Read only.",240,170,2);
  button(t,12,216,"CANCEL",false,195);button(t,248,220,"START READ",true,195);return;
 }
 if(detail) {button(t,8,90,"BACK");button(t,104,117,"CODES",detailMode==0);button(t,226,117,"RAW",detailMode==1);button(t,348,124,"CONTEXT",detailMode==2);}
 else {button(t,8,108,"READ OBD");button(t,124,108,"STOP SCAN");button(t,240,108,categories[category],true);button(t,356,116,generic?"GENERIC":"RANGER");}
 t.setViewport(0,96,480,125,false);
 t.setTextDatum(TL_DATUM);t.setTextColor(Muted,Bg);
 if(!live && !have) {t.drawString("Waiting for Autosport...",18,110,2);maxOffset=0;}
 else if(!have) {t.drawString("Loading OBD results...",18,110,2);maxOffset=0;}
 else if(!view.available) {wrap(t,view.message,110,Muted);maxOffset=0;}
 else if(!detail) {
  for(size_t i=0;i<ObdDtc::EcuCount;++i) {
   const int y=96+int(i)*38-offset;if(y+36<96 || y>220) continue;
   t.fillRoundRect(8,y,464,34,4,Panel);t.setTextDatum(TL_DATUM);t.setTextColor(White,Panel);t.drawString(ecuName(i),18,y+9,2);
   const auto& m=view.modules[i];t.setTextDatum(TR_DATUM);t.setTextColor(m.state==uint8_t(ObdDtc::State::NoDtcs)?Cyan:Amber,Panel);
   t.drawString(stateName(m.state)+(m.count?" ("+String(m.count)+")":""),461,y+9,2);
  }
  maxOffset=ObdDtc::EcuCount*38-125;
 } else {
  const auto& m=view.modules[ecu];int y=100-offset;
  y=wrap(t,ecuName(ecu)+" / "+categories[category],y,Cyan);
  y=wrap(t,stateName(m.state),y+4,Amber);
  if(m.nrc) y=wrap(t,"NRC 0x"+String(m.nrc,HEX)+" / "+ObdDtc::negativeResponseName(m.nrc),y,Amber);
  if(detailMode==0) {
   ObdDtc::Report report;
   if((m.state==uint8_t(ObdDtc::State::NoDtcs) || m.state==uint8_t(ObdDtc::State::DtcsPresent)) && ObdDtc::parse(ObdDtc::Modes[category],view.raw,view.rawLength,report)) {
    if(!report.count) y=wrap(t,"No codes reported for this ECU and category.",y+12,White);
    for(size_t i=0;i<report.count;++i) {
     char code[6];ObdDtc::formatCode(report.codes[i],code,sizeof(code));y=wrap(t,code,y+12,White);
     y=wrap(t,lookupGenericDtcDescription(report.codes[i]).text,y,Muted);
    }
   } else y=wrap(t,"No valid code list. See RAW for the reply.",y+12,Muted);
  } else if(detailMode==1) {
   y=wrap(t,"CAN1 / functional request 0x7DF / physical flow control 0x"+String(0x7E0+ecu,HEX),y+8,Muted);
   y=wrap(t,"OBD mode 0x"+String(ObdDtc::Modes[category],HEX)+" / raw reply (hex)",y,Muted);
   String raw;for(size_t i=0;i<view.rawLength;++i){char b[4];snprintf(b,sizeof(b),"%02X ",view.raw[i]);raw+=b;}y=wrap(t,raw.length()?raw:"No response bytes",y+8,White);
  } else {
   const auto& c=view.context;
   y=wrap(t,"Session: "+String(c.sessionId),y+8,White);
   y=wrap(t,"Start uptime: "+String(c.startedMs/1000)+" s / ECU completed: "+String(view.completedMs/1000)+" s",y,Muted);
   y=wrap(t,"RPM: "+String(c.rpmAvailable?String(c.rpm,0):"unknown")+" / odometer: "+String(c.odometerAvailable?String(c.odometerKm,1):"unknown"),y,White);
   y=wrap(t,c.epochSeconds?"UTC epoch: "+String((unsigned long)c.epochSeconds):"Wall-clock time was unavailable",y,Muted);
   y=wrap(t,"OBD results are held in RAM until the next OBD scan or restart.",y+8,Muted);
   y=wrap(t,view.message,y+8,Muted);
   y=wrap(t,"Export frame logs over USB: dtc log",y,Muted);
  }
  maxOffset=max(0,y+offset-221);
 }
 t.resetViewport();const int clippedOffset=constrain(offset,0,maxOffset);if(clippedOffset!=offset) {offset=clippedOffset;dirty=true;}
 t.setTextDatum(MC_DATUM);t.setTextColor(fresh?Muted:Amber,Bg);
 const String footer=!live?"LINK LOST":!fresh && have?"Results stale - waiting for refresh":notice.length()?notice:!have?DisplayLink::message():view.phase==1?"READING OBD "+String(view.completed)+"/3 modes":view.phase==3?"SCAN CANCELLED / completed results kept":"Read-only OBD / tap category / scroll list";
 // Keep long acknowledgement/error text within the footer's one-line width.
 String footerText=footer;
 if(footerText.length()>51) {footerText=footerText.substring(0,48);footerText+="...";}
 t.drawString(footerText,240,233,2);
 String vin=DisplayLink::vinText();if(vin.length()==17) vin="LAST VIN: "+vin;
 if(vin.length()>39) vin=vin.substring(0,36)+"...";
 t.setTextDatum(TL_DATUM);t.drawString(vin,8,254,2);
 t.fillRoundRect(372,247,100,26,5,Panel);t.setTextDatum(MC_DATUM);t.setTextColor(Cyan,Panel);t.drawString("READ VIN",422,260,2);
}
}
