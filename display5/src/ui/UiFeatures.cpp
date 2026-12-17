#include "ui/UiScreens.h"
#include "ui/UiWidgets.h"
#include "ui/UiTheme.h"
#include "core/DisplayManager.h"
#include "UiConfig.h"
#include "display_link.h"
#include <algorithm>
#include <cmath>
namespace {
using namespace Telemetry;
using namespace DashboardFeatures;
DashboardMetrics::Tile fieldTile(Field field) {
    return DashboardMetrics::metricTile(field);
}
Bounds choiceBounds(int i) {return {int16_t(16+(i%3)*336),int16_t(112+(i/3)*112),320,96};}
Bounds dialChoiceBounds(int i) {return {int16_t(16+(i%3)*336),int16_t(164+(i/3)*96),320,80};}
const Bounds Back{16,536,220,48},Save{788,536,220,48};
String duration(uint32_t ms) {char text[24];const auto seconds=ms/1000;snprintf(text,sizeof(text),"%lu:%02lu",(unsigned long)(seconds/60),(unsigned long)(seconds%60));return text;}
}
DashboardMetrics::Tile UiScreens::tileAt(int index) const {
    if(nav_.selected()==DashboardMetrics::Drive2Page) return fieldTile(Field(drive2Layout_.fields[index]));
    return nav_.selected()==0?fieldTile(Field(settings_.drive[index])):DashboardMetrics::tileAt(nav_.selected(),tripB_,index);
}
int UiScreens::gaugeAt(int x,int y) const {
    if(nav_.selected()==7) return -1;
    const int count=std::min(panelCapacity(),DashboardMetrics::tileCount(nav_.selected())-int(readingPanel_)*panelCapacity());
    for(int i=0;i<count;++i) if(gaugeBounds(i).contains(x,y)) return i;
    return -1;
}
void UiScreens::openFeature(View view) {
    const auto previous=view_;
    view_=view;pageDirty_=true;notice_="";
    if(view==View::History) {historyPage_=0;historyClearConfirm_=false;}
    if(view==View::WarningLog) {historyPage_=0;warningClearConfirm_=false;}
    if(view==View::Drive2Settings) draftDials_=dialSettings_;
    if(view==View::Fuel && previous!=View::FuelConfirm) {fuelKnown_=false;lastFuelQueryMs_=0;}
}
void UiScreens::saveSettings() {
    if(!Store::save(draft_)) {notice_="Could not save settings. Try again.";pageDirty_=true;return;}
    bool changed=settings_.warnings!=draft_.warnings;
    for(int i=0;i<WarningCount;++i) changed=changed || settings_.limits[i]!=draft_.limits[i];
    settings_=draft_;if(changed) warnings_.reset();openFeature(View::Dashboard);
}
void UiScreens::featureTap(int x,int y) {
    if(Back.contains(x,y)) {
        if(view_==View::Menu || view_==View::Graph || view_==View::Drive2Picker) openFeature(View::Dashboard);
        else if(view_==View::Picker) openFeature(View::Layout);
        else if(view_==View::FuelConfirm) {if(!fuelWaiting_) openFeature(View::Fuel);}
        else openFeature(View::Menu);
        return;
    }
    if(view_==View::Menu) {
        const View views[]={View::History,View::Warnings,View::Layout,View::Night};
        for(int i=0;i<4;++i) if(Bounds{int16_t(32+(i%2)*496),int16_t(132+(i/2)*140),464,104}.contains(x,y)) {
            draft_=settings_;openFeature(views[i]);return;
        }
        const View extras[]={View::WarningLog,View::Drive2Settings,View::Fuel};
        for(int i=0;i<3;++i) if(Bounds{int16_t(32+i*328),412,304,80}.contains(x,y)) {openFeature(extras[i]);return;}
    } else if(view_==View::Warnings) {
        if(Save.contains(x,y)) {saveSettings();return;}
        int row=0;
        for(const auto i:ActiveWarnings) {
            const int top=112+row++*68;
            if(Bounds{32,int16_t(top),80,48}.contains(x,y)) draft_.warnings^=1u<<i;
            if(Bounds{720,int16_t(top),112,48}.contains(x,y)) draft_.limits[i]=std::max(LimitMin[i],draft_.limits[i]-LimitStep[i]);
            if(Bounds{864,int16_t(top),112,48}.contains(x,y)) draft_.limits[i]=std::min(LimitMax[i],draft_.limits[i]+LimitStep[i]);
        }
        pageDirty_=true;
    } else if(view_==View::Layout) {
        if(Save.contains(x,y)) {saveSettings();return;}
        for(int i=0;i<9;++i) if(choiceBounds(i).contains(x,y)) {editSlot_=i;pickerPage_=0;openFeature(View::Picker);return;}
    } else if(view_==View::Picker) {
        if(Bounds{260,536,220,48}.contains(x,y) && pickerPage_>0) {--pickerPage_;pageDirty_=true;return;}
        if(Save.contains(x,y) && (pickerPage_+1)*9<DashboardMetrics::GaugeCount) {++pickerPage_;pageDirty_=true;return;}
        for(int i=0;i<9 && pickerPage_*9+i<DashboardMetrics::GaugeCount;++i) if(choiceBounds(i).contains(x,y)) {
            const auto field=uint8_t(DashboardMetrics::gaugeField(pickerPage_*9+i));
            for(int slot=0;slot<9;++slot) if(slot!=editSlot_ && draft_.drive[slot]==field) draft_.drive[slot]=draft_.drive[editSlot_];
            draft_.drive[editSlot_]=field;openFeature(View::Layout);return;
        }
    } else if(view_==View::Drive2Picker) {
        if(Save.contains(x,y)) {
            if(Store::save(draftDrive2Layout_)) {drive2Layout_=draftDrive2Layout_;openFeature(View::Dashboard);}
            else {notice_="Could not save DIAL GAUGE layout. Try again.";pageDirty_=true;}
            return;
        }
        if(Bounds{32,104,180,44}.contains(x,y)) {
            if(graphable(Field(draftDrive2Layout_.fields[editSlot_]))) {draftDrive2Layout_.cards&=~(1u<<editSlot_);notice_="";}
            else notice_="This status reading uses a digital card. Choose a numeric reading for a dial.";
        }
        if(Bounds{224,104,180,44}.contains(x,y)) {draftDrive2Layout_.cards|=1u<<editSlot_;notice_="";}
        if(Bounds{260,536,220,48}.contains(x,y) && pickerPage_>0) --pickerPage_;
        if(Bounds{524,536,220,48}.contains(x,y) && (pickerPage_+1)*9<DashboardMetrics::GaugeCount) ++pickerPage_;
        for(int i=0;i<9 && pickerPage_*9+i<DashboardMetrics::GaugeCount;++i) if(dialChoiceBounds(i).contains(x,y)) {
            const auto field=uint8_t(DashboardMetrics::gaugeField(pickerPage_*9+i));
            for(int slot=0;slot<Drive2Layout::Slots;++slot) if(slot!=editSlot_ && draftDrive2Layout_.fields[slot]==field)
                draftDrive2Layout_.fields[slot]=draftDrive2Layout_.fields[editSlot_];
            draftDrive2Layout_.fields[editSlot_]=field;
            for(int slot=0;slot<Drive2Layout::Slots;++slot) if(!graphable(Field(draftDrive2Layout_.fields[slot]))) draftDrive2Layout_.cards|=1u<<slot;
            notice_="";break;
        }
        pageDirty_=true;
    } else if(view_==View::Drive2Settings) {
        if(Save.contains(x,y)) {
            if(Store::save(draftDials_)) {dialSettings_=draftDials_;openFeature(View::Dashboard);}
            else {notice_="Could not save dial bands. Try again.";pageDirty_=true;}
            return;
        }
        for(int row=0;row<2;++row) {
            const int top=144+row*100;
            const int delta=Bounds{720,int16_t(top),112,56}.contains(x,y)?-1:Bounds{864,int16_t(top),112,56}.contains(x,y)?1:0;
            if(!delta) continue;
            if(row==0) draftDials_.boostOrange=std::max(1.0f,std::min(draftDials_.boostRed-1,draftDials_.boostOrange+delta*0.5f));
            else draftDials_.boostRed=std::max(draftDials_.boostOrange+1,std::min(60.0f,draftDials_.boostRed+delta*0.5f));
        }
        pageDirty_=true;
    } else if(view_==View::WarningLog) {
        if(warningClearConfirm_) {
            if(Bounds{540,270,420,72}.contains(x,y)) {
                WarningRecords empty;
                if(Store::save(empty)) {warningHistory_.clear();warningSavePending_=false;historyPage_=0;warningClearConfirm_=false;}
                else notice_="Could not clear saved warnings. Try again.";
            } else if(Bounds{32,270,420,72}.contains(x,y)) warningClearConfirm_=false;
        } else {
            if(Bounds{260,536,220,48}.contains(x,y) && historyPage_>0) --historyPage_;
            if(Bounds{524,536,220,48}.contains(x,y) && (historyPage_+1)*4<warningHistory_.records.count) ++historyPage_;
            if(Save.contains(x,y)) warningClearConfirm_=true;
        }
        pageDirty_=true;
    } else if(view_==View::Fuel) {
        constexpr int increments[]={-100,-10,-1,1,10,100};
        for(int i=0;i<6;++i) if(Bounds{int16_t(32+i*160),310,140,48}.contains(x,y)) {
            pumpTenths_=std::max(50,std::min(2000,int(pumpTenths_)+increments[i]));pageDirty_=true;return;
        }
        DisplayControl::Action action=DisplayControl::QueryFuel;
        if(Bounds{32,400,304,64}.contains(x,y)) action=DisplayControl::BeginFuelFill;
        if(Bounds{360,400,304,64}.contains(x,y)) action=DisplayControl::ApplyFuel;
        if(Bounds{688,400,304,64}.contains(x,y)) action=DisplayControl::ResetFuel;
        if(action!=DisplayControl::QueryFuel) {
            Packet packet;const bool live=DisplayLink::snapshot(packet);
            if(!live || !fuelKnown_ || fuelBoot_!=packet.boot) notice_="Waiting for live Autosport calibration status";
            else if(packet.flags&GenericObdMode) notice_="Fuel calibration requires Ranger mode";
            else if(packet.flags&EngineRunning) notice_="Stop the engine before recording a full fill";
            else if(action==DisplayControl::ApplyFuel && (!fuelState_.tracking || fuelState_.incomplete || fuelState_.rawSinceFullL<5))
                notice_=!fuelState_.tracking?"Start at a full tank first":fuelState_.incomplete?"Fuel data missing / start again at full":"Use at least 5 L before calibrating";
            else {fuelConfirmAction_=action;openFeature(View::FuelConfirm);return;}
            pageDirty_=true;
        }
    } else if(view_==View::FuelConfirm) {
        if(Bounds{540,330,420,72}.contains(x,y) && !fuelWaiting_) {
            if(DisplayLink::fuelCommand(fuelConfirmAction_,fuelConfirmAction_==DisplayControl::ApplyFuel?pumpTenths_:0)) {fuelWaiting_=true;notice_="Waiting for Autosport acknowledgement...";}
            else notice_="Display link unavailable or busy. Try again.";
            pageDirty_=true;
        } else if(Bounds{32,330,420,72}.contains(x,y) && !fuelWaiting_) openFeature(View::Fuel);
    } else if(view_==View::Night) {
        if(Save.contains(x,y)) {saveSettings();return;}
        for(int i=0;i<3;++i) if(Bounds{32,int16_t(128+i*100),960,72}.contains(x,y)) {draft_.night=NightMode(i);pageDirty_=true;}
    } else if(view_==View::History) {
        if(historyClearConfirm_) {
            if(Bounds{540,270,420,72}.contains(x,y)) {
                DpfRecords empty{};
                if(Store::save(empty)) {dpfHistory_.clear();dpfFalling_=false;historyPage_=0;historyClearConfirm_=false;}
                else notice_="Could not clear saved history. Try again.";
            } else if(Bounds{32,270,420,72}.contains(x,y)) historyClearConfirm_=false;
        } else {
            if(Bounds{260,536,220,48}.contains(x,y) && historyPage_>0) --historyPage_;
            if(Bounds{524,536,220,48}.contains(x,y) && (historyPage_+1)*4<dpfHistory_.records.count) ++historyPage_;
            if(Save.contains(x,y)) historyClearConfirm_=true;
        }
        pageDirty_=true;
    } else if(view_==View::Graph && graphField_==Dpf && Save.contains(x,y)) openFeature(View::History);
}
void UiScreens::drawHeader(const Packet& packet,bool live,bool force) {
    const auto& theme=UiTheme::Dark;
    String status=live?(packet.flags&GenericObdMode?"GENERIC OBD MODE":"AUTOSPORT CONNECTED"):"WAITING FOR AUTOSPORT";
    const uint8_t mask=warnings_.mask();
    if(mask) {
        int active[WarningCount],count=0;
        for(int i=0;i<WarningCount;++i) if(mask&(1u<<i)) active[count++]=i;
        const int selected=active[(millis()/4000)%count];
        status=String(WarningNames[selected])+" "+String(packet.values[WarningFields[selected]],selected==LowStarter?1:0)+" "+WarningUnits[selected];
        if(count>1) status+="  +"+String(count-1);
    }
    if(force) {
        display_.fillRect(0,0,display_.width(),UiConfig::HeaderHeight,theme.background);
        UiWidgets::drawFittedText(display_,UiConfig::DashboardTitle,{16,4,390,40},theme.primaryText,3);
        UiWidgets::drawButton(display_,"MENU",{420,4,100,40});
    }
    if(force || status!=oldStatus_) {
        display_.fillRect(532,0,display_.width()-532,UiConfig::HeaderHeight,theme.background);
        if(mask) display_.fillRoundRect(536,4,472,40,8,UiTheme::isNight()?0x6000:0xA000);
        UiWidgets::drawFittedText(display_,status.c_str(),{544,4,456,40},mask?theme.primaryText:live?theme.success:theme.warning,2);
        oldStatus_=status;
    }
}
void UiScreens::drawFeature(const Packet& packet,bool live) {
    const auto& theme=UiTheme::Dark;featureDrawMs_=millis();
    display_.fillRect(0,48,display_.width(),display_.height()-48,theme.background);
    auto text=[&](const String& value,int x,int y,int width=960,uint16_t colour=0,uint8_t size=2) {
        UiWidgets::drawFittedText(display_,value.c_str(),{int16_t(x),int16_t(y),int16_t(width),32},colour?colour:theme.primaryText,size);
    };
    auto button=[&](const char* label,Bounds bounds,bool selected=false) {UiWidgets::drawButton(display_,label,bounds,false,selected);};
    auto title=[&](const String& value) {text(value,32,64,960,theme.primaryText,3);};
    const bool editing=view_==View::Warnings || view_==View::Layout || view_==View::Night || view_==View::Drive2Settings || view_==View::Drive2Picker;
    button(editing?"CANCEL":"BACK",Back);
    if(editing) button("SAVE",Save);
    if(view_==View::Menu) {
        title("DASHBOARD MENU");
        const char* names[]={"DPF HISTORY","WARNING LIMITS","DRIVE LAYOUT","NIGHT COLOURS"};
        for(int i=0;i<4;++i) button(names[i],{int16_t(32+(i%2)*496),int16_t(132+(i/2)*140),464,104});
        const char* extras[]={"WARNING HISTORY","DIAL GAUGE BANDS","FUEL CALIBRATION"};
        for(int i=0;i<3;++i) button(extras[i],{int16_t(32+i*328),412,304,80});
        text("Tap a gauge for its graph. Hold a Drive gauge to change it.",32,500,960,theme.secondaryText);
    } else if(view_==View::Warnings) {
        title("WARNING LIMITS");
        int row=0;
        for(const auto i:ActiveWarnings) {
            const int top=112+row++*68;
            button(draft_.warnings&(1u<<i)?"ON":"OFF",{32,int16_t(top),80,48},draft_.warnings&(1u<<i));
            text(WarningNames[i],132,top+8,410);
            text(String(draft_.limits[i],i==LowStarter?1:0)+" "+WarningUnits[i],550,top+8,150);
            button("-",{720,int16_t(top),112,48});button("+",{864,int16_t(top),112,48});
        }
        text("Warnings need 3 seconds; they clear after 5 seconds below/above the reset margin.",32,462,960,theme.secondaryText);
    } else if(view_==View::Layout) {
        title("DRIVE LAYOUT - tap a position to choose its gauge");
        for(int i=0;i<9;++i) {
            const String label=String(i+1)+"  "+fieldTile(Field(draft_.drive[i])).label;
            button(label.c_str(),choiceBounds(i));
        }
        text("Choosing a gauge already on Drive swaps the two positions. SAVE keeps this layout.",32,460,960,theme.secondaryText);
    } else if(view_==View::Picker) {
        title("CHOOSE GAUGE FOR POSITION "+String(editSlot_+1));
        for(int i=0;i<9 && pickerPage_*9+i<DashboardMetrics::GaugeCount;++i) {
            const Field field=DashboardMetrics::gaugeField(pickerPage_*9+i);const auto tile=fieldTile(field);
            button(tile.label,choiceBounds(i),draft_.drive[editSlot_]==field);
        }
        button("PREVIOUS",{260,536,220,48});button("NEXT",Save);
        text(String(pickerPage_+1)+" / "+String((DashboardMetrics::GaugeCount+8)/9),530,544,220);
    } else if(view_==View::Drive2Picker) {
        title("DIAL GAUGE - CHANGE GAUGE "+String(editSlot_+1)+" ("+String(editSlot_/DashboardMetrics::Drive2CardsPerPanel+1)+"/2)");
        const bool card=draftDrive2Layout_.cards&(1u<<editSlot_);
        button("DIAL",{32,104,180,44},!card);button("DIGITAL CARD",{224,104,180,44},card);
        text(String(pickerPage_+1)+" / "+String((DashboardMetrics::GaugeCount+8)/9),760,110,230);
        for(int i=0;i<9 && pickerPage_*9+i<DashboardMetrics::GaugeCount;++i) {
            const auto field=DashboardMetrics::gaugeField(pickerPage_*9+i);
            button(fieldTile(field).label,dialChoiceBounds(i),draftDrive2Layout_.fields[editSlot_]==field);
        }
        text("Choose a reading and style, then SAVE. Existing readings swap positions.",32,464,960,theme.secondaryText);
        if(!notice_.length()) text("Status readings use digital cards. Other numeric readings can use the dial format.",32,500,960,theme.secondaryText,1);
        button("PREVIOUS",{260,536,220,48});button("NEXT",{524,536,220,48});
    } else if(view_==View::Drive2Settings) {
        title("DIAL GAUGE - BOOST COLOUR BANDS");
        const float values[]={draftDials_.boostOrange,draftDials_.boostRed};
        for(int row=0;row<2;++row) {
            const int top=144+row*100;
            text(row==0?"ORANGE STARTS AT":"RED STARTS AT",32,top+12,480,row==0?UiTheme::reading(0xFD20):UiTheme::reading(0xF800));
            text(String(values[row],1)+" psi",540,top+12,170);
            button("-",{720,int16_t(top),112,56});button("+",{864,int16_t(top),112,56});
        }
        text("Engine/transmission red bands follow your saved temperature warning limits.",32,364,960,theme.secondaryText);
        text("Their orange bands start 10 C earlier. Voltage uses the low-voltage limit.",32,402,960,theme.secondaryText);
        text("Boost scale expands with the bands. Changes are in 0.5 psi steps.",32,450,960,theme.secondaryText);
    } else if(view_==View::WarningLog) {
        title("WARNING HISTORY - latest 10 alerts");
        if(warningClearConfirm_) {
            text("Clear all saved warning history?",32,180,960,theme.warning,3);
            button("CANCEL",{32,270,420,72});button("CLEAR HISTORY",{540,270,420,72});
        } else {
            const auto& records=warningHistory_.records;
            if(!records.count) text("No warnings recorded yet.",32,210,960,theme.secondaryText);
            for(int row=0;row<4 && historyPage_*4+row<records.count;++row) {
                const auto& event=records.events[historyPage_*4+row];const int top=128+row*82;
                const int decimals=event.warning==LowStarter?1:0;
                display_.fillRoundRect(32,top,960,74,8,theme.card);
                text(String("#")+String(event.id)+"  "+WarningNames[event.warning],48,top+2,510,theme.primaryText);
                text(String(event.value,decimals)+" "+WarningUnits[event.warning]+"  | limit "+String(event.limit,decimals),568,top+2,408,theme.warning);
                text((event.odometerValid?String(event.odometer,1)+" km":"Odometer unavailable")+"   |   Screen up "+duration(event.screenMs),48,top+35,920,theme.secondaryText);
            }
            text(warningSavePending_?"History save pending - retrying":"Saved across restarts. One entry when a warning becomes active.",32,466,960,warningSavePending_?theme.warning:theme.secondaryText);
            button("PREVIOUS",{260,536,220,48});button("NEXT",{524,536,220,48});button("CLEAR",Save);
        }
    } else if(view_==View::Fuel) {
        title("FUEL CALIBRATION - full tank to full tank");
        const bool known=live && fuelKnown_ && packet.boot==fuelBoot_;
        if(known) {
            text("FUEL CORRECTION  "+String(fuelState_.factor,3)+"x",32,108,490,theme.active);
            text(!fuelState_.tracking?"START AT A FULL TANK":fuelState_.incomplete?"MEASUREMENT INTERRUPTED":"MEASURING THIS TANK",540,108,452,fuelState_.incomplete?theme.warning:theme.active);
            text("Fuel counted since full: "+String(fuelState_.rawSinceFullL*fuelState_.factor,2)+" L",32,148,960);
        } else text(live?"Waiting for Autosport calibration status...":"Waiting for Autosport connection...",32,112,960,theme.warning);
        text("Fill fully and choose START AT FULL. At the next full fill, enter pump litres.",32,194,960,theme.secondaryText);
        text("After a partial fill, start again at the next full tank. Engine must be stopped.",32,228,960,theme.secondaryText);
        text("ACTUAL PUMP LITRES",32,268,510);
        text(String(float(pumpTenths_)/10,1)+" L",560,268,400,theme.active,3);
        const char* labels[]={"-10 L","-1 L","-0.1 L","+0.1 L","+1 L","+10 L"};
        for(int i=0;i<6;++i) button(labels[i],{int16_t(32+i*160),310,140,48});
        button("START AT FULL",{32,400,304,64});button("APPLY FULL FILL",{360,400,304,64});button("RESET FACTOR",{688,400,304,64});
        text("Corrects fuel use, economy and range. Current trip distances are kept.",32,472,960,theme.secondaryText);
    } else if(view_==View::FuelConfirm) {
        title(fuelConfirmAction_==DisplayControl::BeginFuelFill?"START FULL-TANK MEASUREMENT?":fuelConfirmAction_==DisplayControl::ResetFuel?"RESET FUEL CORRECTION?":"CONFIRM FULL-TANK CALIBRATION");
        if(fuelConfirmAction_==DisplayControl::ApplyFuel) {
            text("Actual pump fill: "+String(float(pumpTenths_)/10,1)+" L",32,160,960,theme.active,3);
            text("New correction: "+String(fuelState_.rawSinceFullL>0?float(pumpTenths_)/10/fuelState_.rawSinceFullL:0,3)+"x",32,210,960);
            text("Confirm only after filling to the same full level as the starting fill.",32,260,960,theme.secondaryText);
        } else {
            text(fuelConfirmAction_==DisplayControl::ResetFuel?"Return fuel correction to 1.000x and stop this measurement?":"Tank must be full. Start measuring fuel for your next full fill?",32,170,960,theme.warning);
            text("Trip distances are kept; fuel totals use the saved correction.",32,226,960,theme.secondaryText);
        }
        button("CANCEL",{32,330,420,72});button(fuelWaiting_?"WAITING...":"CONFIRM",{540,330,420,72});
    } else if(view_==View::Night) {
        title("NIGHT COLOURS");
        const char* names[]={"AUTO - FOLLOW VEHICLE DIMMER","DAY - NORMAL COLOURS","NIGHT - SOFTER COLOURS"};
        for(int i=0;i<3;++i) button(names[i],{32,int16_t(128+i*100),960,72},int(draft_.night)==i);
        text("Changes screen colours. This display's backlight control is on/off.",32,450,960,theme.secondaryText);
    } else if(view_==View::History) {
        title("DPF HISTORY - detected soot-drop events");
        if(historyClearConfirm_) {
            text("Clear all saved DPF events?",32,180,960,theme.warning,3);
            button("CANCEL",{32,270,420,72});button("CLEAR HISTORY",{540,270,420,72});
        } else {
            float distance=0;
            text(String(dpfHistory_.falling()?"SOOT FALLING   |   ":"SINCE LAST DETECTED START   |   ")+
                 (dpfHistory_.distanceSince(packet,live,distance)?String(distance,1)+" km":"-- km"),32,108,960,theme.active);
            const auto& records=dpfHistory_.records;
            if(!records.count) text("No detected events yet. History starts when a valid soot percentage falls.",32,200,960,theme.secondaryText);
            for(int row=0;row<4 && historyPage_*4+row<records.count;++row) {
                const auto& event=records.events[historyPage_*4+row];const int top=154+row*70;
                const char* state=event.state==EventState::Falling?"FALLING":event.state==EventState::Stopped?"STOPPED FALLING":event.state==EventState::Restarted?"RESTART / INCOMPLETE":"SIGNAL LOST / INCOMPLETE";
                display_.fillRoundRect(32,top,960,62,8,theme.card);
                text("#"+String(event.id)+"   "+String(event.startSoot,0)+"% > "+String(event.endSoot,0)+"%   |   "+duration(event.durationMs),48,top,440);
                text(state,520,top,450,event.state==EventState::Falling?theme.error:theme.secondaryText);
                text(event.odometerValid?"Started at "+String(event.startOdometer,1)+" km":"Start odometer unavailable",48,top+28,800,theme.secondaryText);
            }
            text("Estimates from soot movement; stopped falling does not confirm a completed burn.",32,450,960,theme.secondaryText);
            button("PREVIOUS",{260,536,220,48});button("NEXT",{524,536,220,48});button("CLEAR",Save);
        }
    } else if(view_==View::Graph) {
        const auto tile=fieldTile(graphField_);
        title(String(tile.label)+" - LAST 10 MINUTES");
        const bool seconds=String(tile.unit)=="h:mm";
        text("NOW  "+(seconds?DashboardMetrics::number(packet,tile.field,live,0):DashboardMetrics::formatted(packet,tile,live))+" "+(seconds?"s":tile.unit),32,104,960,theme.active);
        if(!trends_.available()) text("Trend memory unavailable. Live gauges remain available.",80,260,900,theme.warning);
        else {
            const uint32_t now=millis();float low=0,high=0;unsigned validCount=0;
            auto good=[&](const TrendSample& sample) {return uint32_t(now-sample.at)<=TrendHistory::WindowMs && (sample.valid[graphField_/64]&(uint64_t(1)<<(graphField_%64)));};
            for(unsigned i=0;i<trends_.count();++i) {const auto& sample=trends_.at(i);if(!good(sample)) continue;const float value=sample.values[graphField_];if(!validCount) low=high=value;else {low=std::min(low,value);high=std::max(high,value);}++validCount;}
            const Bounds plot{96,164,880,264};
            display_.drawRect(plot.x,plot.y,plot.w,plot.h,theme.border);
            if(validCount) {
                const float pad=std::max(0.5f,(high-low)*0.1f);low-=pad;high+=pad;
                text(String(high,1),16,150,76,theme.secondaryText);text(String(low,1),16,402,76,theme.secondaryText);
                bool previous=false;int oldX=0,oldY=0;uint32_t oldAt=0;
                for(unsigned i=0;i<trends_.count();++i) {
                    const auto& sample=trends_.at(i);if(!good(sample)) {previous=false;continue;}
                    const int x=plot.x+plot.w-2-int(uint64_t(uint32_t(now-sample.at))*(plot.w-3)/TrendHistory::WindowMs);
                    const int y=plot.y+plot.h-2-int((sample.values[graphField_]-low)/(high-low)*(plot.h-3));
                    const uint16_t colour=UiTheme::reading(UiTheme::Readings::Motion);
                    if(previous && uint32_t(sample.at-oldAt)<=5000) display_.drawLine(oldX,oldY,x,y,colour);
                    else display_.fillCircle(x,y,2,colour);
                    previous=true;oldX=x;oldY=y;oldAt=sample.at;
                }
            }
            text("10 min ago",96,434,260,theme.secondaryText);text("NOW",912,434,96,theme.secondaryText);
            text(validCount<2?"Collecting data - one point every 2 seconds":"Gaps show missing data. Graphs restart after reader restart or mode change.",32,476,960,theme.secondaryText);
        }
        if(graphField_==Dpf) button("DPF HISTORY",Save);
    }
    if(notice_.length()) text(notice_,32,500,960,theme.warning);
}
