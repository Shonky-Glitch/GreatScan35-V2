#include <cassert>
#include <vector>
#include <algorithm>
#include "obd_ui.h"
#include "display_link.h"
uint32_t testNow=0;
struct Request { int action,module; };
std::vector<Request> requests;
DisplayControl::Response reply;
bool replyReady=false,radioUp=true;
namespace DisplayLink {
String vinText() {return "MPBUMFF50GX123456";}
bool busy() { return false; }
bool request(DisplayControl::Action action,uint8_t module,bool) { if(!radioUp)return false;requests.push_back({action,module});return true; }
bool result(DisplayControl::Response& out) { if(!replyReady)return false;out=reply;replyReady=false;return true; }
String message() { return "Waiting for Autosport..."; }
}
int main() {
 DisplayManager display;DtcGraphics graphics(display);Telemetry::Packet packet;
 auto hasText=[&](const char* text) { return std::any_of(display.texts.begin(),display.texts.end(),[&](const std::string& value){return value.find(text)!=std::string::npos;}); };
 auto count=[&](int action) {return std::count_if(requests.begin(),requests.end(),[&](const Request& r){return r.action==action;});};
 auto tick=[&] {display.texts.clear();ObdUi::tick(graphics,packet,radioUp,true);};
 auto deliver=[&] {replyReady=true;tick();};
 ObdUi::enter();tick();
 assert(requests.back().action==DisplayControl::QueryObd && requests.back().module==0);
 assert(count(DisplayControl::StartObdScan)==0 && hasText("STORED"));
 ObdUi::touch(400,70);tick();assert(hasText("Select vehicle mode"));
 ObdUi::touch(200,255);assert(count(DisplayControl::SetVehicleMode)==0);
 ObdUi::touch(400,70);ObdUi::enter();ObdUi::touch(20,210);assert(count(DisplayControl::SetVehicleMode)==0);
 ObdUi::touch(400,70);ObdUi::touch(20,210);
 assert(count(DisplayControl::SetVehicleMode)==1 && requests.back().module==VehicleProfile::GenericObd);
 reply.action=DisplayControl::SetVehicleMode;reply.accepted=1;reply.current=VehicleProfile::GenericObd;
 snprintf(reply.message,sizeof(reply.message),"Generic OBD mode saved");deliver();
 packet.flags=Telemetry::GenericObdMode;tick();assert(hasText("GENERIC"));
 ObdUi::touch(20,70);tick();assert(hasText("Read OBD fault codes?"));
 ObdUi::touch(20,210);assert(count(DisplayControl::StartObdScan)==0);
 ObdUi::touch(20,70);ObdUi::enter();ObdUi::touch(300,210);assert(count(DisplayControl::StartObdScan)==0);
 ObdUi::touch(20,70);ObdUi::touch(300,210);assert(count(DisplayControl::StartObdScan)==1);
 reply.action=DisplayControl::StartObdScan;reply.accepted=0;snprintf(reply.message,sizeof(reply.message),"Busy or CAN1 unavailable");deliver();assert(hasText("Busy or CAN1 unavailable"));
 ObdUi::touch(270,70);tick();assert(requests.back().module==1 && hasText("PENDING"));
 reply={};reply.action=DisplayControl::QueryObd;reply.module=1;reply.available=1;reply.phase=2;
 for(auto& m:reply.modules)m.state=uint8_t(ObdDtc::State::NoResponse);
 reply.modules[0].state=uint8_t(ObdDtc::State::DtcsPresent);reply.modules[0].count=1;
 reply.modules[1].state=uint8_t(ObdDtc::State::NoDtcs);
 reply.modules[2].state=uint8_t(ObdDtc::State::Unsupported);
 reply.rawLength=4;reply.raw[0]=0x47;reply.raw[1]=1;reply.raw[2]=1;reply.raw[3]=0x33;
 deliver();assert(hasText("No response") && hasText("No DTCs") && hasText("Unsupported"));
 const int scrollFrames=display.frameEnds;
 ObdUi::scroll(76);tick();assert(!hasText("ECU 1") && hasText("ECU 3"));
 assert(display.frameEnds==scrollFrames+1 && display.frameStarts==display.frameEnds && display.unbufferedDtcClears==0);
 assert(display.frameTop==64 && display.frameHeight==440);
 ObdUi::scroll(-76);tick();assert(hasText("ECU 1") && display.frameEnds==scrollFrames+2);
 ObdUi::touch(20,110);deliver();assert(hasText("P0133") && hasText("Slow Response") && !hasText("U0253") && hasText("ECU 1"));
 ObdUi::touch(270,70);tick();assert(hasText("raw reply (hex)") && hasText("47 01 01 33"));
 ObdUi::touch(400,70);tick();assert(hasText("held in RAM") && hasText("dtc log"));
 ObdUi::touch(20,70);tick();ObdUi::scroll(1000);tick();
 ObdUi::touch(20,210);tick();assert(requests.back().module==22);
 reply.module=22;reply.modules[7].state=uint8_t(ObdDtc::State::DtcsPresent);reply.modules[7].count=1;
 reply.raw[2]=0xC2;reply.raw[3]=0x53;deliver();assert(hasText("U0253") && !hasText("P0133"));
 ObdUi::touch(20,70);ObdUi::touch(270,70);tick();assert(requests.back().module==23 && hasText("PERMANENT"));
 reply.module=23;reply.modules[7].state=uint8_t(ObdDtc::State::Unsupported);reply.modules[7].nrc=0x11;reply.modules[7].count=0;
 reply.rawLength=3;reply.raw[0]=0x7F;reply.raw[1]=0x0A;reply.raw[2]=0x11;deliver();
 ObdUi::scroll(1000);tick();ObdUi::touch(20,210);deliver();assert(hasText("Unsupported") && hasText("serviceNotSupported") && hasText("No valid code list"));
 radioUp=false;tick();assert(hasText("LINK LOST") && hasText("Unsupported"));
 ObdUi::touch(20,70);ObdUi::touch(20,70);ObdUi::touch(300,210);assert(count(DisplayControl::StartObdScan)==1);
 radioUp=true;ObdUi::touch(200,70);assert(count(DisplayControl::CancelScan)==1);
 reply={};reply.action=DisplayControl::CancelScan;reply.accepted=1;snprintf(reply.message,sizeof(reply.message),"Scans stopped");deliver();assert(hasText("Scans stopped"));
 assert(count(DisplayControl::StartScan)==0 && count(DisplayControl::ResetTrip)==0);
 ObdUi::touch(400,70);ObdUi::touch(300,210);
 assert(count(DisplayControl::SetVehicleMode)==2 && requests.back().module==VehicleProfile::Ranger);
 display.texts.clear();ObdUi::enter();ObdUi::tick(graphics,packet,true,true);
 assert(std::find(display.texts.begin(),display.texts.end(),"READ VIN")!=display.texts.end());
 assert(std::find(display.texts.begin(),display.texts.end(),"LAST VIN: MPBUMFF50GX123456")!=display.texts.end());
 const auto previousVinReads=std::count_if(requests.begin(),requests.end(),[](const auto& r){return r.action==DisplayControl::StartVin;});
 ObdUi::enter();ObdUi::touch(420,260);
 assert(std::count_if(requests.begin(),requests.end(),[](const auto& r){return r.action==DisplayControl::StartVin;})==previousVinReads+1);
 assert(!display.frameInProgress && display.frameStarts==display.frameEnds && display.unbufferedDtcClears==0);
 puts("5B OBD tests passed: mode select/cancel, descriptions, confirmed reads, category/ECU isolation, raw/context, unsupported, link loss and stop.");
}
