#include <cassert>
#include <cstdlib>
#include <cstdio>
#include <vector>
#include <array>
#include <utility>
#include "ui/UiScreens.h"
#include "ui/UiWidgets.h"
#include "ui/UiTheme.h"
#include "ui/DashboardMetrics.h"
#include "core/DisplayManager.h"
#include "core/TouchInput.h"
#include "core/BacklightManager.h"
#include "display_link.h"
#include "FuelLinkMock.h"
#include "dtc_ui.h"
#include "obd_ui.h"
#include "UiConfig.h"
#include <Preferences.h>
#undef assert
#define assert(condition) do {if(!(condition)) {std::fprintf(stderr,"Assertion failed at line %d: %s\n",__LINE__,#condition);std::exit(1);}} while(false)
struct SystemStatus {};
uint32_t testNow=0;
Telemetry::Packet sample;
bool live=true;
std::vector<int> actions;
struct Reading { String title,value; uint16_t colour; Bounds bounds; bool full,buffered; bool dial=false; };
std::vector<Reading> readings;
struct Button { String label; Bounds bounds; bool selected; };
std::vector<Button> buttons;
int dtcEntries=0,dtcTicks=0,dtcScroll=0,obdEntries=0,obdTicks=0,obdScroll=0;
namespace UiWidgets {
void drawHeader(DisplayManager&,const char*,const char*) {}
void drawFittedText(DisplayManager& d,const char* text,Bounds,uint16_t,uint8_t) { d.texts.push_back(text); }
void drawButton(DisplayManager&,const char* label,Bounds bounds,bool,bool selected) { buttons.push_back({label,bounds,selected}); }
void drawValueCard(DisplayManager& display,const char* title,const char* value,const char*,Bounds bounds,uint16_t colour,bool full) { readings.push_back({title,value,colour,bounds,full,display.updateInProgress}); }
void drawDialCard(DisplayManager& display,const DriveDials::Dial& dial,float value,bool available,Bounds bounds,bool full) {
 const auto colour=available?UiTheme::reading(DriveDials::color(DriveDials::band(dial,value))):UiTheme::Dark.secondaryText;
 readings.push_back({dial.title,available?String(value,unsigned(dial.decimals)):String("--"),colour,bounds,full,display.updateInProgress,true});
}
}
namespace DisplayLink {
String vinText() {return "MPBUMFF50GX123456";}
bool snapshot(Telemetry::Packet& packet) { packet=sample; return live; }
bool result(DisplayControl::Response& out) { return TestFuelLink::result(out); }
String message() { return "Waiting for Autosport..."; }
bool busy() { return TestFuelLink::pending; }
bool fuelCommand(DisplayControl::Action action,uint16_t amount) {return TestFuelLink::command(action,amount);}
bool request(DisplayControl::Action action,uint8_t,bool) { if(!live) return false; actions.push_back(action); return true; }
}
namespace DtcUi {
void enter() { ++dtcEntries; }
void touch(int,int) {}
void scroll(int dy) { dtcScroll+=dy; }
void tick(DtcGraphics&,const Telemetry::Packet&,bool,bool) { ++dtcTicks; }
}
namespace ObdUi {
void enter() { ++obdEntries; }
void touch(int,int) {}
void scroll(int dy) { obdScroll+=dy; }
void tick(DtcGraphics&,const Telemetry::Packet&,bool,bool) { ++obdTicks; }
}
int main() {
 using namespace Telemetry;
 DisplayManager display; BacklightManager backlight; SystemStatus status;
 UiScreens ui(display,backlight,status); TouchInput touch;
 auto event=[&](int x,int y,bool down) { touch.sample(x,y,down); ui.handleTouch(touch); };
 auto tap=[&](int x,int y) { event(x,y,true); event(x,y,false); ui.update(); };
 auto swipe=[&](bool forward) {
  const int from=forward?850:170,to=forward?170:850;
  event(from,260,true);event(to,260,true);event(to,260,false);ui.update();
  testNow+=UiConfig::SlideMs;ui.update();
 };
 for(int i=0;i<Count;++i) set(sample,Field(i),12.3f);
 set(sample,TripBDistance,456.7f); set(sample,Coolant,99.96f);
 ui.begin(); assert(readings.size()==4);
 assert(display.updateStarts==1 && display.updateEnds==1 && !display.updateInProgress);
 for(const auto& reading:readings) assert(reading.buffered);
 assert(buttons.size()==4 && buttons[0].label=="< PAGE" && buttons[1].label=="DIAL GAUGE  1/2" && buttons[2].label=="PAGE >" && buttons[3].label=="MENU");
 assert(buttons[0].bounds.x==4 && buttons[1].bounds.x==345 && buttons[2].bounds.x==686 && buttons[2].bounds.w==334);
 for(int i=0;i<3;++i) assert(buttons[i].bounds.y==520 && buttons[i].bounds.h==76);
 assert(!buttons[0].selected && buttons[1].selected && !buttons[2].selected);
 const Field dialFields[]={Coolant,Atf,BoostPsi,StarterVoltage};
 for(int i=0;i<4;++i) {assert(readings[i].dial && readings[i].bounds.w==488 && readings[i].bounds.h==210);assert(DashboardMetrics::tileAt(DashboardMetrics::Drive2Page,false,i).field==dialFields[i]);}
 readings.clear();tap(500,570);assert(readings.empty()); // Centre keeps the main dial page selected.
 readings.clear();tap(850,570);assert(readings.size()==9 && readings[0].title=="SPEED");
 assert(readings[1].title=="RPM" && readings[3].title=="COOLANT" && readings[4].title=="TRANSMISSION");
 const Field driveFields[]={Speed,Rpm,BoostPsi,Coolant,Atf,Gear,FuelRemaining,EgtPre,Dpf};
 for(int i=0;i<9;++i) {
  assert(DashboardMetrics::tileAt(0,false,i).field==driveFields[i]);
  const auto& bounds=readings[i].bounds;
  assert(bounds.h==134 && bounds.w==320 && bounds.x==16+(i%3)*336 && bounds.y==64+(i/3)*150);
  assert(bounds.y+bounds.h<=516);
 }
 readings.clear(); tap(500,570); assert(readings.empty()); // Current-page label keeps Drive selected.
 readings.clear(); tap(850,570); assert(readings.size()==9 && readings[2].title=="MAF" && readings[8].title=="DPF SOOT");
 assert(buttons[buttons.size()-3].label=="ENGINE/FUEL  3/10");
 const Field mergedFields[]={Load,Map,Maf,Throttle,Intake,ChargeAir,FuelRate,Rail,Dpf,
     EgtPre,EgtPost,ModuleVoltage,FuelLevel,FuelRemaining,DesiredRail,FuelTemp,Egr,EgrError};
 assert(DashboardMetrics::tileCount(2)==18 && DashboardMetrics::tileCount(4)==0);
 bool seen[Count]{};
 for(int i=0;i<18;++i) {
  const auto tile=DashboardMetrics::tileAt(2,false,i);
  assert(tile.field==mergedFields[i] && !seen[tile.field]);seen[tile.field]=true;
 }
 for(const auto& reading:readings) assert(reading.bounds.h==122 && reading.bounds.y+reading.bounds.h<=480);
 // Directional swipes only begin in the gauges. Small/vertical/diagonal/footer drags do nothing.
 readings.clear();
 for(const auto& drag:std::vector<std::array<int,4>>{{800,260,760,260},{800,260,790,100},{800,260,500,460},{800,498,200,498},{200,260,850,260}}) {
  event(drag[0],drag[1],true);event(drag[2],drag[3],true);event(drag[2],drag[3],false);ui.update();
  assert(readings.empty() && display.slideStarts==0);
 }
 const int beforeSlide=display.navigationFrames;
 readings.clear();swipe(true);assert(readings.size()==9 && readings[0].title=="EGT PRE" && readings[2].title=="PCM VOLTAGE" && readings[8].title=="EGR ERROR");
 assert(display.navigationFrames==beforeSlide && display.slideTop==64 && display.slideHeight==416);
 assert(display.slideOffsets.back()==1024 && display.slideDirections.back());
 readings.clear();swipe(true);assert(readings.empty()); // No wrap at the final panel.
 readings.clear();set(sample,EgtPost,450);ui.update();assert(readings.size()==1 && readings[0].title=="EGT POST");
 readings.clear();swipe(false);assert(readings.size()==9 && readings[0].title=="ENGINE LOAD" && !display.slideDirections.back());
 // Animation advances without redrawing navigation, then uses the latest telemetry.
 const int fixedNavigation=display.navigationFrames;
 event(850,260,true);event(170,260,true);event(170,260,false);ui.update();
 assert(ui.refreshIntervalMs()==UiConfig::AnimationFrameMs && !ui.needsImmediateUpdate());
 readings.clear();set(sample,EgtPost,451);testNow+=UiConfig::SlideMs/2;ui.update();
 assert(display.slideOffsets.back()==512 && readings.empty() && display.navigationFrames==fixedNavigation);
 event(850,570,true);event(850,570,false); // A touch during animation cannot change pages.
 display.slideFinished=false;
 testNow+=UiConfig::SlideMs/2;ui.update();
 assert(readings.empty() && ui.refreshIntervalMs()==UiConfig::AnimationFrameMs);
 event(850,570,true);event(850,570,false); // Keep ignoring input until scanout acknowledges the swap.
 display.slideFinished=true;
 ui.update();
 assert(readings.size()==1 && readings[0].title=="EGT POST" && readings[0].value=="451.0" && !readings[0].full);
 assert(ui.refreshIntervalMs()==UiConfig::RefreshMs);
 readings.clear();swipe(false);assert(readings.size()==9 && readings[0].title=="ENGINE LOAD");
 // If animation buffers are unavailable, the swipe still opens the extra readings.
 display.slideAvailable=false;readings.clear();
 event(850,260,true);event(170,260,true);event(170,260,false);ui.update();
 assert(readings.size()==9 && readings[0].title=="EGT PRE");
 display.slideAvailable=true;readings.clear();swipe(false);assert(readings.size()==9);
 // A slightly diagonal initial sample must not discard a horizontal swipe.
 readings.clear();event(850,260,true);event(820,280,true);assert(!ui.needsImmediateUpdate());
 event(760,290,true);assert(ui.needsImmediateUpdate());ui.update();
 assert(readings.size()==9 && readings[0].title=="EGT PRE"); // Responds before release.
 testNow+=UiConfig::SlideMs;ui.update();
 const int swipeCount=display.slideStarts;
 event(150,290,true);ui.update();event(150,290,false);ui.update();
 assert(display.slideStarts==swipeCount); // One panel change per held gesture.
 readings.clear();swipe(false);assert(readings.size()==9);
 readings.clear(); tap(850,570); assert(readings.size()==4 && readings[0].title=="STARTER VOLTAGE");
 const Field batteryFields[]={StarterVoltage,StarterSoc,StarterCurrent,StarterTemp};
 assert(DashboardMetrics::tileCount(3)==4);
 for(int i=0;i<4;++i) {
  assert(DashboardMetrics::tileAt(3,false,i).field==batteryFields[i]);
  assert(readings[i].title==DashboardMetrics::tileAt(3,false,i).label);
  assert(readings[i].bounds.w==488 && readings[i].bounds.h==210);
  assert(readings[i].bounds.x==16+(i%2)*504 && readings[i].bounds.y==64+(i/2)*226);
  assert(readings[i].bounds.y+readings[i].bounds.h<=516);
 }
 // Battery has one panel of battery readings, with no extra-reading swipe.
 const int batterySlides=display.slideStarts;readings.clear();swipe(true);swipe(false);
 assert(readings.empty() && display.slideStarts==batterySlides);
 tap(100,570);
 readings.clear();tap(100,570);assert(readings.size()==9 && readings[0].title=="SPEED");
 readings.clear();tap(100,570);assert(readings.size()==4 && readings[0].dial);
 readings.clear();tap(850,570);assert(readings.size()==9 && readings[0].title=="SPEED");
 readings.clear(); set(sample,Coolant,105.0f); ui.update();
 assert(readings.size()==1 && readings[0].title=="COOLANT" && readings[0].colour==0xF800);
 auto checkColourChange=[&](Field field,float before,float after,uint16_t colour) {
  set(sample,field,before); ui.update(); readings.clear(); set(sample,field,after); ui.update();
  assert(readings.size()==1 && readings[0].colour==colour && !readings[0].full);
 };
 checkColourChange(Atf,109.96f,110.0f,UiTheme::Readings::Pressure);
 checkColourChange(Atf,119.96f,120.0f,0xF800);
 checkColourChange(FuelRemaining,10.0f,9.99f,0xF800);
 // Several fast readings share one completed update. Pending presentation keeps
 // both images frozen; newer telemetry is picked up after acknowledgement.
 readings.clear();const int updateFrames=display.updateEnds;
 set(sample,Speed,40);set(sample,Rpm,2100);set(sample,BoostPsi,17);ui.update();
 assert(readings.size()==3 && display.updateEnds==updateFrames+1);
 for(const auto& reading:readings) assert(reading.buffered);
 readings.clear();display.frameWaiting=true;display.frameFinished=false;
 set(sample,Speed,41);set(sample,Rpm,2200);ui.update();
 assert(readings.empty() && display.updateEnds==updateFrames+1);
 display.frameFinished=true;ui.update();assert(readings.size()==2);
 for(const auto& reading:readings) assert(reading.buffered);
 readings.clear();display.updateAvailable=false;set(sample,Speed,42);ui.update();
 assert(readings.size()==1 && !readings[0].buffered);
 display.updateAvailable=true;readings.clear();
 // Drive combines the range selector with PCM engaged gear, independently of
 // the TCM command. Selector-only and colour-only changes must repaint.
 auto expectGear=[&](const char* value,uint16_t colour) {
  ui.update();assert(readings.size()==1 && readings[0].title=="ENGAGED GEAR");
  assert(readings[0].value==value && readings[0].colour==colour && !readings[0].full);
  readings.clear();
 };
 readings.clear();set(sample,Gear,4);set(sample,CommandedGear,3);set(sample,Selector,46);set(sample,ShiftInput,458752);
 expectGear("D-4",UiTheme::Readings::Motion);
 set(sample,CommandedGear,2);ui.update();assert(readings.empty());
 for(const auto& range:std::vector<std::pair<float,const char*>>{{70,"P"},{60,"R"},{50,"N"}}) {
  set(sample,Selector,range.first);expectGear(range.second,UiTheme::Readings::Motion);
 }
 // Park/reverse/neutral remain visible with no valid forward-gear reading.
 set(sample,Gear,0,false);ui.update();assert(readings.empty());
 set(sample,Selector,70);expectGear("P",UiTheme::Readings::Motion);
 set(sample,Selector,60);expectGear("R",UiTheme::Readings::Motion);
 set(sample,Selector,50);expectGear("N",UiTheme::Readings::Motion);
 set(sample,Gear,0);ui.update();assert(readings.empty());
 set(sample,Selector,46);expectGear("--",UiTheme::Dark.secondaryText);
 for(int engaged=1;engaged<=6;++engaged) {
  set(sample,Gear,engaged);
  const String label="D-"+String(engaged);expectGear(label.c_str(),UiTheme::Readings::Motion);
 }
 set(sample,Gear,4);expectGear("D-4",UiTheme::Readings::Motion);
 set(sample,Selector,10);expectGear("S-4",0xF800);
 set(sample,Selector,46);expectGear("D-4",UiTheme::Readings::Motion);
 for(float input:{196608.0f,65536.0f,131072.0f}) {
  set(sample,ShiftInput,input);expectGear("D-4",0xF800);
  set(sample,ShiftInput,458752);expectGear("D-4",UiTheme::Readings::Motion);
 }
 // Masked selector/input values cannot leave the gear red, and a missing engaged
 // gear never falls back to the commanded gear or keeps a stale Sport colour.
 set(sample,Selector,10,false);set(sample,ShiftInput,196608,false);expectGear("4",UiTheme::Readings::Motion);
 set(sample,Gear,6);expectGear("6",UiTheme::Readings::Motion);
 set(sample,Selector,255);ui.update();assert(readings.empty());
 set(sample,Selector,10);expectGear("S-6",0xF800);
 set(sample,Gear,0,false);expectGear("--",UiTheme::Dark.secondaryText);
 set(sample,Gear,0);ui.update();assert(readings.empty());
 set(sample,Gear,255);ui.update();assert(readings.empty());
 set(sample,Gear,4);expectGear("S-4",0xF800);
 set(sample,Selector,70);expectGear("P",UiTheme::Readings::Motion);
 live=false;ui.update();assert(readings.size()==9 && readings[5].value=="--" && readings[5].colour==UiTheme::Dark.secondaryText);
 live=true;ui.update();readings.clear();set(sample,Selector,46);set(sample,ShiftInput,458752);
 expectGear("D-4",UiTheme::Readings::Motion);
 // Swipes never navigate or redraw the fixed buttons; live readings continue.
 const int frames=display.navigationFrames;
 testNow=10000; event(900,570,true);
 testNow+=10; event(840,570,true); assert(display.navigationFrames==frames);
 testNow+=10; event(810,567,true); assert(display.navigationFrames==frames);
 readings.clear(); set(sample,Speed,21); ui.update(); assert(readings.size()==1 && readings[0].title=="SPEED");
 testNow+=24; event(100,565,true); event(100,565,false); ui.update(); assert(display.navigationFrames==frames);
 const int stableFrames=display.navigationFrames;
 event(900,570,true); event(895,510,true); event(600,500,true); event(600,500,false);
 assert(display.navigationFrames==stableFrames && actions.empty() && dtcEntries==0);
 // Holding an arrow causes one page change on release, without auto-repeat.
 readings.clear(); event(100,570,true); testNow+=3000; event(100,570,true); ui.update(); assert(readings.empty());
 event(100,570,false); ui.update(); assert(readings.size()==4 && readings[0].dial);
 tap(850,570);
 NavigationBar probe;
 assert(probe.pageAt(display,340,570)==11 && probe.pageAt(display,341,570)==DashboardMetrics::Drive2Page && probe.pageAt(display,681,570)==DashboardMetrics::Drive2Page && probe.pageAt(display,682,570)==0);
 assert(probe.pageAt(display,-1,570)==-1 && probe.pageAt(display,1024,570)==-1 && probe.pageAt(display,850,515)==-1);
 const int order[]={DashboardMetrics::Drive2Page,0,2,3,1,5,6,7,9,11};
 static_assert(sizeof(order)/sizeof(order[0])==NavigationBar::PageCount,"Ten visible pages");
 assert(DashboardMetrics::tileCount(10)==0);
 // Reference has one card per active telemetry field plus VIN,
 // with unique titles and the original reference sources still at the front.
 const Field originalReference[]={PcmHighSpeed,PcmCoolant,PcmRpm,PcmSpeed,PcmIntake,PcmAmbient,
     PcmFuelRate,TcmHighSpeed,TcmRpm,TcmSpeed,StandardSpeed,Ambient};
 const int referenceTotal=DashboardMetrics::tileCount(9);
 assert(referenceTotal==DashboardMetrics::GaugeCount+1 && DashboardMetrics::panelCount(9,9)==11);
 bool referenceSeen[Count]{},vinSeen=false;
 for(int i=0;i<referenceTotal;++i) {
  const auto tile=DashboardMetrics::tileAt(9,false,i);
  if(i<12) assert(tile.field==originalReference[i]);
  if(tile.kind==DashboardMetrics::TileKind::Vin) {
   assert(!vinSeen && tile.field==Count);vinSeen=true;
  } else {
   assert(tile.field<Count && !isCenturyField(tile.field) && !referenceSeen[tile.field]);referenceSeen[tile.field]=true;
  }
  for(int previous=0;previous<i;++previous)
   assert(String(tile.label)!=DashboardMetrics::tileAt(9,false,previous).label);
 }
 for(int i=0;i<Count;++i) assert(referenceSeen[i]==!isCenturyField(Field(i)));
 bool pickerSeen[Count]{};
 for(int i=0;i<DashboardMetrics::GaugeCount;++i) {
  const auto field=DashboardMetrics::gaugeField(i);
  assert(field<Count && !isCenturyField(field) && !pickerSeen[field]);pickerSeen[field]=true;
 }
 assert(DashboardMetrics::gaugeField(DashboardMetrics::GaugeCount)==Count);
 for(const auto& tile:DashboardMetrics::linkTiles) assert(!isCenturyField(tile.field));
 assert(vinSeen);
 for(int i=0;i<NavigationBar::PageCount;++i) { assert(probe.selected()==order[i]); assert(probe.selectAt(display,850,570)); }
 assert(probe.selected()==DashboardMetrics::Drive2Page);
 for(int i=NavigationBar::PageCount-1;i>=0;--i) { assert(probe.selectAt(display,100,570)); assert(probe.selected()==order[i]); }
 assert(!probe.selectAt(display,500,570));
 tap(850,570);tap(850,570);
 readings.clear(); tap(850,570); assert(readings.size()==9 && readings[0].title=="DISTANCE" && readings[0].value=="12.3");
 checkColourChange(TripRange,80.0f,79.96f,0xF800);
 assert(buttons.back().label=="SHOW TRIP B");
 assert(std::any_of(buttons.begin(),buttons.end(),[](const Button& b){return b.label=="TRIP A / RESET 5/10";}));
 readings.clear();swipe(true);assert(readings.size()==3 && readings[0].title=="MAX COOLANT" && readings[1].title=="MAX RAIL" && readings[2].title=="MOVING TIME");
 readings.clear();tap(900,490);assert(readings[0].value=="456.7" && buttons.back().label=="SHOW TRIP A");
 assert(readings.size()==9); // Switching trips returns to the summary panel.
 assert(std::any_of(buttons.begin(),buttons.end(),[](const Button& b){return b.label=="TRIP B / RESET 5/10";}));
 readings.clear();tap(500,570);assert(actions.empty() && readings.empty());
 assert(std::find(display.texts.begin(),display.texts.end(),"Reset Trip B?")!=display.texts.end());
 event(800,340,true); const uint32_t holdStart=testNow;
 testNow=holdStart+1999; event(800,340,true); assert(actions.empty());
 testNow=holdStart+2000; event(800,340,true); assert(actions.size()==1 && actions[0]==DisplayControl::ResetTripB);
 event(800,340,true); event(800,340,false); assert(actions.size()==1);
 ui.update(); tap(500,570); tap(100,340); assert(actions.size()==1);
 live=false; tap(500,570); event(800,340,true); testNow+=2000; event(800,340,true); event(800,340,false);
 assert(actions.size()==1); live=true; ui.update();
 // Dragging across page buttons must not activate the release button.
 event(900,570,true); event(0,570,true); event(0,570,false); assert(dtcEntries==0);
 readings.clear();tap(850,570); // Trip -> Trans.
 const Field transFields[]={Gear,Selector,ShiftInput,OutputShaft,Atf,TcmVoltage};
 assert(DashboardMetrics::tileCount(5)==6 && readings.size()==6);
 bool transSeen[Count]{};
 for(int i=0;i<6;++i) {
  const auto tile=DashboardMetrics::tileAt(5,false,i);
  assert(tile.field==transFields[i] && !transSeen[tile.field]);transSeen[tile.field]=true;
  assert(readings[i].title==tile.label && readings[i].bounds.h==134);
 }
 const int transSlides=display.slideStarts;readings.clear();swipe(true);swipe(false);
 assert(readings.empty() && display.slideStarts==transSlides);
 tap(850,570);tap(850,570); // Trans -> Vehicle -> DTC.
 assert(dtcEntries==1 && dtcTicks==1 && actions.size()==1);
 event(500,300,true); event(500,200,true); event(500,200,false); assert(dtcScroll==50);
 // LCD presentation must not block touch polling or expose either staging image.
 display.frameWaiting=true;display.frameFinished=false;
 const int pendingTicks=dtcTicks,pendingNavigation=display.navigationFrames;
 event(500,300,true);event(500,250,true);event(500,250,false);ui.update();
 assert(dtcScroll==75 && dtcTicks==pendingTicks && ui.refreshIntervalMs()==UiConfig::AnimationFrameMs);
 readings.clear();tap(850,570);assert(obdEntries==0 && obdTicks==0 && readings.empty() && display.navigationFrames==pendingNavigation);
 display.frameFinished=true;ui.update();
 assert(readings.size()==9 && readings[0].title=="PCM 1505" && display.navigationFrames==pendingNavigation+1 && ui.refreshIntervalMs()==UiConfig::RefreshMs);
 assert(std::any_of(buttons.begin(),buttons.end(),[](const Button& b){return b.label=="REFERENCE  9/10";}));
 event(500,300,true); event(500,200,true); event(500,200,false); assert(obdScroll==0 && dtcScroll==75);
 tap(100,570); assert(dtcEntries==2 && actions.size()==1);
 for(int i=0;i<12;++i) {
  const auto a=DashboardMetrics::tileAt(1,false,i),b=DashboardMetrics::tileAt(1,true,i);
  assert(a.field!=b.field); assert(a.field>=TripDistance && a.field<=TripMovingSeconds);
  assert(b.field>=TripBDistance && b.field<=TripBMovingSeconds);
 }
 tap(100,570);tap(100,570);tap(100,570);tap(100,570);tap(100,570);tap(100,570);tap(100,570); // Ford -> Drive
 readings.clear();tap(100,570); // Link page: seven gauges and a full VIN.
 assert(readings.size()==8 && readings[7].title=="VIN / LAST READ" && readings[7].value=="MPBUMFF50GX123456");
 assert(readings[7].bounds.x==352 && readings[7].bounds.y==340 && readings[7].bounds.h==122);
 tap(850,570); // Link -> Drive
 tap(850,570);tap(850,570);tap(850,570);tap(850,570); // Trip A on entry
 tap(500,570);assert(actions.size()==1); // Centre opens confirmation only
 event(800,340,true);testNow+=2000;event(800,340,true);event(800,340,false);
 assert(actions.size()==2 && actions[1]==DisplayControl::ResetTrip);
 // Every gauge page uses at most nine cards, and every remaining metric is reachable.
 UiScreens allPages(display,backlight,status);
 auto panelTap=[&](int x,int y) {
  touch.sample(x,y,true);allPages.handleTouch(touch);
  touch.sample(x,y,false);allPages.handleTouch(touch);
  allPages.update();
 };
 auto panelSwipe=[&](bool forward) {
  const int from=forward?850:170,to=forward?170:850;
  touch.sample(from,260,true);allPages.handleTouch(touch);
  touch.sample(to,260,true);allPages.handleTouch(touch);
  touch.sample(to,260,false);allPages.handleTouch(touch);allPages.update();
  testNow+=UiConfig::SlideMs;allPages.update();
 };
 readings.clear();allPages.begin();
 for(int page:order) {
  const int total=DashboardMetrics::tileCount(page);
  const int capacity=DashboardMetrics::panelCapacity(page,9);
  if(total) {
   assert(readings.size()==size_t(std::min(total,capacity)));
   for(int i=0;i<std::min(total,capacity);++i) assert(readings[i].title==DashboardMetrics::tileAt(page,false,i).label);
   for(const auto& reading:readings) {
    assert(reading.bounds.w==((page==3 || page==DashboardMetrics::Drive2Page)?488:320) && reading.bounds.h>=117);
    assert(reading.bounds.x>=16 && reading.bounds.x+reading.bounds.w<=1008);
    assert(reading.bounds.y>=64 && reading.bounds.y+reading.bounds.h<=((page==0 || page==3 || page==5 || page==DashboardMetrics::Drive2Page)?516:page==1?464:480));
   }
   if(total>capacity) {
    const int panels=DashboardMetrics::panelCount(page,9),navFrames=display.navigationFrames;
    for(int panel=1;panel<panels;++panel) {
     readings.clear();panelSwipe(true);
     const int first=panel*capacity,visible=std::min(capacity,total-first);
     assert(readings.size()==size_t(visible) && display.slideDirections.back());
     if(page!=DashboardMetrics::Drive2Page) assert(display.navigationFrames==navFrames);
     for(int i=0;i<visible;++i) {
      const auto tile=DashboardMetrics::tileAt(page,false,first+i);
      assert(readings[i].title==tile.label);
      if(tile.kind==DashboardMetrics::TileKind::Vin) assert(readings[i].value=="MPBUMFF50GX123456");
     }
     if(page==9) {
      const String counter="Readings "+String(panel+1)+"/"+String(panels);
      assert(display.texts.back().find(counter)==0);
     }
     const size_t staleChanges=std::count_if(readings.begin(),readings.end(),[](const Reading& reading) {
      return reading.value!="--" || reading.colour!=UiTheme::Dark.secondaryText;
     });
     live=false;readings.clear();allPages.update();
     assert(readings.size()==staleChanges);
     for(const auto& reading:readings) assert(reading.value=="--" && reading.colour==UiTheme::Dark.secondaryText);
     live=true;allPages.update();
    }
    const int finalSlides=display.slideStarts;
    readings.clear();panelSwipe(true);assert(readings.empty() && display.slideStarts==finalSlides);
    for(int panel=panels-2;panel>=0;--panel) {
     readings.clear();panelSwipe(false);
     assert(readings.size()==size_t(capacity) && !display.slideDirections.back());
     if(page!=DashboardMetrics::Drive2Page) assert(display.navigationFrames==navFrames);
     for(int i=0;i<capacity;++i) assert(readings[i].title==DashboardMetrics::tileAt(page,false,panel*capacity+i).label);
    }
    const int firstSlides=display.slideStarts;
    readings.clear();panelSwipe(false);assert(readings.empty() && display.slideStarts==firstSlides);
    if(page==9) {
     // Page arrows return a large catalogue to its first reading panel.
     panelSwipe(true);panelSwipe(true);readings.clear();panelTap(850,570);
     assert(readings.size()==8 && readings[7].title=="VIN / LAST READ");
     readings.clear();panelTap(100,570);
     assert(readings.size()==9 && readings[0].title=="PCM 1505");
     assert(display.texts.back().find("Readings 1/11")==0);
    }
   }
  }
  readings.clear();panelTap(850,570);
 }
 assert(readings.size()==4 && readings[0].title=="ENGINE TEMP" && actions.size()==2);
 // Falling soot is tracked independently of the visible page. Repeated snapshots
 // hold the red cue without extending its timeout or causing extra redraws.
 sample={};live=true;testNow=10000;set(sample,Dpf,70);
 UiScreens sootUi(display,backlight,status);
 auto expectSoot=[&](const char* value,uint16_t colour) {
  const auto found=std::find_if(readings.begin(),readings.end(),[](const Reading& reading) {
   return reading.title=="DPF SOOT LOAD" || reading.title=="DPF SOOT";
  });
  assert(found!=readings.end() && found->value==value && found->colour==colour);
  readings.clear();
 };
 auto sootValue=[&](float value,const char* text,uint16_t colour) {
  set(sample,Dpf,value);sootUi.update();assert(readings.size()==1);expectSoot(text,colour);
 };
 auto sootTap=[&](int x) {
  touch.sample(x,570,true);sootUi.handleTouch(touch);
  touch.sample(x,570,false);sootUi.handleTouch(touch);sootUi.update();
 };
 readings.clear();sootUi.begin();readings.clear();sootTap(850);expectSoot("70.0",UiTheme::Readings::Fuel);
 sootValue(69,"69.0",0xF800);
 testNow+=30000;sootUi.update();assert(readings.empty());
 sootValue(68,"68.0",0xF800); // Each drop renews the hold.
 testNow+=UiConfig::DpfFallingHoldMs-1;sootUi.update();assert(readings.empty());
 ++testNow;sootUi.update();assert(readings.size()==1);expectSoot("68.0",UiTheme::Readings::Fuel);
 sootValue(67,"67.0",0xF800);sootValue(68,"68.0",UiTheme::Readings::Fuel);
 sootValue(67,"67.0",0xF800);
 set(sample,Dpf,0,false);sootUi.update();expectSoot("--",UiTheme::Dark.secondaryText);
 sootValue(65,"65.0",UiTheme::Readings::Fuel); // Missing data breaks the baseline.
 sootValue(64,"64.0",0xF800);
 live=false;sootUi.update();expectSoot("--",UiTheme::Dark.secondaryText);
 live=true;set(sample,Dpf,62);sootUi.update();expectSoot("62.0",UiTheme::Readings::Fuel);
 sootValue(61,"61.0",0xF800);
 ++sample.boot;sootValue(60,"60.0",UiTheme::Readings::Fuel);
 sootValue(59,"59.0",0xF800);
 sample.flags=GenericObdMode;sootUi.update();expectSoot("59.0",UiTheme::Readings::Fuel);
 sample.flags=0;set(sample,Dpf,57);sootUi.update();expectSoot("57.0",UiTheme::Readings::Fuel);
 // The two-minute hold also expires correctly across millis() rollover.
 testNow=UINT32_MAX-1000;sootValue(80,"80.0",UiTheme::Readings::Fuel);
 sootValue(79,"79.0",0xF800);
 testNow+=UiConfig::DpfFallingHoldMs-1;sootUi.update();assert(readings.empty());
 ++testNow;sootUi.update();expectSoot("79.0",UiTheme::Readings::Fuel);
 sootValue(78,"78.0",0xF800);
 sootTap(850);expectSoot("78.0",0xF800); // Engine/Fuel uses the same cue.
 sootTap(850);readings.clear(); // Battery has no soot card.
 set(sample,Dpf,77);sootUi.update();assert(readings.empty());
 sootTap(100);expectSoot("77.0",0xF800);
 sootTap(100);expectSoot("77.0",0xF800); // Drive
 sootTap(100);readings.clear();sootTap(100);readings.clear();sootTap(100);readings.clear(); // Main -> Link -> Reference
 int sootIndex=0;
 while(DashboardMetrics::tileAt(9,false,sootIndex).field!=Dpf) {++sootIndex;assert(sootIndex<Count+1);}
 for(int panel=0;panel<sootIndex/UiConfig::CardsPerPanel;++panel) {
  touch.sample(850,260,true);sootUi.handleTouch(touch);
  touch.sample(170,260,true);sootUi.handleTouch(touch);
  touch.sample(170,260,false);sootUi.handleTouch(touch);sootUi.update();
  testNow+=UiConfig::SlideMs;sootUi.update();
 }
 expectSoot("77.0",0xF800);
 assert(actions.size()==2); // Trend monitoring sends no diagnostic commands.
 // Feature screens use real touch routes and the same persisted model as firmware.
 TestPreferences::values.clear();UiTheme::setNight(false);sample={};live=true;
 set(sample,Coolant,106);set(sample,Dimmer,0);set(sample,Dpf,70);set(sample,Odometer,10000);
 UiScreens enhanced(display,backlight,status);
 auto featureEvent=[&](int x,int y,bool down) {touch.sample(x,y,down);enhanced.handleTouch(touch);};
 auto featureTap=[&](int x,int y) {display.texts.clear();readings.clear();featureEvent(x,y,true);featureEvent(x,y,false);enhanced.update();};
 auto textHas=[&](const char* value) {return std::any_of(display.texts.begin(),display.texts.end(),[&](const std::string& text) {return text.find(value)!=std::string::npos;});};
 readings.clear();enhanced.begin();featureTap(850,570); // Open the configurable Drive cards.
 featureTap(100,260);assert(textHas("COOLANT - LAST 10 MINUTES"));
 featureTap(100,560);assert(readings.size()==9); // Graph BACK returns to the same dashboard.
 display.texts.clear();featureEvent(100,120,true);testNow+=799;featureEvent(100,120,true);enhanced.update();
 assert(!textHas("CHOOSE GAUGE"));
 ++testNow;featureEvent(100,120,true);enhanced.update();assert(textHas("CHOOSE GAUGE FOR POSITION 1"));
 featureEvent(100,120,false);enhanced.update(); // Release after a hold cannot also open a graph.
 featureTap(500,160);assert(textHas("DRIVE LAYOUT")); // Choose RPM, swapping with position 2.
 featureTap(900,560);assert(readings[0].title=="RPM" && readings[1].title=="SPEED");
 DashboardFeatures::Settings saved;DashboardFeatures::DpfRecords savedHistory;
 DashboardFeatures::Store::load(saved,savedHistory);assert(saved.drive[0]==Rpm && saved.drive[1]==Speed);
 featureTap(470,24);assert(textHas("DASHBOARD MENU"));
 featureTap(200,320);featureTap(850,160);assert(textHas("CHOOSE GAUGE FOR POSITION 3"));
 featureTap(900,560);featureTap(100,160); // Picker page 2: Fuel Rate.
 assert(textHas("DRIVE LAYOUT"));featureTap(100,560);featureTap(100,560); // Cancel -> Menu -> Drive.
 DashboardFeatures::Store::load(saved,savedHistory);assert(saved.drive[2]==BoostPsi);
 featureTap(470,24);featureTap(750,180);assert(textHas("WARNING LIMITS"));
 assert(textHas("LOW STARTER VOLTAGE") && !textHas("LOW AUX CHARGE"));
 featureTap(900,136);featureTap(900,560);
 DashboardFeatures::Store::load(saved,savedHistory);assert(saved.limits[DashboardFeatures::HotCoolant]==106);
 display.texts.clear();testNow+=2999;enhanced.update();assert(!textHas("HIGH COOLANT 106"));
 ++testNow;enhanced.update();assert(textHas("HIGH COOLANT 106"));
 featureTap(470,24);assert(textHas("HIGH COOLANT 106")); // Banner remains visible inside menus.
 featureTap(750,180);featureTap(70,136);featureTap(900,560); // Disable coolant warning.
 assert(textHas("AUTOSPORT CONNECTED"));
 DashboardFeatures::Store::load(saved,savedHistory);assert(!(saved.warnings&(1<<DashboardFeatures::HotCoolant)));
 set(sample,Dimmer,1);sample.flags=Dimmed;enhanced.update();assert(UiTheme::isNight());
 live=false;enhanced.update();assert(UiTheme::isNight()); // Link loss must not brighten a night screen.
 live=true;sample.flags=0;set(sample,Dimmer,0,false);enhanced.update();assert(UiTheme::isNight());
 set(sample,Dimmer,0);enhanced.update();assert(!UiTheme::isNight());
 featureTap(470,24);featureTap(750,320);featureTap(700,360);featureTap(900,560);
 assert(UiTheme::isNight());DashboardFeatures::Store::load(saved,savedHistory);assert(saved.night==DashboardFeatures::NightMode::Night);
 featureTap(470,24);featureTap(750,320);featureTap(700,260);featureTap(900,560);assert(!UiTheme::isNight());
 featureTap(470,24);featureTap(750,320);featureTap(700,160);featureTap(900,560); // Restore Auto.
 featureTap(470,24);featureTap(750,180);featureTap(900,136);TestPreferences::fail=true;
 featureTap(900,560);assert(textHas("Could not save settings"));TestPreferences::fail=false;
 DashboardFeatures::Store::load(saved,savedHistory);assert(saved.limits[DashboardFeatures::HotCoolant]==106);
 featureTap(100,560);featureTap(100,560);
 set(sample,Dpf,69);enhanced.update();set(sample,Dpf,60);testNow+=10000;enhanced.update();
 testNow+=DashboardFeatures::DpfHistory::HoldMs;enhanced.update();
 featureTap(470,24);featureTap(200,180);assert(textHas("DPF HISTORY") && textHas("70% > 60%"));
 featureTap(900,560);assert(textHas("Clear all saved DPF events?"));featureTap(200,300);
 DashboardFeatures::Store::load(saved,savedHistory);assert(savedHistory.count==1);
 featureTap(900,560);featureTap(750,300);DashboardFeatures::Store::load(saved,savedHistory);assert(savedHistory.count==0);
 UiScreens reloaded(display,backlight,status);readings.clear();reloaded.begin();
 assert(readings.size()==4 && readings[0].title=="ENGINE TEMP");
 touch.sample(850,570,true);reloaded.handleTouch(touch);touch.sample(850,570,false);reloaded.handleTouch(touch);readings.clear();reloaded.update();
 assert(readings[0].title=="RPM" && readings[1].title=="SPEED");
 featureTap(100,560);featureTap(100,560); // History -> Menu -> Drive.
 featureTap(470,24);featureTap(200,320);featureTap(100,160);
 int timeIndex=0;
 while(DashboardMetrics::gaugeField(timeIndex)!=EngineSeconds) {++timeIndex;assert(timeIndex<DashboardMetrics::GaugeCount);}
 for(int page=0;page<timeIndex/9;++page) featureTap(900,560);
 const int timeChoice=timeIndex%9;
 featureTap(176+(timeChoice%3)*336,160+(timeChoice/3)*112);featureTap(900,560);
 set(sample,EngineSeconds,3600);featureTap(100,120);assert(textHas("NOW  3600 s"));
 assert(actions.size()==2); // All five features remain local to the screen.
 TestPreferences::values.clear();UiTheme::setNight(false);sample={};sample.boot=7;live=true;TestFuelLink::meter.reset();TestFuelLink::commands.clear();TestFuelLink::pending=false;
 set(sample,Coolant,85);set(sample,Atf,80);set(sample,BoostPsi,17);set(sample,StarterVoltage,14);set(sample,Odometer,12345.6f);
 UiScreens extras(display,backlight,status);readings.clear();extras.begin();
 auto extraEvent=[&](int x,int y,bool down) {touch.sample(x,y,down);extras.handleTouch(touch);};
 auto extraTap=[&](int x,int y) {display.texts.clear();readings.clear();extraEvent(x,y,true);extraEvent(x,y,false);extras.update();};
 auto extraText=[&](const char* value) {return std::any_of(display.texts.begin(),display.texts.end(),[&](const std::string& text){return text.find(value)!=std::string::npos;});};
 assert(readings.size()==4 && readings[2].dial);
 for(const auto& level:std::vector<std::pair<float,DriveDials::Band>>{{17.9f,DriveDials::Band::Green},{18,DriveDials::Band::Orange},{21,DriveDials::Band::Red}}) {
  readings.clear();set(sample,BoostPsi,level.first);extras.update();assert(readings.size()==1 && readings[0].title=="BOOST" && readings[0].colour==UiTheme::reading(DriveDials::color(level.second)));
 }
 live=false;readings.clear();extras.update();assert(readings.size()==4);for(const auto& reading:readings) assert(reading.value=="--" && reading.full);
 live=true;extras.update();extraTap(100,120);assert(extraText("COOLANT - LAST 10 MINUTES"));extraTap(100,560);
 extraTap(470,24);extraTap(500,450);assert(extraText("BOOST COLOUR BANDS"));extraTap(900,160);extraTap(900,560);
 DashboardFeatures::DialSettings dialSaved;assert(DashboardFeatures::Store::load(dialSaved) && dialSaved.boostOrange==18.5f && dialSaved.boostRed==21);
 set(sample,Coolant,105);set(sample,Atf,130);set(sample,StarterVoltage,11.5f);set(sample,FuelRemaining,5);extras.update();testNow+=3000;extras.update();
 extraTap(470,24);extraTap(180,450);assert(extraText("WARNING HISTORY") && extraText("HIGH COOLANT") && extraText("LOW STARTER VOLTAGE"));
 DashboardFeatures::WarningRecords warningSaved;assert(DashboardFeatures::Store::load(warningSaved) && warningSaved.count==4);
 extraTap(900,560);assert(extraText("Clear all saved warning history?"));extraTap(200,300);
 DashboardFeatures::Store::load(warningSaved);assert(warningSaved.count==4);
 extraTap(900,560);extraTap(750,300);extras.update();DashboardFeatures::Store::load(warningSaved);assert(warningSaved.count==0);
 extraTap(100,560);extraTap(850,450);extras.update();assert(extraText("FUEL CORRECTION") && extraText("1.000x"));
 extraTap(100,430);assert(extraText("START FULL-TANK MEASUREMENT?"));extraTap(200,360);assert(!TestFuelLink::meter.state().tracking);
 extraTap(100,430);extraTap(750,360);assert(TestFuelLink::meter.state().tracking && TestFuelLink::commands.back().first==DisplayControl::BeginFuelFill);
 for(int i=0;i<5000;++i) TestFuelLink::meter.record(0.01,true,true,1000);
 testNow+=2000;extras.update();extras.update();
 extraTap(900,330);for(int i=0;i<5;++i) extraTap(740,330);
 extraTap(500,430);assert(extraText("CONFIRM FULL-TANK CALIBRATION") && extraText("1.100x"));extraTap(750,360);
 assert(TestFuelLink::commands.back()==std::make_pair(DisplayControl::ApplyFuel,uint16_t(550)) && std::abs(TestFuelLink::meter.state().factor-1.1f)<0.001f);
 const auto fuelCommands=TestFuelLink::commands.size();
 live=false;extraTap(100,430);assert(TestFuelLink::commands.size()==fuelCommands && extraText("Waiting for live Autosport"));
 live=true;sample.flags|=EngineRunning;extraTap(900,430);assert(TestFuelLink::commands.size()==fuelCommands && extraText("Stop the engine"));
 sample.flags&=~EngineRunning;assert(actions.size()==2);
 assert(obdEntries==0 && obdTicks==0 && obdScroll==0);
 for(const auto& button:buttons) assert(button.label.find("OBD DTC")==String::npos);
 // DIAL GAUGE keeps four visible slots per panel, with independent held-tile editing and persistence.
 TestPreferences::values.clear();sample={};sample.boot=55;live=true;UiTheme::setNight(false);
 set(sample,Speed,90);set(sample,Rpm,2100);set(sample,Coolant,88);set(sample,Atf,82);set(sample,BoostPsi,17);set(sample,StarterVoltage,14);set(sample,Selector,46);set(sample,EngineSeconds,7200);
 UiScreens custom(display,backlight,status);readings.clear();custom.begin();assert(readings.size()==4);
 auto customEvent=[&](int x,int y,bool down) {touch.sample(x,y,down);custom.handleTouch(touch);};
 auto customTap=[&](int x,int y) {display.texts.clear();readings.clear();customEvent(x,y,true);customEvent(x,y,false);custom.update();};
 auto customText=[&](const char* value) {return std::any_of(display.texts.begin(),display.texts.end(),[&](const std::string& text){return text.find(value)!=std::string::npos;});};
 auto holdCustom=[&](int x,int y) {
  display.texts.clear();readings.clear();customEvent(x,y,true);testNow+=799;customEvent(x,y,true);custom.update();assert(!customText("CHANGE GAUGE"));
  ++testNow;customEvent(x,y,true);custom.update();assert(customText("DIAL GAUGE - CHANGE GAUGE"));
  customEvent(x,y,false);custom.update();assert(!customText("LAST 10 MINUTES"));
 };
 auto chooseCustom=[&](Field field) {
  int index=0;while(DashboardMetrics::gaugeField(index)!=field) {++index;assert(index<DashboardMetrics::GaugeCount);}
  for(int page=0;page<index/9;++page) customTap(620,560);
  customTap(176+(index%3)*336,204+(index%9/3)*96);
 };
 holdCustom(100,120);chooseCustom(Speed);customTap(900,560);
 assert(readings.size()==4 && readings[0].title=="SPEED" && readings[0].dial);
 readings.clear();set(sample,Speed,250);custom.update();assert(readings.size()==1 && readings[0].full);
 readings.clear();set(sample,Speed,240);custom.update();assert(readings.size()==1 && !readings[0].full);
 readings.clear();set(sample,Speed,190);custom.update();assert(readings.size()==1 && readings[0].full);
 DashboardFeatures::Drive2Layout customSaved;assert(DashboardFeatures::Store::load(customSaved) && customSaved.fields[0]==Speed && !customSaved.cards);
 holdCustom(100,120);chooseCustom(Rpm);customTap(100,560); // Cancel discards the draft.
 assert(readings[0].title=="SPEED" && readings[0].dial);
 holdCustom(100,120);chooseCustom(Rpm);customTap(300,126);customTap(900,560);
 assert(readings[0].title=="RPM" && !readings[0].dial);
 holdCustom(100,120);chooseCustom(BoostPsi);customTap(900,560);
 assert(DashboardFeatures::Store::load(customSaved) && customSaved.fields[0]==BoostPsi && customSaved.fields[2]==Rpm && customSaved.cards==1);
 holdCustom(100,120);chooseCustom(Selector);customTap(100,126);assert(customText("numeric reading for a dial"));customTap(900,560);
 assert(readings[0].title=="RANGE SELECTOR" && readings[0].value=="D" && !readings[0].dial);
 holdCustom(100,400);chooseCustom(EngineSeconds);TestPreferences::fail=true;customTap(900,560);assert(customText("Could not save DIAL GAUGE"));
 TestPreferences::fail=false;customTap(900,560);assert(readings[2].dial && readings[2].value=="120.0");
 customTap(100,400);assert(customText("ENGINE RUNTIME - LAST 10 MINUTES") && customText("NOW  7200 s"));customTap(100,560);
 UiScreens restoredCustom(display,backlight,status);readings.clear();restoredCustom.begin();
 assert(readings.size()==4 && !readings[0].dial && readings[0].title=="RANGE SELECTOR" && readings[2].dial && readings[2].value=="120.0");
 live=false;readings.clear();restoredCustom.update();assert(readings.size()==4);for(const auto& reading:readings) assert(reading.value=="--");live=true;
 holdCustom(100,120);chooseCustom(Gear);set(sample,Selector,70);customTap(900,560);
 assert(!readings[0].dial && readings[0].title=="ENGAGED GEAR" && readings[0].value=="P");
 auto customSwipe=[&](bool forward) {
  buttons.clear();readings.clear();const int from=forward?850:170,to=forward?170:850;
  customEvent(from,490,true);customEvent(to,490,true);customEvent(to,490,false);custom.update();
  testNow+=UiConfig::SlideMs;custom.update();
 };
 assert(DashboardMetrics::tileCount(DashboardMetrics::Drive2Page)==8 && DashboardMetrics::panelCount(DashboardMetrics::Drive2Page,9)==2);
 customSwipe(true);assert(readings.size()==4 && display.slideTop==64 && display.slideHeight==452);
 assert(std::any_of(buttons.begin(),buttons.end(),[](const Button& button){return button.label=="DIAL GAUGE  2/2";}));
 for(const auto& reading:readings) assert(reading.bounds.w==488 && reading.bounds.h==210);
 const int lastPanelSlides=display.slideStarts;customSwipe(true);assert(readings.empty() && display.slideStarts==lastPanelSlides);
 assert(DashboardFeatures::Store::load(customSaved));const auto firstPanel=customSaved;
 customTap(100,120);assert(customText("COOLANT - LAST 10 MINUTES"));customTap(100,560);
 holdCustom(600,120);assert(customText("CHANGE GAUGE 6 (2/2)"));chooseCustom(Rail);customTap(300,126);set(sample,Rail,80);customTap(900,560);
 assert(readings.size()==4 && !readings[1].dial && readings[1].title=="ACTUAL RAIL");
 assert(DashboardFeatures::Store::load(customSaved) && customSaved.fields[5]==Rail && (customSaved.cards&0x20));
 for(int slot=0;slot<4;++slot) assert(customSaved.fields[slot]==firstPanel.fields[slot]);
 holdCustom(600,120);chooseCustom(Atf);customTap(900,560); // Swaps with panel one's ATF position.
 assert(DashboardFeatures::Store::load(customSaved) && customSaved.fields[1]==Rail && customSaved.fields[5]==Atf);
 customSwipe(false);assert(readings.size()==4 && readings[1].dial && readings[1].title=="ACTUAL RAIL");
 const int firstPanelSlides=display.slideStarts;customSwipe(false);assert(readings.empty() && display.slideStarts==firstPanelSlides);
 UiScreens twoPanelReload(display,backlight,status);readings.clear();twoPanelReload.begin();assert(readings.size()==4 && readings[1].title=="ACTUAL RAIL");
 auto reloadEvent=[&](int x,int y,bool down) {touch.sample(x,y,down);twoPanelReload.handleTouch(touch);};
 readings.clear();reloadEvent(850,490,true);reloadEvent(170,490,true);reloadEvent(170,490,false);twoPanelReload.update();testNow+=UiConfig::SlideMs;twoPanelReload.update();
 assert(readings.size()==4 && !readings[1].dial && readings[1].title=="TRANSMISSION");
 readings.clear();reloadEvent(850,570,true);reloadEvent(850,570,false);twoPanelReload.update();assert(readings.size()==9 && readings[0].title=="SPEED");
 readings.clear();reloadEvent(100,570,true);reloadEvent(100,570,false);twoPanelReload.update();assert(readings.size()==4 && readings[1].title=="ACTUAL RAIL");
 assert(actions.size()==2 && TestFuelLink::commands.size()==fuelCommands);
 puts("5B UI tests passed: existing grids/navigation/diagnostics, feature touch routes, tap graphs, held gauge picker, layout swapping/save/cancel/reload, warning banners/settings/save failure, night Auto/manual/link-loss and history/clear confirmation.");
}
