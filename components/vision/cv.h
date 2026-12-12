#pragma once
#include "engine.h"
typedef struct {uint8_t prev[1200], mask[1200]; uint16_t queue[1200]; int target[3],cx,cy,lost,track; bool ready;} cv_state_t;
#ifdef __cplusplus
extern "C" {
#endif
void pixel_art(const uint8_t *,int,int,int,uint8_t *);
void cv_detect(cv_state_t *,const uint8_t *,int,int,const selection_t *,result_t *);
#ifdef __cplusplus
}
#endif
