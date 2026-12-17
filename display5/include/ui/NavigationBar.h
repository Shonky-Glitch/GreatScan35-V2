#pragma once
#include "UiTypes.h"
class DisplayManager;
class NavigationBar {
public:
    static constexpr int PageCount=10;
    NavigationBar();
    void draw(DisplayManager&) const;
    bool selectAt(DisplayManager&,int x,int y);
    int selected() const { return selected_; }
    int pageAt(DisplayManager&,int x,int y) const;
    void setTripB(bool tripB) { tripB_=tripB; }
    void setReadingPanel(uint8_t panel) {readingPanel_=panel;}
private:
    int selected_=0;
    bool tripB_=false;
    uint8_t readingPanel_=0;
    int slot() const;
};
