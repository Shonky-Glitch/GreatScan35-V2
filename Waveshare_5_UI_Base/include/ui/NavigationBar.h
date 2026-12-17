#pragma once
#include "UiTypes.h"
class DisplayManager;
class NavigationBar {
public:
    void draw(DisplayManager&) const;
    bool selectAt(DisplayManager&,int x,int y);
    int selected() const { return selected_; }
private:
    int selected_=0;
};
