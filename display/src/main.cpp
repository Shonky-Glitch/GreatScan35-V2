#include <Arduino.h>
#include <Wire.h>
#include "board_config.h"
#include "display_manager.h"
#include "display_link.h"
#include "dashboard.h"
namespace {
DisplayManager display;
int readTouch(int& x,int& y) {
 Wire.beginTransmission(Board::TOUCH_ADDR);Wire.write(0x02);
 if(Wire.endTransmission(false)!=0 || Wire.requestFrom(Board::TOUCH_ADDR,uint8_t(5))!=5)return -1;
 const int count=Wire.read()&0xf;
 const int xh=Wire.read(),xl=Wire.read(),yh=Wire.read(),yl=Wire.read();
 const int rx=((xh&0xf)<<8)|xl,ry=((yh&0xf)<<8)|yl;
 if(!count)return 0;
 if(count>2 || rx>400 || ry>600)return -1;
 x=constrain(479-(ry-Board::RAW_Y_MIN)*480/(Board::RAW_Y_MAX-Board::RAW_Y_MIN),0,479);
 y=constrain((rx-Board::RAW_X_MIN)*320/(Board::RAW_X_MAX-Board::RAW_X_MIN),0,319);return 1;
}
}
void setup() {
 Serial.begin(115200);Wire.begin(Board::TOUCH_SDA,Board::TOUCH_SCL);Wire.setTimeOut(20);display.begin();
 ledcSetup(0,5000,8);ledcAttachPin(Board::LCD_BL,0);ledcWrite(0,230);
 DisplayLink::begin();Dashboard::begin(display.graphics());
 Serial.printf("[DISPLAY] continuous dashboard; ESP-NOW: %s\n",DisplayLink::ready()?"ready":"FAILED");
}
void loop() {
 static uint32_t lastTouch=0,lastDraw=0,lastLog=0,drawTotal=0,drawCount=0,drawMax=0;
 const uint32_t now=millis();
 if(uint32_t(now-lastTouch)>=15) {
  static bool touching=false,releasing=false;static uint32_t releaseStarted=0;
  int x=0,y=0;const int state=readTouch(x,y);
  if(state==1){touching=true;releasing=false;Dashboard::touch(x,y,true);}
  else if(touching) {
   if(!releasing){releasing=true;releaseStarted=now;}
   else if(uint32_t(now-releaseStarted)>=45){touching=false;releasing=false;Dashboard::touch(0,0,false);}
  }
  lastTouch=now;
 }
 DisplayLink::tick();
 if(uint32_t(now-lastDraw)>=20) {
  Telemetry::Packet packet;const bool live=DisplayLink::snapshot(packet);
  const uint32_t started=millis();Dashboard::tick(packet,live);const uint32_t elapsed=millis()-started;
  drawTotal+=elapsed;++drawCount;drawMax=max(drawMax,elapsed);lastDraw=now;
  if(uint32_t(now-lastLog)>=5000) {
   Serial.printf("[DISPLAY] %s seq=%lu section=%u drawAvg=%lu max=%lu ms heap=%u buffers=%u\n",live?"LIVE":"WAITING",(unsigned long)packet.sequence,Dashboard::page(),(unsigned long)(drawTotal/drawCount),(unsigned long)drawMax,ESP.getFreeHeap(),Dashboard::renderMode());
   lastLog=now;drawTotal=0;drawCount=0;drawMax=0;
  }
 }
 delay(2);
}
