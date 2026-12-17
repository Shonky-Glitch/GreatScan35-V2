#include "ui/NavigationBar.h"
#include "ui/UiWidgets.h"
#include "core/DisplayManager.h"
#include "UiConfig.h"
void NavigationBar::draw(DisplayManager& d) const {
    for (int i=0;i<3;++i) {
        char label[12]; snprintf(label,sizeof(label),"PAGE %d",i+1);
        int x=i*d.width()/3, next=(i+1)*d.width()/3;
        UiWidgets::drawButton(d,label,{int16_t(x),int16_t(d.height()-UiConfig::NavHeight),int16_t(next-x),UiConfig::NavHeight},false,i==selected_);
    }
}
bool NavigationBar::selectAt(DisplayManager& d,int x,int y) {
    if (x<0 || x>=d.width() || y<d.height()-UiConfig::NavHeight || y>=d.height()) return false;
    int page=x<d.width()/3 ? 0 : (x<2*d.width()/3 ? 1 : 2);
    if (page==selected_) return false;
    selected_=page; return true;
}
