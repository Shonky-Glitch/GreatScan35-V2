#include "ui/NavigationBar.h"
#include "ui/UiWidgets.h"
#include "ui/UiTheme.h"
#include "core/DisplayManager.h"
#include "UiConfig.h"
#include "ui/DashboardMetrics.h"
namespace {
struct Page {uint8_t id;const char* name;};
// Keep internal IDs stable for diagnostic/trip routing; retired pages are omitted.
constexpr Page pages[]={
    {DashboardMetrics::Drive2Page,"DIAL GAUGE"},{0,"DRIVE"},{2,"ENGINE/FUEL"},{3,"BATTERY"},{1,"TRIP"},
    {5,"TRANS"},{6,"VEHICLE"},{7,"DTC"},
    {9,"REFERENCE"},{11,"LINK"}};
static_assert(sizeof(pages)/sizeof(pages[0])==NavigationBar::PageCount,"Navigation page count");
}
NavigationBar::NavigationBar():selected_(pages[0].id) {}
void NavigationBar::draw(DisplayManager& d) const {
    d.beginBufferedNavigation();
    d.setClip(0,d.height()-UiConfig::NavHeight,d.width(),UiConfig::NavHeight);
    d.fillRect(0,d.height()-UiConfig::NavHeight,d.width(),UiConfig::NavHeight,UiTheme::Dark.background);
    char current[40];
    const char* name=selected_==1?(tripB_?"TRIP B":"TRIP A"):pages[slot()].name;
    if(selected_==DashboardMetrics::Drive2Page) snprintf(current,sizeof(current),"%s  %u/2",name,unsigned(readingPanel_+1));
    else if(selected_==1) snprintf(current,sizeof(current),"%s / RESET %d/%d",name,slot()+1,PageCount);
    else snprintf(current,sizeof(current),"%s  %d/%d",name,slot()+1,PageCount);
    const char* labels[]={"< PAGE",current,"PAGE >"};
    for(int i=0;i<3;++i) {
        const int x=i*d.width()/3;
        const int width=(i+1)*d.width()/3-x;
        UiWidgets::drawButton(d,labels[i],{int16_t(x+4),int16_t(d.height()-UiConfig::NavHeight+4),int16_t(width-8),UiConfig::NavHeight-8},false,i==1);
    }
    d.resetClip();
    d.endBufferedNavigation();
}
int NavigationBar::pageAt(DisplayManager& d,int x,int y) const {
    if(x<0 || x>=d.width() || y<d.height()-UiConfig::NavHeight || y>=d.height()) return -1;
    if(x<d.width()/3) return pages[(slot()+PageCount-1)%PageCount].id;
    if(x<2*d.width()/3) return selected_;
    return pages[(slot()+1)%PageCount].id;
}
bool NavigationBar::selectAt(DisplayManager& d,int x,int y) {
    const int page=pageAt(d,x,y);
    if(page<0 || page==selected_) return false;
    selected_=page; return true;
}
int NavigationBar::slot() const {
    for(int i=0;i<PageCount;++i) if(pages[i].id==selected_) return i;
    return 0;
}
