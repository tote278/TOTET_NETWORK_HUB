#include "engine.h"
#include "lan_camera.h"
#include "esp_jpeg_dec.h"
#include "esp_timer.h"
#include "dl_detect_espdet_postprocessor.hpp"
#include "dl_detect_pico_postprocessor.hpp"
#include "hand_gesture_cls_postprocessor.hpp"
#include "cv.h"
extern "C" {
#include "qr_safe.h"
}
static quirc *scanner;
static int qr_w,qr_h;
#include <memory>

extern "C" const char totet_face[];
static std::unique_ptr<dl::Model> model;
static std::unique_ptr<dl::image::ImagePreprocessor> pre;
static std::unique_ptr<dl::detect::DetectPostprocessor> post;
static std::unique_ptr<dl::cls::HandGestureClsPostprocessor> gesture;
static uint8_t *rgb;
static cv_state_t cv;
// ESP-DL builds many small STL objects before allocating its PSRAM tensor arena.
// Route only the constructing task's C++ allocations through the external heap.
// ESP-IDF free() handles both heaps, including during model destruction.
static thread_local bool building_model;
extern "C" void *__real__Znwj(size_t size);
extern "C" void *__wrap__Znwj(size_t size)
{
    if (building_model) {
        void *p = heap_caps_malloc(size ? size : 1, MALLOC_CAP_SPIRAM | MALLOC_CAP_8BIT);
        if (p) return p;
    }
    return __real__Znwj(size);
}

class ModelAllocationScope {
public:
    ModelAllocationScope() { building_model = true; }
    ~ModelAllocationScope() { building_model = false; }
};

static int active;
static size_t rgb_capacity;
void engine_unload()
{
    if(scanner){quirc_destroy(scanner);scanner=nullptr;qr_w=qr_h=0;}
    gesture.reset();
    post.reset();
    pre.reset();
    model.reset();
    free(rgb);
    rgb=nullptr;
    active=NONE;
    cv={};
}

static bool init(int type, const char *ram, size_t capacity)
{
    if (type==active && rgb_capacity == capacity) return true;
    engine_unload();
    if (type>=PERSON && type<=GESTURE && !ram) return false;
    if (heap_caps_get_largest_free_block(MALLOC_CAP_SPIRAM|MALLOC_CAP_8BIT) < capacity ||
        heap_caps_get_free_size(MALLOC_CAP_SPIRAM|MALLOC_CAP_8BIT) < capacity + 2*1024*1024) return false;
    rgb_capacity=capacity;
    rgb=(uint8_t *)heap_caps_aligned_alloc(16,capacity,MALLOC_CAP_SPIRAM|MALLOC_CAP_8BIT);
    if (!rgb) return false;
    if(type==QR){
        scanner=vision_qr_new();
        if(!scanner){engine_unload();return false;}
    }
    if (type>=FACE && type<=GESTURE) {
        ModelAllocationScope model_allocations;
        model.reset(new dl::Model(type==FACE?totet_face:ram, fbs::MODEL_LOCATION_IN_FLASH_RODATA,
                                  0,dl::MEMORY_MANAGER_GREEDY,nullptr,false));
        if(model->get_inputs().empty()) {engine_unload();return false;}
        model->minimize();
        if(type==GESTURE){
            pre.reset(new dl::image::ImagePreprocessor(model.get(),{123.675f,116.28f,103.53f},{58.395f,57.12f,57.375f}));
            gesture.reset(new dl::cls::HandGestureClsPostprocessor(model.get(),1,0.f,true));
        } else {
            float k=type==PERSON?1.f:255.f;
            pre.reset(new dl::image::ImagePreprocessor(model.get(),{0,0,0},{k,k,k}));
            std::vector<dl::detect::anchor_point_stage_t> stages={{8,8,4,4},{16,16,8,8},{32,32,16,16}};
            if (type==PERSON)
                post.reset(new dl::detect::PicoPostprocessor(model.get(),pre.get(),.5f,.45f,8,stages));
            else {
                pre->enable_letterbox({114,114,114});
                post.reset(new dl::detect::ESPDetPostProcessor(model.get(),pre.get(),.5f,.45f,8,stages));
            }
        }
    }
    active=type;
    return true;
}

