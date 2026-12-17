#pragma once
class TouchInput {
public:
 void sample(int x,int y,bool pressed) { previous_=pressed_; pressed_=pressed; x_=x; y_=y; }
 bool justPressed() const { return pressed_ && !previous_; }
 bool justReleased() const { return !pressed_ && previous_; }
 bool isPressed() const { return pressed_; }
 int x() const { return x_; } int y() const { return y_; }
private: bool pressed_=false,previous_=false; int x_=0,y_=0;
};
