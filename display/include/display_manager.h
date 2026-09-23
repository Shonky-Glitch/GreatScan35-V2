#pragma once

#include <TFT_eSPI.h>

class DisplayManager {
 public:
  void begin();
  TFT_eSPI& graphics();

 private:
  TFT_eSPI tft_;
};
