#pragma once
#include "display_model.h"

bool screenBegin();
void screenShow(const ScreenFrame &frame,const Orientation &orientation,uint8_t brightness,bool power);
void renderEffect(ScreenFrame &screen,uint8_t mode,uint32_t step);
