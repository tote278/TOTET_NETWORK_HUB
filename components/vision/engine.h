#pragma once
#include <stdint.h>
#include <stdbool.h>
#ifdef __cplusplus
extern "C" {
#endif
enum { NONE, MOTION, COLOR, FACE, PERSON, CAT, DOG, HAND, GESTURE, QR, BLOB, MODEL_COUNT };
typedef struct {int type,score,nms,x,y,w,h,art;} selection_t;
typedef struct {int x,y,x2,y2,id; float confidence; const char *label;} box_t;
typedef struct {uint32_t seq,pre,run,post,total; int count; int rgb[3],hsv[3],track; uint8_t pixel[32]; box_t boxes[8];} result_t;
void engine_unload(void);
bool engine_run(const selection_t *s, const char *ram, uint8_t *jpeg, int length, int width, int height, result_t *out);
#ifdef __cplusplus
}
#endif
