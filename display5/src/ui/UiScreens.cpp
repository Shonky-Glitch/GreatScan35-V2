#include "ui/UiScreens.h"
#include "ui/UiWidgets.h"
#include "ui/UiTheme.h"
#include "ui/DashboardMetrics.h"
#include "core/DisplayManager.h"
#include "core/TouchInput.h"
#include "core/BacklightManager.h"
#include "core/SlideTransition.h"
#include "display_link.h"
#include "dtc_ui.h"
#include "UiConfig.h"
#include <cmath>
#include <algorithm>
namespace {
using namespace Telemetry;
class GaugeFrame {
    DisplayManager& display_;
    bool buffered_=false;
public:
    explicit GaugeFrame(DisplayManager& display):display_(display) {}
    void begin() {if(!buffered_) buffered_=display_.beginBufferedUpdate();}
    ~GaugeFrame() {if(buffered_) display_.endBufferedUpdate();}
};
uint16_t readingColor(Field field,float value,const DashboardFeatures::Settings& settings) {
    using namespace UiTheme::Readings;
    auto enabled=[&](DashboardFeatures::Warning warning) {return settings.warnings&(1u<<warning);};
    if(field==Atf && enabled(DashboardFeatures::HotTransmission)) { if(value>=settings.limits[DashboardFeatures::HotTransmission]) return 0xF800; if(value>=settings.limits[DashboardFeatures::HotTransmission]-10) return Pressure; }
    if(((field==Coolant || field==PcmCoolant) && enabled(DashboardFeatures::HotCoolant) && value>=settings.limits[DashboardFeatures::HotCoolant]) ||
       (field==FuelRemaining && enabled(DashboardFeatures::LowFuel) && value<settings.limits[DashboardFeatures::LowFuel]) ||
       (field==StarterVoltage && enabled(DashboardFeatures::LowStarter) && value<settings.limits[DashboardFeatures::LowStarter]) ||
       ((field==TripRange || field==TripBRange || field==DriveRange) && value<80)) return 0xF800;
    switch(field) {
        case Coolant: case PcmCoolant: case Atf: case Intake: case PcmIntake: case ChargeAir:
        case EgtPre: case EgtPost: case StarterTemp: case OutsideAir: case Ambient:
        case PcmAmbient: case FuelTemp: case DrivePeakPre: case DrivePeakPost: case DrivePeakCoolant:
        case TripPeakPre: case TripPeakPost: case TripPeakCoolant: case TripBPeakPre: case TripBPeakPost: case TripBPeakCoolant: return Temperature;
        case FuelRemaining: case FuelLevel: case FuelRate: case PcmFuelRate: case Dpf: case StarterSoc:
        case DriveFuel: case TripFuel: case TripBFuel: case Egr: case EgrError: return Fuel;
        case StarterVoltage: case StarterCurrent: case ModuleVoltage:
        case TcmVoltage: case AtfSensorVoltage: return Electrical;
        case BoostPsi: case Map: case Baro: case Rail: case DesiredRail: case DrivePeakBoost: case TripPeakBoost:
        case TripBPeakBoost: case DrivePeakRail: case TripPeakRail: case TripBPeakRail: return Pressure;
        case Rpm: case PcmRpm: case TcmRpm: case Odometer: case EngineSeconds: return Trip;
        default: return ((field>=DriveDistance && field<=TripSpeed) || (field>=TripBDistance && field<=TripBMovingSeconds))?Trip:Motion;
    }
}
}
int UiScreens::footerHeight() const { return nav_.selected()==1?UiConfig::FooterHeight:UiConfig::InfoFooterHeight; }
int UiScreens::footerTop() const { return display_.height()-UiConfig::NavHeight-footerHeight(); }
int UiScreens::panelCapacity() const {return DashboardMetrics::panelCapacity(nav_.selected(),UiConfig::CardsPerPanel);}
bool UiScreens::hasMoreReadings() const { return DashboardMetrics::tileCount(nav_.selected())>panelCapacity(); }
bool UiScreens::hasFooter() const { return (hasMoreReadings() && nav_.selected()!=DashboardMetrics::Drive2Page) || nav_.selected()==11; }
int UiScreens::contentBottom() const {return hasFooter()?footerTop():display_.height()-UiConfig::NavHeight;}
Bounds UiScreens::gaugeBounds(int slot) const {
    const bool four=nav_.selected()==3 || nav_.selected()==DashboardMetrics::Drive2Page;
    const int columns=four?2:UiConfig::GridColumns;
    const int rows=four?2:UiConfig::GridRows;
    const int width=(display_.width()-(columns+1)*UiConfig::Spacing)/columns;
    const int top=UiConfig::HeaderHeight+UiConfig::Spacing;
    const int bottom=contentBottom();
    const int rowHeight=(bottom-top)/rows;
    return {int16_t(UiConfig::Spacing+(slot%columns)*(width+UiConfig::Spacing)),
            int16_t(top+(slot/columns)*rowHeight),int16_t(width),int16_t(rowHeight-UiConfig::Spacing)};
}
Bounds UiScreens::tripSwitchBounds() const {
    return {int16_t(display_.width()-UiConfig::Spacing-UiConfig::FooterButtonWidth),int16_t(footerTop()+4),UiConfig::FooterButtonWidth,UiConfig::ButtonHeight};
}
void UiScreens::begin() {
    const bool storageReady=DashboardFeatures::Store::load(settings_,dpfHistory_.records);
    DashboardFeatures::Store::load(dialSettings_);
    DashboardFeatures::Store::load(drive2Layout_);
    DashboardFeatures::Store::load(warningHistory_.records);
    if(dpfHistory_.recover()) DashboardFeatures::Store::save(dpfHistory_.records);
    const bool graphReady=trends_.begin();
#ifdef ARDUINO
    Serial.printf("[DISPLAY] dashboard tools: storage=%s trends=%s history=%u night=%u\n",storageReady?"READY":"UNAVAILABLE",graphReady?"READY":"UNAVAILABLE",unsigned(dpfHistory_.records.count),unsigned(settings_.night));
    const auto engineDial=DriveDials::at(0,settings_,dialSettings_);
    Serial.printf("[DISPLAY] engine temperature: orange=%.0f C red=%.0f C startup_page=%d\n",engineDial.orange,engineDial.red,nav_.selected());
    Serial.printf("[DISPLAY] DIAL GAUGE layout: fields=%u,%u,%u,%u,%u,%u,%u,%u cards=%u panels=2\n",unsigned(drive2Layout_.fields[0]),unsigned(drive2Layout_.fields[1]),unsigned(drive2Layout_.fields[2]),unsigned(drive2Layout_.fields[3]),unsigned(drive2Layout_.fields[4]),unsigned(drive2Layout_.fields[5]),unsigned(drive2Layout_.fields[6]),unsigned(drive2Layout_.fields[7]),unsigned(drive2Layout_.cards));
#endif
    (void)storageReady;(void)graphReady;update();
}
uint32_t UiScreens::refreshIntervalMs() const { return (sliding_ || display_.framePending())?UiConfig::AnimationFrameMs:UiConfig::RefreshMs; }
void UiScreens::setRotation(uint8_t rotation) {
    display_.endBufferedSlide();sliding_=slidePending_=false;
    display_.setRotation(rotation&3);display_.resetClip();pageDirty_=true;
}
void UiScreens::tap(int x,int y) {
    if(!resetModal_ && Bounds{420,4,100,40}.contains(x,y)) {openFeature(View::Menu);return;}
    if(view_!=View::Dashboard) {featureTap(x,y);return;}
    if(resetModal_) {
        if(y>=320 && y<=380 && x<display_.width()/2) { resetModal_=false; pageDirty_=true; }
        return;
    }
    const int page=nav_.pageAt(display_,x,y);
    if(page>=0) {
        if(page==1 && nav_.selected()==1 && x>=display_.width()/3 && x<2*display_.width()/3) {
            resetModal_=true;resetSent_=false;pageDirty_=true;return;
        }
        if(page==1) tripB_=false;
        if(nav_.selectAt(display_,x,y)) {
            readingPanel_=0; resetSent_=false; nav_.setTripB(tripB_); pageDirty_=true;
            if(page==7) DtcUi::enter();
        }
        return;
    }
    if(nav_.selected()==7 && x>=32 && x<992 && y>=64 && y<504) {
        const int tx=DtcGraphics::logicalX(x),ty=DtcGraphics::logicalY(y);
        DtcUi::touch(tx,ty);
        return;
    }
    const auto switchButton=tripSwitchBounds();
    if(nav_.selected()==1 && x>=switchButton.x && x<switchButton.x+switchButton.w &&
       y>=switchButton.y && y<switchButton.y+switchButton.h) {
        tripB_=!tripB_;readingPanel_=0;resetSent_=false;nav_.setTripB(tripB_);pageDirty_=true;
        return;
    }
    const int slot=gaugeAt(x,y);
    if(slot>=0) {
        const auto tile=tileAt(readingPanel_*panelCapacity()+slot);
        if(tile.kind==DashboardMetrics::TileKind::Metric && DashboardFeatures::graphable(tile.field)) {graphField_=tile.field;openFeature(View::Graph);}
    }
}
void UiScreens::handleTouch(const TouchInput& touch) {
    if(sliding_ || slidePending_) { moved_=holdDone_=true; return; }
    if(touch.justPressed()) {
        startX_=lastX_=touch.x(); startY_=lastY_=touch.y(); pressedMs_=millis(); moved_=false; holdDone_=false;
        dtcScrolling_=verticalGesture_=false;
    }
    if(touch.isPressed()) {
        const int dx=abs(touch.x()-startX_),dy=abs(touch.y()-startY_);
        if(!moved_ && (dx>20 || dy>20)) {
            moved_=true;
            dtcScrolling_=view_==View::Dashboard && !resetModal_ && nav_.selected()==7 && startY_>=148 && startY_<442 && dy>dx;
        }
        if(dy>20 && 2*dy>3*dx) verticalGesture_=true;
        // Decide direction after a useful horizontal movement, rather than rejecting
        // a swipe because its first few touch samples were slightly diagonal.
        if(view_==View::Dashboard && !resetModal_ && !verticalGesture_ && !holdDone_ && hasMoreReadings() &&
           startX_>=UiConfig::Spacing && startX_<display_.width()-UiConfig::Spacing &&
           startY_>=UiConfig::HeaderHeight+UiConfig::Spacing && startY_<contentBottom() &&
           touch.y()>=UiConfig::HeaderHeight+UiConfig::Spacing && touch.y()<contentBottom() &&
           dx>=UiConfig::SwipeDistance && 2*dx>3*dy) {
            const bool forward=touch.x()<startX_;
            const int next=int(readingPanel_)+(forward?1:-1);
            if(next>=0 && next<DashboardMetrics::panelCount(nav_.selected(),UiConfig::CardsPerPanel)) {
                readingPanel_=next;slideForward_=forward;slidePending_=true;holdDone_=true;
            }
        }
        if(dtcScrolling_) {
            DtcUi::scroll((lastY_-touch.y())/2);
        }
        if(view_==View::Dashboard && (nav_.selected()==0 || nav_.selected()==DashboardMetrics::Drive2Page) && !resetModal_ && !moved_ && !holdDone_ && uint32_t(millis()-pressedMs_)>=800) {
            const int slot=gaugeAt(startX_,startY_);
            if(slot>=0) {
                holdDone_=true;editSlot_=readingPanel_*panelCapacity()+slot;pickerPage_=0;
                if(nav_.selected()==DashboardMetrics::Drive2Page) {draftDrive2Layout_=drive2Layout_;openFeature(View::Drive2Picker);}
                else {draft_=settings_;openFeature(View::Picker);}
            }
        }
        if(resetModal_ && !moved_ && !holdDone_ && startX_>=display_.width()/2+16 && startX_<display_.width()-32 && startY_>=320 && startY_<380 &&
           touch.x()>=display_.width()/2+16 && touch.x()<display_.width()-32 && touch.y()>=320 && touch.y()<380 && uint32_t(millis()-pressedMs_)>=2000) {
            holdDone_=true;
            resetSent_=DisplayLink::request(tripB_?DisplayControl::ResetTripB:DisplayControl::ResetTrip);
            resetModal_=false; pageDirty_=true;
        }
        lastX_=touch.x(); lastY_=touch.y();
    }
    if(touch.justReleased()) {
        if(!moved_ && !holdDone_) tap(startX_,startY_);
        dtcScrolling_=verticalGesture_=false;
    }
}
void UiScreens::drawPage() {
    display_.resetClip(); display_.clear(UiTheme::Dark.background);
    if(view_==View::Dashboard) {nav_.setReadingPanel(readingPanel_);nav_.draw(display_);}
    for(auto& value:previous_) value="";
    oldFooter_=""; oldStatus_="";
    pageDirty_=false; valueDirty_=true;
    if(view_==View::Dashboard && resetModal_) {
        display_.drawText(tripB_?"Reset Trip B?":"Reset Trip A?",32,130,UiTheme::Dark.primaryText,4);
        display_.drawText("Clears this trip's totals and peaks.",32,210,UiTheme::Dark.secondaryText,3);
        display_.drawText("The other trip is kept.",32,254,UiTheme::Dark.secondaryText,3);
        UiWidgets::drawButton(display_,"CANCEL",{32,320,int16_t(display_.width()/2-48),60});
        UiWidgets::drawButton(display_,"HOLD 2s TO RESET",{int16_t(display_.width()/2+16),320,int16_t(display_.width()/2-48),60},false,true);
    }
}
void UiScreens::drawFooter(const Packet& packet,bool live,bool force) {
    using namespace DashboardMetrics;
    String footer;
    const int page=nav_.selected();
    if(!live) footer="Waiting for Autosport telemetry...";
    else if(page==1) {
        if(resetSent_) footer=DisplayLink::message();
        else if(has(packet,InstantEconomy)) footer="NOW "+number(packet,InstantEconomy,live,1)+" L/100 km";
        else footer="NOW "+number(packet,FuelRate,live,2)+" L/h";
    } else if(page==11) {
        const int flags=has(packet,Can2State)?int(packet.values[Can2State]):0;
        footer="CAN1 "+String(packet.flags&Can1Traffic?"LIVE":"IDLE")+"   GWM "+String(flags&8?"FOUND":"--")+"   IPC "+String(flags&16?"FOUND":"--");
    } else if(page==9) {
        const int panels=panelCount(page,UiConfig::CardsPerPanel);
        footer="Readings "+String(int(readingPanel_)+1)+"/"+String(panels)+"   |   ";
        footer+=readingPanel_==0?"Swipe left for more":int(readingPanel_)+1==panels?"Swipe right for previous":"Swipe left/right";
    } else footer=readingPanel_>0?"Swipe right to return":"Swipe left for more readings";
    if(page==1) footer+=readingPanel_>0?"   |   Swipe right to return":"   |   Swipe left for more";
    if(!force && footer==oldFooter_) return;
    display_.fillRect(0,footerTop(),display_.width(),footerHeight(),UiTheme::Dark.background);
    const int textRight=page==1?tripSwitchBounds().x-UiConfig::Spacing:display_.width()-UiConfig::Spacing;
    UiWidgets::drawFittedText(display_,footer.c_str(),{UiConfig::Spacing,int16_t(footerTop()),int16_t(textRight-UiConfig::Spacing),int16_t(footerHeight())},UiTheme::Dark.secondaryText);
    if(page==1) UiWidgets::drawButton(display_,tripB_?"SHOW TRIP A":"SHOW TRIP B",tripSwitchBounds());
    oldFooter_=footer;
}
void UiScreens::updateDpfTrend(const Packet& packet,bool live) {
    if(dpfHistory_.update(packet,live,millis(),UiConfig::DpfFallingHoldMs) && !DashboardFeatures::Store::save(dpfHistory_.records)) notice_="History could not be saved";
    dpfFalling_=dpfHistory_.falling();
}
void UiScreens::drawGauges(const Packet& packet,bool live,bool force) {
    const int page=nav_.selected();
    const int first=readingPanel_*panelCapacity();
    const int count=std::min(panelCapacity(),DashboardMetrics::tileCount(page)-first);
    for(int i=0;i<count;++i) {
        const auto tile=tileAt(first+i);
        if(page==DashboardMetrics::Drive2Page) {
            const auto dial=DriveDials::forField(tile.field,settings_,dialSettings_,packet.values[tile.field]);
            const bool card=drive2Layout_.cards&(1u<<(first+i));
            const bool available=(DashboardFeatures::metricValid(packet,dial.field,live) || (card && tile.field==Gear && live && has(packet,Selector))) && !(packet.flags&GenericObdMode);
            const float plottedValue=packet.values[dial.field]*dial.valueScale;
            const String value=card?DashboardMetrics::formatted(packet,tile,available):available?String(plottedValue,unsigned(dial.decimals)):String("--");
            const uint16_t colour=value=="--"?UiTheme::Dark.secondaryText:UiTheme::reading(card?readingColor(tile.field,packet.values[tile.field],settings_):DriveDials::color(DriveDials::band(dial,plottedValue)));
            const bool scaleChanged=previousDialLow_[i]!=dial.low || previousDialHigh_[i]!=dial.high;
            if(force || value!=previous_[i] || colour!=previousColors_[i] || (!card && scaleChanged)) {
                if(card) UiWidgets::drawValueCard(display_,tile.label,value.c_str(),tile.unit,gaugeBounds(i),colour,force);
                else UiWidgets::drawDialCard(display_,dial,plottedValue,available,gaugeBounds(i),force || scaleChanged || (previous_[i]=="--")!=!available);
                previous_[i]=value;previousColors_[i]=colour;
                previousDialLow_[i]=dial.low;previousDialHigh_[i]=dial.high;
            }
            continue;
        }
        String value;uint16_t colour;
        if(tile.kind==DashboardMetrics::TileKind::Vin) {
            value=live?DisplayLink::vinText():String("--");
            colour=value=="--"?UiTheme::Dark.secondaryText:UiTheme::Readings::Motion;
        } else {
            const bool numeric=(page==2 || page==3) && tile.field!=CommandedGear;
            value=page==0 && tile.field==Gear?DashboardMetrics::driveGear(packet,live):
                numeric?DashboardMetrics::number(packet,tile.field,live,tile.decimals):DashboardMetrics::formatted(packet,tile,live);
            const bool sportGear=page==0 && tile.field==Gear && DashboardMetrics::sportMode(packet);
            const bool redReading=sportGear || (tile.field==Dpf && dpfFalling_);
            colour=value=="--"?UiTheme::Dark.secondaryText:UiTheme::reading(redReading?0xF800:readingColor(tile.field,packet.values[tile.field],settings_));
        }
        if(force || value!=previous_[i] || colour!=previousColors_[i]) {
            UiWidgets::drawValueCard(display_,tile.label,value.c_str(),tile.unit,gaugeBounds(i),colour,force);
            previous_[i]=value;previousColors_[i]=colour;
        }
    }
}
void UiScreens::update() {
    // Touch/radio polling continues while the LCD presents a completed frame.
    // Keep both images frozen until the frame-boundary swap is acknowledged.
    if(!display_.finishBufferedFrame()) return;
    Packet packet; const bool live=DisplayLink::snapshot(packet);
    updateDpfTrend(packet,live);updateWarnings(packet,live);trends_.record(packet,live,millis());
    handleControlResult();
    if(fuelWaiting_ && !DisplayLink::busy()) {
        fuelWaiting_=false;openFeature(View::Fuel);fuelKnown_=false;notice_=DisplayLink::message();
    }
    if(live && packet.boot!=fuelBoot_) {fuelKnown_=false;fuelBoot_=packet.boot;lastFuelQueryMs_=0;}
    if(view_==View::Fuel && live && !DisplayLink::busy() && (!fuelKnown_ || uint32_t(millis()-lastFuelQueryMs_)>=2000)) {
        DisplayLink::fuelCommand(DisplayControl::QueryFuel);lastFuelQueryMs_=millis();
    }
    const bool night=settings_.night==DashboardFeatures::NightMode::Night ||
        (settings_.night==DashboardFeatures::NightMode::Auto && ((!live || !has(packet,Dimmer))?UiTheme::isNight():bool(packet.flags&Dimmed)));
    if(!sliding_ && !slidePending_ && UiTheme::setNight(night)) pageDirty_=true;
    GaugeFrame frame(display_);
    const int selected=nav_.selected();
    if(!sliding_ && !slidePending_ && (view_!=View::Dashboard || selected!=7)) frame.begin();
    const bool force=pageDirty_;
    if(pageDirty_) drawPage();
    if(!sliding_ && !slidePending_) drawHeader(packet,live,valueDirty_);
    if(view_!=View::Dashboard) {
        if(valueDirty_ || ((view_==View::History || view_==View::Graph || view_==View::WarningLog || view_==View::Fuel || view_==View::FuelConfirm) && uint32_t(millis()-featureDrawMs_)>=2000)) drawFeature(packet,live);
        valueDirty_=false;return;
    }
    if(resetModal_) { valueDirty_=false; return; }
    if(slidePending_) {
        slidePending_=false;
        if(selected==DashboardMetrics::Drive2Page) {nav_.setReadingPanel(readingPanel_);nav_.draw(display_);}
        const int top=UiConfig::HeaderHeight+UiConfig::Spacing,height=contentBottom()-top;
        const bool buffered=display_.beginBufferedSlide(top,height);
        display_.setClip(0,top,display_.width(),height);
        display_.fillRect(0,top,display_.width(),height,UiTheme::Dark.background);
        if(buffered) {
            drawGauges(packet,live,true);display_.endBufferedSlide();
            sliding_=true;slideStartedMs_=millis();lastSlideOffset_=-1;
        } else valueDirty_=true;
        display_.resetClip();oldFooter_="";
    }
    if(sliding_) {
        const uint32_t elapsed=uint32_t(millis()-slideStartedMs_);
        const int offset=SlideTransition::easedOffset(elapsed,UiConfig::SlideMs,display_.width());
        if(offset!=lastSlideOffset_) {display_.drawSlide(offset,slideForward_);lastSlideOffset_=offset;}
        if(elapsed<UiConfig::SlideMs) return;
        if(!display_.finishSlide()) return; // LCD acknowledges the final frame and backing-buffer swap.
        // The incoming panel has already been drawn. Repaint only readings that
        // actually changed while it was sliding, so settling cannot stall touch.
        sliding_=false;valueDirty_=false;
        frame.begin();
    }
    const int page=nav_.selected();
    if(page==7) {
        DtcGraphics graphics(display_);
        DtcUi::tick(graphics,packet,live,force);
        valueDirty_=false; return;
    }
    drawGauges(packet,live,valueDirty_);
    if(hasFooter()) drawFooter(packet,live,valueDirty_);
    valueDirty_=false;
}
void UiScreens::updateWarnings(const Telemetry::Packet& packet,bool live) {
    warnings_.update(packet,live,settings_,millis());
    const bool raised=warningHistory_.observe(packet,live,warnings_.mask(),settings_,millis());
    if(raised) {warningSavePending_=true;if(view_==View::WarningLog) valueDirty_=true;}
    if(warningSavePending_ && (raised || uint32_t(millis()-lastWarningSaveMs_)>=5000)) {
        lastWarningSaveMs_=millis();
        if(DashboardFeatures::Store::save(warningHistory_.records)) warningSavePending_=false;
    }
}
void UiScreens::handleControlResult() {
    if(view_!=View::Fuel && view_!=View::FuelConfirm && (view_!=View::Dashboard || nav_.selected()==7)) return;
    DisplayControl::Response response;if(!DisplayLink::result(response)) return;
    if(response.action==DisplayControl::ResetTrip || response.action==DisplayControl::ResetTripB) {resetSent_=true;oldFooter_="";}
    if(DisplayControl::fuelAction(response.action)) {
        fuelWaiting_=false;
        FuelCalibration::State state;
        if(DisplayControl::fuelState(response,state)) {fuelState_=state;fuelKnown_=true;fuelBoot_=response.boot;}
        if(response.action!=DisplayControl::QueryFuel) {
            if(view_==View::FuelConfirm) openFeature(View::Fuel);
            notice_=response.message;
        }
        if(view_==View::Fuel || view_==View::FuelConfirm) valueDirty_=true;
    }
}
