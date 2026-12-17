#include <cassert>
#include "core/DisplayManager.h"
#include "ui/UiWidgets.h"
#include "ui/DriveDials.h"

int main() {
    const Bounds card{16,64,320,117};
    for(const auto* value:{"182567.3","-123.45","99999999.9","--"}) {
        DisplayManager display;
        UiWidgets::drawValueCard(display,"READING",value,"km",card);
        assert(display.pixelLeft>=card.x && display.pixelRight<card.x+card.w);
        assert(display.pixelTop>=card.y && display.pixelBottom<card.y+card.h);
        const auto& units=display.textDraws.back();
        assert(units.text=="km" && units.x>display.pixelRight);
        assert(units.x+SmoothText::measure(units.text.c_str(),units.scale).width<=card.x+card.w-6);
    }
    DisplayManager vin;
    UiWidgets::drawValueCard(vin,"VIN / LAST READ","MPBUMFF50GX123456","",card);
    const auto& value=vin.textDraws.back();
    assert(value.text=="MPBUMFF50GX123456" && value.scale>=3);
    assert(value.x>=card.x+6 && value.x+SmoothText::measure(value.text.c_str(),value.scale).width<=card.x+card.w-6);

    DisplayManager footer;
    const Bounds footerBounds{16,464,752,52};
    UiWidgets::drawFittedText(footer,"No acknowledgement; check result before retrying the request on the connected Autosport",footerBounds,0xffff);
    const auto& fitted=footer.textDraws.back();
    assert(fitted.text.substr(fitted.text.size()-3)=="...");
    const auto fittedExtent=SmoothText::measure(fitted.text.c_str(),fitted.scale);
    assert(fitted.x+fittedExtent.width<=footerBounds.x+footerBounds.w);
    assert(fitted.y>=footerBounds.y && fitted.y+fittedExtent.height<=footerBounds.y+footerBounds.h);
    const auto before=footer.textDraws.size();
    UiWidgets::drawFittedText(footer,"Too narrow",{0,0,12,24},0xffff);
    assert(footer.textDraws.size()==before);
    const Bounds dialBounds{16,64,488,210};
    DashboardFeatures::Settings warningSettings;DriveDials::Settings dialSettings;
    for(bool available:{false,true}) {
        DisplayManager dial;
        UiWidgets::drawDialCard(dial,DriveDials::at(3,warningSettings,dialSettings),12.6f,available,dialBounds);
        assert(dial.pixelLeft>=dialBounds.x && dial.pixelRight<dialBounds.x+dialBounds.w);
        assert(dial.pixelTop>=dialBounds.y && dial.pixelBottom<dialBounds.y+dialBounds.h);
        for(const auto& text:dial.textDraws) {
            const auto extent=SmoothText::measure(text.text.c_str(),text.scale);
            assert(text.x>=dialBounds.x && text.x+extent.width<=dialBounds.x+dialBounds.w);
            assert(text.y>=dialBounds.y && text.y+extent.height<=dialBounds.y+dialBounds.h);
        }
    }
    for(int field=0;field<Telemetry::Count;++field) if(DashboardFeatures::graphable(Telemetry::Field(field))) {
        for(float raw:{0.0f,12345.0f,-12345.0f}) {
            const auto spec=DriveDials::forField(Telemetry::Field(field),warningSettings,dialSettings,raw);
            DisplayManager rendered;
            UiWidgets::drawDialCard(rendered,spec,raw*spec.valueScale,true,dialBounds);
            assert(rendered.pixelLeft>=dialBounds.x && rendered.pixelRight<dialBounds.x+dialBounds.w);
            assert(rendered.pixelTop>=dialBounds.y && rendered.pixelBottom<dialBounds.y+dialBounds.h);
            for(const auto& text:rendered.textDraws) {
                const auto extent=SmoothText::measure(text.text.c_str(),text.scale);
                assert(text.x>=dialBounds.x && text.x+extent.width<=dialBounds.x+dialBounds.w);
                assert(text.y>=dialBounds.y && text.y+extent.height<=dialBounds.y+dialBounds.h);
            }
        }
    }
    puts("5B widget tests passed: long readings, units, full-size VIN and fitted footer text stay within their cards.");
}
