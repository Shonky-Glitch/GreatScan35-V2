#include "ui/StatusBar.h"
#include "ui/UiTheme.h"
#include "core/DisplayManager.h"
#include "core/SystemStatus.h"
#include "UiConfig.h"
void drawStatusBar(DisplayManager& d,const SystemStatus& s) {
    const auto& t=UiTheme::Dark;
    int y=UiConfig::HeaderHeight;
    d.fillRect(0,y,d.width(),UiConfig::StatusHeight,t.card);
    const char* names[]={"DISPLAY","TOUCH","PSRAM"};
    bool good[]={s.display,s.touch,s.psram};
    for (int i=0;i<3;++i) {
        char text[24]; snprintf(text,sizeof(text),"%s %s",names[i],good[i]?"OK":"FAIL");
        d.drawText(text,16+i*(d.width()/3),y+14,good[i]?t.success:t.error,2);
    }
}
