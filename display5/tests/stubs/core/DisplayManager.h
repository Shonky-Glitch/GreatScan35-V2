#pragma once
#include <Arduino.h>
#include <vector>
#include <cassert>
#include "ui/SmoothText.h"
class DisplayManager {
public:
 int width() const { return 1024; } int height() const { return 600; }
 void setRotation(uint8_t) {} void resetClip() {} void setClip(int,int,int,int) {}
 int navigationFrames=0;
 bool beginBufferedNavigation() { return true; }
 void endBufferedNavigation() { ++navigationFrames; }
 bool slideAvailable=true;
 int slideStarts=0,slideTop=0,slideHeight=0;
 std::vector<int> slideOffsets;
 std::vector<bool> slideDirections;
 bool beginBufferedSlide(int top,int height) {++slideStarts;slideTop=top;slideHeight=height;return slideAvailable;}
 void endBufferedSlide() {}
 void drawSlide(int offset,bool forward) {slideOffsets.push_back(offset);slideDirections.push_back(forward);}
 bool slideFinished=true;
 bool finishSlide() {return slideFinished;}
 bool updateAvailable=true,updateInProgress=false;
 int updateStarts=0,updateEnds=0;
 bool beginBufferedUpdate() {++updateStarts;assert(!updateInProgress);updateInProgress=updateAvailable;return updateAvailable;}
 void endBufferedUpdate() {assert(updateInProgress);updateInProgress=false;++updateEnds;}
 bool frameAvailable=true,frameInProgress=false,frameWaiting=false,frameFinished=true;
 int frameStarts=0,frameEnds=0,frameTop=0,frameHeight=0;
 bool beginBufferedFrame(int top,int height,uint16_t) {++frameStarts;frameTop=top;frameHeight=height;frameInProgress=frameAvailable;return frameAvailable;}
 void endBufferedFrame() {assert(frameInProgress);frameInProgress=false;++frameEnds;}
 bool framePending() const {return frameWaiting;}
 bool finishBufferedFrame() {if(frameWaiting && !frameFinished) return false;frameWaiting=false;return true;}
 int unbufferedDtcClears=0;
 void clear(uint16_t) {} void fillRect(int x,int y,int w,int h,uint16_t) {if(x==32 && y==64 && w==960 && h==440 && !frameInProgress) ++unbufferedDtcClears;}
 void fillRoundRect(int,int,int,int,int,uint16_t) {}
 void drawRect(int,int,int,int,uint16_t) {}
 int pixelLeft=1024,pixelRight=-1,pixelTop=600,pixelBottom=-1;
 void drawPixel(int x,int y,uint16_t) {
  pixelLeft=std::min(pixelLeft,x);pixelRight=std::max(pixelRight,x);
  pixelTop=std::min(pixelTop,y);pixelBottom=std::max(pixelBottom,y);
 }
 void drawRgbSpan(int x,int y,const uint16_t* pixels,int count) { for(int i=0;i<count;++i) drawPixel(x+i,y,pixels[i]); }
 std::vector<std::string> texts;
 struct TextDraw {std::string text;int x,y;uint8_t scale;};
 std::vector<TextDraw> textDraws;
 void drawText(const char* text,int x,int y,uint16_t,uint8_t scale=2) { texts.push_back(text);textDraws.push_back({text,x,y,scale}); }
 void setTextSize(uint8_t size) { size_=size; }
 void getTextBounds(const char* text,int,int,int16_t* x,int16_t* y,uint16_t* w,uint16_t* h) { *x=*y=0;const auto extent=SmoothText::measure(text,size_);*w=extent.width;*h=extent.height; }
 void drawCircle(int,int,int,uint16_t) {} void fillCircle(int,int,int,uint16_t) {}
 void drawLine(int,int,int,int,uint16_t) {}
private: uint8_t size_=2;
};