bool engine_run(const selection_t *s,const char *ram,uint8_t *jpeg,int length,int width,int height,result_t *out)
{
    if (width<=0 || width>LAN_WIDTH || height<=0 || height>LAN_HEIGHT ||
        !init(s->type,ram,(size_t)width*height*3)) return false;
    int64_t start=esp_timer_get_time();
    jpeg_dec_config_t cfg={};
    cfg.output_type=JPEG_PIXEL_FORMAT_RGB888;
    jpeg_dec_handle_t dec=nullptr;
    if(jpeg_dec_open(&cfg,&dec)) return false;
    jpeg_dec_header_info_t info={};
    jpeg_dec_io_t io={};
    io.inbuf=jpeg;io.inbuf_len=length;io.outbuf=rgb;
    int required=0;
    bool ok=!jpeg_dec_parse_header(dec,&io,&info) && info.width==width && info.height==height &&
            !jpeg_dec_get_outbuf_len(dec,&required) &&
            required>0 && (size_t)required<=rgb_capacity && !jpeg_dec_process(dec,&io);
    jpeg_dec_close(dec);
    if(!ok) return false;
    int x=s->x*width/100,y=s->y*height/100,w=s->w*width/100,h=s->h*height/100;
    if (s->type==COLOR) { x=y=0;w=width;h=height; }
    for(int i=0;i<h;i++) memmove(rgb+3*i*w,rgb+3*((i+y)*width+x),w*3);
    dl::image::img_t img={rgb,(uint16_t)w,(uint16_t)h,dl::image::DL_IMAGE_PIX_TYPE_RGB888};
    if(s->art) pixel_art(rgb,w,h,s->art,out->pixel);
    if(pre) pre->preprocess(img);
    auto t=esp_timer_get_time();
    if (model) model->run();
    else if(scanner){
        if(w!=qr_w || h!=qr_h){
            if(quirc_resize(scanner,w,h)<0)return false;
            qr_w=w;qr_h=h;
        }
        uint8_t *gray=quirc_begin(scanner,nullptr,nullptr);
        for(int i=0;i<w*h;i++)gray[i]=(77*rgb[3*i]+150*rgb[3*i+1]+29*rgb[3*i+2])>>8;
        quirc_end(scanner);
        for(int i=0;i<quirc_count(scanner) && i<8;i++){
            quirc_code code;
            quirc_extract(scanner,i,&code);
            box_t b={w,h,0,0,0,0,"QR"};
            for(auto p:code.corners){
                b.x=std::min(b.x,p.x);b.y=std::min(b.y,p.y);
                b.x2=std::max(b.x2,p.x);b.y2=std::max(b.y2,p.y);
            }
            out->boxes[out->count++]=b;
        }
    }else cv_detect(&cv,rgb,w,h,s,out);
    auto u=esp_timer_get_time();
    if(post){
        post->set_score_thr(s->score*.01f);
        post->set_nms_thr(s->nms*.01f);
        post->clear_result();
        post->postprocess();
        const char *labels[]={"face","person","cat","dog","hand"};
        for(const auto &r:post->get_result(w,h)){
            if(out->count>=8 || r.box.size()<4) break;
            out->boxes[out->count++]={r.box[0],r.box[1],r.box[2],r.box[3],r.category,r.score,labels[s->type-FACE]};
        }
    }else if(gesture){
        auto top=gesture->postprocess();
        if(!top.empty() && top[0].score>=s->score*.01f)
            out->boxes[out->count++]={0,0,w-1,h-1,0,top[0].score,top[0].cat_name};
    }
    for(int i=0;i<out->count;i++){
        auto &b=out->boxes[i];
        b.x+=x;b.x2+=x;b.y+=y;b.y2+=y;
    }
    out->pre=t-start;out->run=u-t;out->post=esp_timer_get_time()-u;
    return true;
}
