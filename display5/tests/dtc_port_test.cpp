#include <cassert>
#include <vector>
#include <algorithm>
#include "dtc_ui.h"
#include "display_link.h"
uint32_t testNow=0;
struct Request { int action,module; bool saved; };
std::vector<Request> requests;
DisplayControl::Response reply;
bool replyReady=false;
namespace DisplayLink {
String vinText() {return "MPBUMFF50GX123456";}
bool busy() { return false; }
bool request(DisplayControl::Action action,uint8_t module,bool saved) { requests.push_back({action,module,saved}); return true; }
bool result(DisplayControl::Response& out) { if(!replyReady) return false; out=reply; replyReady=false; return true; }
}
int main() {
 DisplayManager display; DtcGraphics graphics(display); Telemetry::Packet packet;
 auto scanCount=[] { return std::count_if(requests.begin(),requests.end(),[](auto r){return r.action==DisplayControl::StartScan;}); };
 DtcUi::enter(); DtcUi::tick(graphics,packet,true,true); assert(scanCount()==0);
 DtcUi::touch(20,70); DtcUi::tick(graphics,packet,true,true); assert(scanCount()==0);
 DtcUi::touch(20,210); assert(scanCount()==0);
 DtcUi::touch(20,70); DtcUi::enter(); DtcUi::touch(300,210); assert(scanCount()==0); // leaving cancels confirmation
 DtcUi::touch(20,70); DtcUi::touch(300,210); assert(scanCount()==1);
 DtcUi::touch(300,70); testNow=2000; DtcUi::tick(graphics,packet,true,true);
 assert(requests.back().action==DisplayControl::Query && requests.back().saved);
 reply.action=DisplayControl::Query; reply.available=1; reply.saved=1; reply.module=0; reply.phase=2;
 for(auto& m:reply.modules) m.state=2;
 replyReady=true; DtcUi::tick(graphics,packet,true,true);
 // Scrolling stages complete frames without clearing the visible diagnostic area.
 const int scrollFrames=display.frameEnds;
 DtcUi::scroll(76);display.texts.clear();DtcUi::tick(graphics,packet,true,false);
 assert(display.frameEnds==scrollFrames+1 && display.frameStarts==display.frameEnds);
 assert(display.frameTop==64 && display.frameHeight==440 && display.unbufferedDtcClears==0);
 assert(std::find(display.texts.begin(),display.texts.end(),"PCM")==display.texts.end());
 DtcUi::scroll(-76);display.texts.clear();DtcUi::tick(graphics,packet,true,false);
 assert(display.frameEnds==scrollFrames+2 && std::find(display.texts.begin(),display.texts.end(),"PCM")!=display.texts.end());
 DtcUi::tick(graphics,packet,true,false);assert(display.frameEnds==scrollFrames+2); // Idle results do not redraw.
 assert(scanCount()==1);
 // Allocation failure retains the existing view and controls through a direct-draw fallback.
 display.frameAvailable=false;DtcUi::tick(graphics,packet,true,true);
 assert(display.unbufferedDtcClears==1 && display.frameEnds==scrollFrames+2);
 display.frameAvailable=true;
 display.texts.clear(); DtcUi::tick(graphics,packet,false,true);
 assert(std::find(display.texts.begin(),display.texts.end(),"LINK LOST")!=display.texts.end());
 assert(std::find(display.texts.begin(),display.texts.end(),"No DTCs")!=display.texts.end());
 assert(scanCount()==1);
 // Additional runtime transport/cancellation errors must render safely on the Ford page.
 DtcUi::touch(300,70);testNow+=1000;DtcUi::tick(graphics,packet,true,true);
 reply.saved=0;reply.modules[0].state=5;reply.modules[0].error=6;replyReady=true;
 DtcUi::tick(graphics,packet,true,true);DtcUi::touch(20,110);
 const char* errorNames[]={"Transport timeout","Response too large","Cancelled"};
 for(int error=6;error<=8;++error) {
  reply.modules[0].error=error;replyReady=true;display.texts.clear();DtcUi::tick(graphics,packet,true,true);
  assert(std::any_of(display.texts.begin(),display.texts.end(),[&](const std::string& text){return text.find(errorNames[error-6])!=std::string::npos;}));
 }
 packet.flags=Telemetry::GenericObdMode;DtcUi::tick(graphics,packet,true,true);
 DtcUi::touch(20,70);DtcUi::touch(300,210);assert(scanCount()==1);
 display.texts.clear();DtcUi::enter();DtcUi::tick(graphics,packet,true,true);
 assert(std::find(display.texts.begin(),display.texts.end(),"READ VIN")!=display.texts.end());
 assert(std::find(display.texts.begin(),display.texts.end(),"LAST VIN: MPBUMFF50GX123456")!=display.texts.end());
 const auto previousVinReads=std::count_if(requests.begin(),requests.end(),[](const auto& r){return r.action==DisplayControl::StartVin;});
 DtcUi::enter();DtcUi::touch(420,260);
 assert(std::count_if(requests.begin(),requests.end(),[](const auto& r){return r.action==DisplayControl::StartVin;})==previousVinReads+1);
 assert(!display.frameInProgress && display.frameStarts==display.frameEnds+1);
 puts("5B DTC tests passed: view-only queries, confirmation, saved selection, retained results on link loss and extended error labels.");
}
