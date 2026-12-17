#include "ui/UiWidgets.h"
#include "ui/UiTheme.h"
#include "core/DisplayManager.h"
#include "UiConfig.h"
#include "ui/ReadingFont.h"
#include "ui/DriveDials.h"
#include <algorithm>
#include <math.h>
namespace { const auto& t=UiTheme::Dark;
uint16_t color(StatusState s) { return s==StatusState::Error?t.error:s==StatusState::Warning?t.warning:t.success; }
void dialStroke(DisplayManager& d,int x0,int y0,int x1,int y1,int radius,uint16_t colour) {
    // A circular footprint keeps the needle equally bold at every angle.
    for(int y=-radius;y<=radius;++y) for(int x=-radius;x<=radius;++x)
        if(x*x+y*y<=radius*radius) d.drawLine(x0+x,y0+y,x1+x,y1+y,colour);
}
uint16_t blend(uint16_t foreground,uint16_t background,uint8_t alpha) {
    const unsigned inverse=255-alpha;
    const unsigned r=(((foreground>>11)&31)*alpha+((background>>11)&31)*inverse+127)/255;
    const unsigned g=(((foreground>>5)&63)*alpha+((background>>5)&63)*inverse+127)/255;
    const unsigned b=((foreground&31)*alpha+(background&31)*inverse+127)/255;
    return (r<<11)|(g<<5)|b;
}
bool drawRoundedValue(DisplayManager& d,const char* value,int left,int top,int width,int height,int& drawnWidth,int& drawnHeight,uint16_t valueColor) {
    int nativeWidth=0,minY=127,maxY=0;
    for(const char* p=value;*p;++p) {
        const auto* glyph=ReadingFont::glyph(*p);
        if(!glyph) return false;
        nativeWidth+=glyph->advance;
        minY=std::min(minY,int(glyph->y));
        maxY=std::max(maxY,int(glyph->y)+glyph->height);
    }
    if(!nativeWidth || maxY<=minY || width<=0 || height<=0) return false;
    const float scale=std::min(1.0f,std::min(float(width)/nativeWidth,float(height)/(maxY-minY)));
    drawnWidth=int(ceilf(nativeWidth*scale));
    drawnHeight=int(ceilf((maxY-minY)*scale));
    top+=(height-drawnHeight)/2;
    uint16_t palette[256];
    for(int alpha=0;alpha<256;++alpha) palette[alpha]=blend(valueColor,t.card,uint8_t(alpha));
    uint16_t pixels[64];
    uint8_t sourceX[64],nextX[64],weightX[64];
    int pen=0;
    for(const char* p=value;*p;++p) {
        const auto& glyph=*ReadingFont::glyph(*p);
        const int x0=int(floorf((pen+glyph.x)*scale));
        const int y0=int(floorf((glyph.y-minY)*scale));
        const int x1=int(ceilf((pen+glyph.x+glyph.width)*scale));
        const int y1=int(ceilf((glyph.y-minY+glyph.height)*scale));
        const int columns=std::min(x1,width)-x0;
        if(columns>64) return false;
        for(int col=0;col<columns;++col) {
            const float source=std::min(float(glyph.width-1),std::max(0.0f,(x0+col+0.5f)/scale-(pen+glyph.x)-0.5f));
            sourceX[col]=int(source);nextX[col]=std::min(int(glyph.width)-1,int(source)+1);
            weightX[col]=int((source-sourceX[col])*255+0.5f);
        }
        for(int row=y0;row<y1 && row<drawnHeight;++row) {
            const float source=std::min(float(glyph.height-1),std::max(0.0f,(row+0.5f)/scale-(glyph.y-minY)-0.5f));
            const int sy=int(source),nextY=std::min(int(glyph.height)-1,sy+1);
            const unsigned weightY=int((source-sy)*255+0.5f);
            const auto* alphaRow=ReadingFont::alpha+glyph.offset+sy*glyph.width;
            const auto* nextRow=ReadingFont::alpha+glyph.offset+nextY*glyph.width;
            int run=-1;
            for(int col=0;col<columns;++col) {
                // Interpolate coverage when a long reading shrinks. Native-size
                // numerals retain their original rasterized coverage exactly.
                const unsigned wx=weightX[col];
                const unsigned a=alphaRow[sourceX[col]]*(255-wx)+alphaRow[nextX[col]]*wx;
                const unsigned b=nextRow[sourceX[col]]*(255-wx)+nextRow[nextX[col]]*wx;
                const uint8_t alpha=(a*(255-weightY)+b*weightY+32512)/65025;
                if(alpha) {
                    pixels[col]=palette[alpha];
                    if(run<0) run=col;
                } else if(run>=0) {
                    d.drawRgbSpan(left+x0+run,top+row,pixels+run,col-run);run=-1;
                }
            }
            if(run>=0) d.drawRgbSpan(left+x0+run,top+row,pixels+run,columns-run);
        }
        pen+=glyph.advance;
    }
    return true;
}
}
void UiWidgets::drawFittedText(DisplayManager& d,const char* text,Bounds b,uint16_t color,uint8_t scale) {
    if(b.w<=0 || b.h<=0) return;
    String fitted=text?text:"";
    int16_t x,y; uint16_t width,height;
    d.setTextSize(scale);
    d.getTextBounds(fitted.c_str(),0,0,&x,&y,&width,&height);
    if(width>b.w) {
        while(fitted.length()) {
            fitted=fitted.substring(0,fitted.length()-1);
            d.getTextBounds((fitted+"...").c_str(),0,0,&x,&y,&width,&height);
            if(width<=b.w) break;
        }
        if(width>b.w) return;
        fitted+="...";
    }
    if(height>b.h) return;
    d.drawText(fitted.c_str(),b.x,b.y+(b.h-height)/2,color,scale);
}
void UiWidgets::drawHeader(DisplayManager& d,const char* title,const char* subtitle) {
    d.fillRect(0,0,d.width(),UiConfig::HeaderHeight,t.background);
    d.drawText(title,16,10,t.primaryText,UiConfig::HeadingFontScale);
    d.setTextSize(UiConfig::HeadingFontScale);
    int16_t x,y; uint16_t w,h;
    d.getTextBounds(title,0,0,&x,&y,&w,&h);
    d.drawText(subtitle,16+w+24,14,t.secondaryText,UiConfig::BodyFontScale);
}
void UiWidgets::drawCard(DisplayManager& d,const char* title,Bounds b) {
    d.fillRoundRect(b.x,b.y,b.w,b.h,10,t.border);
    d.fillRoundRect(b.x+1,b.y+1,b.w-2,b.h-2,9,t.card);
    drawFittedText(d,title,{int16_t(b.x+12),int16_t(b.y+6),int16_t(b.w-24),24},t.secondaryText);
}
void UiWidgets::drawValueCard(DisplayManager& d,const char* title,const char* value,const char* units,Bounds b,uint16_t valueColor,bool full) {
    if(full) drawCard(d,title,b);
    else d.fillRect(b.x+6,b.y+34,b.w-12,b.h-44,t.card);
    const bool hasUnits=units && *units;
    int16_t x,y;
    uint16_t unitWidth=0,unitHeight=0,valueWidth=0,valueHeight=0;
    d.setTextSize(UiConfig::BodyFontScale);
    if(hasUnits) d.getTextBounds(units,0,0,&x,&y,&unitWidth,&unitHeight);
    const int availableWidth=b.w-24-(hasUnits?unitWidth+12:0);
    const int availableHeight=b.h-34-10;
    int roundedWidth=0,roundedHeight=0;
    if(drawRoundedValue(d,value,b.x+12,b.y+34,availableWidth,availableHeight,roundedWidth,roundedHeight,valueColor)) {
        if(hasUnits) d.drawText(units,b.x+24+roundedWidth,b.y+34+(availableHeight-roundedHeight)/2+roundedHeight-unitHeight,t.secondaryText,UiConfig::BodyFontScale);
        return;
    }
    uint8_t scale=7;
    // Text without units can use a narrower inset to keep a full VIN legible.
    const int fallbackWidth=hasUnits?availableWidth:b.w-12;
    do {
        d.setTextSize(scale);
        d.getTextBounds(value,0,0,&x,&y,&valueWidth,&valueHeight);
        if(valueWidth<=fallbackWidth && valueHeight<=availableHeight) break;
    } while(--scale>1);
    // Re-measure the smallest fallback too, so unit placement stays accurate.
    d.setTextSize(scale);
    d.getTextBounds(value,0,0,&x,&y,&valueWidth,&valueHeight);
    const int valueY=b.y+34+(availableHeight-valueHeight)/2;
    const int valueX=b.x+(hasUnits?12:std::min(12,std::max(6,(b.w-int(valueWidth))/2)));
    d.drawText(value,valueX,valueY,valueColor,scale);
    if(hasUnits) d.drawText(units,b.x+24+valueWidth,valueY+valueHeight-unitHeight,t.secondaryText,UiConfig::BodyFontScale);
}
void UiWidgets::drawDialCard(DisplayManager& d,const DriveDials::Dial& dial,float value,bool available,Bounds b,bool full) {
    // A 270-degree dial needs only 1.707 radii of height. Use the open lower
    // quadrant to fill the card, keeping the reading and title on the left.
    const int r=std::max(20,std::min({124,(b.w/2-12)/2,int((b.h-12)/1.70710678f)}));
    const int cx=b.x+b.w-r-8,cy=b.y+r+6;
    if(full) {
        drawCard(d,"",b);
        drawFittedText(d,dial.title,{int16_t(b.x+12),int16_t(b.y+6),int16_t(cx-r-b.x-24),24},t.secondaryText);
    }
    constexpr float radians=0.01745329252f;
    if(full) {
        // Fill the annulus directly: radial line strokes leave pinholes when
        // their rounded endpoints fall on different pixels. Feather both edges.
        uint16_t pixels[256];
        for(int y=-r-1;y<=r+1;++y) {
            int run=-1;
            for(int x=-r-1;x<=r+1;++x) {
                const int column=x+r+1;const float squared=float(x*x+y*y);
                bool paint=squared<=(r+0.5f)*(r+0.5f) && squared>=(r-22.5f)*(r-22.5f);
                float angle=0;
                if(paint) {angle=atan2f(float(y),float(x))/radians;if(angle<135) angle+=360;paint=angle<=405;}
                if(paint) {
                    const float f=(angle-135)/270,distance=sqrtf(squared);
                    const uint16_t colour=available?UiTheme::reading(DriveDials::color(DriveDials::band(dial,dial.low+f*(dial.high-dial.low)))):t.secondaryText;
                    const float coverage=std::max(0.0f,std::min(1.0f,std::min(r+0.5f-distance,distance-(r-22.5f))));
                    pixels[column]=blend(colour,t.card,uint8_t(coverage*255+0.5f));
                    if(run<0) run=column;
                } else if(run>=0) {d.drawRgbSpan(cx-r-1+run,cy+y,pixels+run,column-run);run=-1;}
            }
            if(run>=0) d.drawRgbSpan(cx-r-1+run,cy+y,pixels+run,2*r+3-run);
        }
    }
    const int inside=r-24;
    for(int y=-inside;y<=inside && cy+y<b.y+b.h-4;++y) {
        const int half=int(sqrtf(float(inside*inside-y*y)));
        d.fillRect(cx-half,cy+y,2*half+1,1,t.card);
    }
    for(int tick=0;tick<=20;++tick) {
        const float f=float(tick)/20,angle=(135+270*f)*radians;
        const int inner=tick%5==0?r-42:r-34;
        dialStroke(d,cx+int(cosf(angle)*(r-25)),cy+int(sinf(angle)*(r-25)),cx+int(cosf(angle)*inner),cy+int(sinf(angle)*inner),1,t.primaryText);
        if(tick%5==0) {
            const float tickValue=dial.low+f*(dial.high-dial.low),magnitude=fabsf(tickValue);
            const String text=magnitude>=1000000?String(tickValue/1000000,1)+"M":magnitude>=1000?String(tickValue/1000,magnitude<10000?1:0)+"k":String(tickValue,strcmp(dial.unit,"V")==0?1:0);
            d.setTextSize(3);int16_t x,y;uint16_t w,h;d.getTextBounds(text.c_str(),0,0,&x,&y,&w,&h);
            const int labelX=cx+int(cosf(angle)*(r-57))-(w+1)/2,labelY=cy+int(sinf(angle)*(r-57))-h/2;
            d.drawText(text.c_str(),labelX,labelY,t.primaryText,3);
            d.drawText(text.c_str(),labelX+1,labelY,t.primaryText,3);
        }
    }
    const uint16_t colour=available?UiTheme::reading(DriveDials::color(DriveDials::band(dial,value))):t.secondaryText;
    if(available) {
        const float angle=(135+270*DriveDials::fraction(dial,value))*radians;
        const int px=cx+int(cosf(angle)*(r-31)),py=cy+int(sinf(angle)*(r-31));
        dialStroke(d,cx,cy,px,py,3,t.primaryText);
        d.fillCircle(cx,cy,9,colour);
    }
    const int readingWidth=cx-r-b.x-28;
    d.fillRect(b.x+6,b.y+34,cx-r-b.x-14,b.h-42,t.card);
    const String text=available?String(value,unsigned(dial.decimals)):String("--");
    int width=0,height=0;
    if(!drawRoundedValue(d,text.c_str(),b.x+16,b.y+62,readingWidth,78,width,height,colour))
        drawFittedText(d,text.c_str(),{int16_t(b.x+16),int16_t(b.y+62),int16_t(readingWidth),78},colour,4);
    drawFittedText(d,dial.unit,{int16_t(b.x+20),int16_t(b.y+145),int16_t(readingWidth-4),30},t.secondaryText,2);
    if(!available) drawFittedText(d,"NO DATA",{int16_t(b.x+20),int16_t(b.y+175),int16_t(readingWidth-4),24},t.secondaryText,1);
}
void UiWidgets::drawButton(DisplayManager& d,const char* label,Bounds b,bool pressed,bool selected) {
    uint16_t bg=pressed?t.active:t.card;
    d.fillRoundRect(b.x,b.y,b.w,b.h,10,selected?t.active:t.border);
    d.fillRoundRect(b.x+1,b.y+1,b.w-2,b.h-2,9,bg);
    d.setTextSize(UiConfig::BodyFontScale);
    int16_t x,y; uint16_t w,h; d.getTextBounds(label,0,0,&x,&y,&w,&h);
    d.drawText(label,b.x+(b.w-w)/2,b.y+(b.h-h)/2,pressed?t.background:t.primaryText,UiConfig::BodyFontScale);
}
void UiWidgets::drawProgressBar(DisplayManager& d,ProgressState p,Bounds b) {
    float f=isfinite(p.fraction)?p.fraction:0;
    f=f<0?0:(f>1?1:f);
    d.fillRect(b.x,b.y,b.w,b.h,t.card); d.drawRect(b.x,b.y,b.w,b.h,t.border);
    if (b.w>4 && b.h>4) d.fillRect(b.x+2,b.y+2,int((b.w-4)*f),b.h-4,color(p.status));
}
void UiWidgets::drawConnectionIndicator(DisplayManager& d,ConnectionState s,Bounds b) {
    d.fillRect(b.x,b.y,b.w,b.h,t.card);
    d.fillRect(b.x+8,b.y+12,12,12,s==ConnectionState::Connected?t.success:s==ConnectionState::Connecting?t.warning:t.secondaryText);
    d.drawText(s==ConnectionState::Connected?"CONNECTED":s==ConnectionState::Connecting?"CONNECTING":"DISCONNECTED",b.x+32,b.y+10,t.primaryText,2);
}
void UiWidgets::drawMessageBox(DisplayManager& d,const char* title,const char* message,Bounds b,StatusState s) {
    drawCard(d,title,b); d.drawRect(b.x,b.y,b.w,b.h,color(s));
    d.drawText(message,b.x+12,b.y+38,t.primaryText,2);
}
