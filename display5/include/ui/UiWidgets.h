#pragma once
#include "UiTypes.h"
class DisplayManager;
namespace DriveDials {struct Dial;}
namespace UiWidgets {
void drawHeader(DisplayManager&,const char* title,const char* subtitle);
void drawFittedText(DisplayManager&,const char* text,Bounds,uint16_t color,uint8_t scale=2);
void drawCard(DisplayManager&,const char* title,Bounds);
void drawValueCard(DisplayManager&,const char* title,const char* value,const char* units,Bounds,uint16_t valueColor=0xEF7D,bool full=true);
void drawDialCard(DisplayManager&,const DriveDials::Dial&,float value,bool available,Bounds,bool full=true);
void drawButton(DisplayManager&,const char* label,Bounds,bool pressed=false,bool selected=false);
void drawProgressBar(DisplayManager&,ProgressState,Bounds);
void drawConnectionIndicator(DisplayManager&,ConnectionState,Bounds);
void drawMessageBox(DisplayManager&,const char* title,const char* message,Bounds,StatusState=StatusState::Ok);
}
