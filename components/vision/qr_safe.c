// ESpressif quirc 1.2.0~1 calls memcpy(image, q->image, 0) on first resize.
// Give that zero-length source a valid allocation. quirc owns and frees it.
#include <stdlib.h>
#ifndef QUIRC_FLOAT_TYPE
#define QUIRC_FLOAT_TYPE float
#endif
#include "quirc_internal.h"
#include "qr_safe.h"

struct quirc *vision_qr_new(void)
{
    struct quirc *q=quirc_new();
    if(q && !q->image){
        q->image=calloc(1,1);
        if(!q->image){quirc_destroy(q);return NULL;}
    }
    return q;
}
