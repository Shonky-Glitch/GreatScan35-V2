#pragma once
#include <Arduino.h>
#include "ui/NavigationBar.h"
#include "UiTypes.h"
#include "ui/DashboardFeatures.h"
#include "ui/DashboardMetrics.h"
#include "ui/DriveDials.h"
#include "../../../shared/display_control.h"
class DisplayManager; class TouchInput; class BacklightManager; struct SystemStatus;
class UiScreens {
public:
    UiScreens(DisplayManager& d,BacklightManager& b,SystemStatus& s):display_(d),backlight_(b),status_(s) {}
    void begin();
    void handleTouch(const TouchInput&);
    void update();
    bool needsImmediateUpdate() const { return pageDirty_ || slidePending_; }
    uint32_t refreshIntervalMs() const;
    void setRotation(uint8_t rotation);
    void setNumericValue(const NumericValue&) {}
private:
    DisplayManager& display_; BacklightManager& backlight_; SystemStatus& status_;
    NavigationBar nav_;
    bool pageDirty_=true,valueDirty_=true,tripB_=false,resetModal_=false,resetSent_=false;
    bool moved_=false,holdDone_=false;
    bool dtcScrolling_=false;
    uint8_t readingPanel_=0;
    bool slideForward_=true;
    bool verticalGesture_=false,slidePending_=false,sliding_=false;
    int startX_=0,startY_=0,lastX_=0,lastY_=0;
    uint32_t pressedMs_=0;
    uint32_t slideStartedMs_=0;
    int lastSlideOffset_=0;
    String previous_[9],oldFooter_,oldStatus_;
    uint16_t previousColors_[9]{};
    bool dpfFalling_=false;
    DashboardFeatures::Settings settings_,draft_;
    DashboardFeatures::DpfHistory dpfHistory_;
    DashboardFeatures::WarningMonitor warnings_;
    DashboardFeatures::WarningHistory warningHistory_;
    DashboardFeatures::DialSettings dialSettings_,draftDials_;
    DashboardFeatures::Drive2Layout drive2Layout_,draftDrive2Layout_;
    float previousDialLow_[4]{},previousDialHigh_[4]{};
    bool warningSavePending_=false,warningClearConfirm_=false;
    uint32_t lastWarningSaveMs_=0;
    FuelCalibration::State fuelState_;
    bool fuelKnown_=false,fuelWaiting_=false;
    uint32_t fuelBoot_=0,lastFuelQueryMs_=0;
    uint16_t pumpTenths_=400;
    DisplayControl::Action fuelConfirmAction_=DisplayControl::QueryFuel;
    DashboardFeatures::TrendHistory trends_;
    enum class View : uint8_t { Dashboard,Menu,History,Warnings,Layout,Picker,Night,Graph,WarningLog,Drive2Settings,Fuel,FuelConfirm,Drive2Picker };
    View view_=View::Dashboard;
    int editSlot_=0,pickerPage_=0,historyPage_=0;
    bool historyClearConfirm_=false;
    Telemetry::Field graphField_=Telemetry::Coolant;
    uint32_t featureDrawMs_=0;
    String notice_;
    void updateDpfTrend(const Telemetry::Packet&,bool live);
    void drawHeader(const Telemetry::Packet&,bool live,bool force);
    void drawFeature(const Telemetry::Packet&,bool live);
    void featureTap(int x,int y);
    void openFeature(View);
    void saveSettings();
    void updateWarnings(const Telemetry::Packet&,bool live);
    void handleControlResult();
    int gaugeAt(int x,int y) const;
    DashboardMetrics::Tile tileAt(int index) const;
    void drawPage();
    void drawFooter(const Telemetry::Packet&,bool live,bool force);
    void tap(int x,int y);
    int footerTop() const;
    int footerHeight() const;
    int contentBottom() const;
    int panelCapacity() const;
    bool hasMoreReadings() const;
    bool hasFooter() const;
    Bounds gaugeBounds(int slot) const;
    Bounds tripSwitchBounds() const;
    void drawGauges(const Telemetry::Packet&,bool live,bool force);
};
