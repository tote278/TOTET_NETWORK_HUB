#include "rgb_model.h"
#include <string.h>

bool rgb_request_valid(const rgb_request_t *r)
{
    return r->mode<=RGB_RAINBOW && r->brightness<=100 &&
        (r->mode==RGB_OFF || (r->seconds>=5 && r->seconds<=3600));
}

bool rgb_render(const rgb_request_t *r,uint64_t ms,uint8_t out[3])
{
    memset(out,0,3);
    if (!r->mode || ms>=(uint64_t)r->seconds*1000) return false;
    uint32_t envelope=1000;
    if (r->mode==RGB_BLINK && ms%1000>=500) envelope=0;
    if (r->mode==RGB_BREATHE) {
        const unsigned phase=ms%3000;
        envelope=(phase<=1500 ? phase : 3000-phase)*1000/1500;
    }
    uint8_t col[3];
    memcpy(col,r->color,3);
    if (r->mode==RGB_RAINBOW) {
        const unsigned wheel=ms%3000;
        const unsigned from=wheel/1000, to=(from+1)%3, mix=wheel%1000;
        memset(col,0,3);
        col[from]=(1000-mix)*255/1000;
        col[to]=mix*255/1000;
    }
    for (unsigned i=0;i<3;++i) out[i]=col[i]*r->brightness*envelope/100000;
    return true;
}
