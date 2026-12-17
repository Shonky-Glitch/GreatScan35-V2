#include <cstdio>
#include <cstdlib>
#include <vector>
#include "ui/UiScreens.h"
#include "ui/DashboardMetrics.h"
#include "core/DisplayManager.h"
#include "core/BoardIo.h"
#include "core/TouchInput.h"
#include "core/BacklightManager.h"
#include "display_link.h"
#include "FuelLinkMock.h"
#include "dtc_ui.h"
#include "obd_ui.h"
#include "UiConfig.h"
#define CHECK(condition) do {if(!(condition)) {std::fprintf(stderr,"Failed at line %d: %s\n",__LINE__,#condition);std::exit(1);}} while(false)
struct SystemStatus {};
uint32_t testNow=0;
Telemetry::Packet sample;
namespace DisplayLink {
bool snapshot(Telemetry::Packet& out) {out=sample;return true;}
bool result(DisplayControl::Response& out) {return TestFuelLink::result(out);}
String message() {return "Waiting for Autosport...";}
String vinText() {return "MPBUMFF50GX123456";}
bool request(DisplayControl::Action,uint8_t,bool) {CHECK(false);return false;}
bool busy() {return TestFuelLink::pending;}
bool fuelCommand(DisplayControl::Action action,uint16_t amount) {return TestFuelLink::command(action,amount);}
}
namespace DtcUi {
void enter() {CHECK(false);} void touch(int,int) {CHECK(false);} void scroll(int) {CHECK(false);}
void tick(DtcGraphics&,const Telemetry::Packet&,bool,bool) {CHECK(false);}
}
namespace ObdUi {
void enter() {CHECK(false);} void touch(int,int) {CHECK(false);} void scroll(int) {CHECK(false);}
void tick(DtcGraphics&,const Telemetry::Packet&,bool,bool) {CHECK(false);}
}
using Image=std::vector<uint16_t>;
Image capture(TestPanel* panel) {
 Image image(BoardConfig::Width*BoardConfig::Height);
 for(int i=0;i<int(image.size());i+=10240)
  panel->callbacks.on_bounce_empty(panel,image.data()+i,i,std::min(10240,int(image.size())-i)*sizeof(uint16_t),panel->context);
 return image;
}
void save(const Image& image,const char* folder,int number) {
 char name[40];std::snprintf(name,sizeof(name),"/panel-%02d.ppm",number);
 auto* file=std::fopen((std::string(folder)+name).c_str(),"wb");CHECK(file);
 std::fprintf(file,"P6\n1024 600\n255\n");
 for(uint16_t c:image) {unsigned char rgb[]={uint8_t(((c>>11)&31)*255/31),uint8_t(((c>>5)&63)*255/63),uint8_t((c&31)*255/31)};std::fwrite(rgb,1,3,file);}
 std::fclose(file);
}
int main(int argc,char** argv) {
 using namespace Telemetry;
 for(int i=0;i<Count;++i) set(sample,Field(i),12.3f);
 set(sample,Speed,98.6f);set(sample,Rpm,2150);set(sample,BoostPsi,17.2f);
 set(sample,Gear,4);set(sample,CommandedGear,5);set(sample,Selector,46);set(sample,ShiftInput,458752);
 sample.flags=Can1Traffic;
 set(sample,EngineSeconds,98765);set(sample,Can2State,57);set(sample,Odometer,182567.3f);
 BoardIo io;DisplayManager display;CHECK(display.begin(io));auto* panel=testPanel;
 BacklightManager backlight;SystemStatus status;TouchInput touch;UiScreens ui(display,backlight,status);
 auto settle=[&]() {
  Image image;
  for(int i=0;i<8;++i) {
   ui.update();image=capture(panel);
   if(display.framePending()) CHECK(display.finishBufferedFrame());
   if(ui.refreshIntervalMs()==UiConfig::RefreshMs) return image;
  }
  CHECK(false);return image;
 };
 auto tap=[&](int x,int y) {
  touch.sample(x,y,true);ui.handleTouch(touch);touch.sample(x,y,false);ui.handleTouch(touch);
  return settle();
 };
 auto swipe=[&](bool forward) {
  const int from=forward?850:170,to=forward?170:850;
  touch.sample(from,260,true);ui.handleTouch(touch);touch.sample(to,260,true);ui.handleTouch(touch);
  touch.sample(to,260,false);ui.handleTouch(touch);ui.update();capture(panel);
  testNow+=UiConfig::SlideMs;return settle();
 };
 ui.begin();capture(panel);CHECK(display.finishBufferedFrame());
 tap(100,570); // Drive -> Link.
 std::vector<Image> panels{tap(100,570)}; // Link -> Reference.
 const int count=DashboardMetrics::panelCount(9,UiConfig::CardsPerPanel);
 CHECK(count==11);
 if(argc>1) save(panels[0],argv[1],1);
 for(int i=1;i<count;++i) {
  auto image=swipe(true);CHECK(image!=panels.back());
  for(int y=0;y<BoardConfig::Height;++y) if(y<64 || y>=516)
   for(int x=0;x<BoardConfig::Width;++x) CHECK(image[y*BoardConfig::Width+x]==panels[0][y*BoardConfig::Width+x]);
  if(argc>1) save(image,argv[1],i+1);
  panels.push_back(std::move(image));
 }
 CHECK(swipe(true)==panels.back());
 for(int i=count-2;i>=0;--i) CHECK(swipe(false)==panels[i]);
 CHECK(swipe(false)==panels.front());
 puts("Reference render tests passed: all eleven production-rendered panels, identical return images, fixed header/navigation, edge stops and no control requests.");
}
