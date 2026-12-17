#pragma once
#include "UiTypes.h"
class DisplayManager;
namespace UiWidgets {
void drawHeader(DisplayManager&,const char* title,const char* subtitle);
void drawCard(DisplayManager&,const char* title,Bounds);
void drawValueCard(DisplayManager&,const char* title,const char* value,const char* units,Bounds);
void drawButton(DisplayManager&,const char* label,Bounds,bool pressed=false,bool selected=false);
void drawProgressBar(DisplayManager&,ProgressState,Bounds);
void drawConnectionIndicator(DisplayManager&,ConnectionState,Bounds);
void drawMessageBox(DisplayManager&,const char* title,const char* message,Bounds,StatusState=StatusState::Ok);
}
