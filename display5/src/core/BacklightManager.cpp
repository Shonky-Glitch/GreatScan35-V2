#include "core/BacklightManager.h"
#include "core/BoardIo.h"
#include "BoardConfig.h"
bool BacklightManager::begin(BoardIo& io) { io_=&io; return setBacklightPercent(0); }
bool BacklightManager::setBacklightPercent(int percent) {
    percent = percent<0 ? 0 : (percent>100 ? 100 : percent);
    if (!io_ || !io_->write(BoardConfig::Backlight,percent>0)) return false;
    requested_=percent;
    return true;
}
