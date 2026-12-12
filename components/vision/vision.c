#include "vision.h"
#include "lan_camera.h"
#include "engine.h"
#include "display_master.h"
#include "esp_timer.h"
#include "usb/uvc_host.h"
#include "hal/usb_dwc_ll.h"
#include "mbedtls/sha256.h"
#include <stdatomic.h>
#include <string.h>
#include <stdio.h>

enum { FRAME=64*1024, MODES=32, RAM_RESERVE=96*1024, EXT_RESERVE=2*1024*1024 };
#define LOCK() xSemaphoreTake(lock,portMAX_DELAY)
#define UNLOCK() xSemaphoreGive(lock)
#define VISION_EXT (MALLOC_CAP_SPIRAM|MALLOC_CAP_8BIT)
#define IR (MALLOC_CAP_INTERNAL|MALLOC_CAP_8BIT)
static SemaphoreHandle_t lock;
static usb_host_client_handle_t client;
static usb_device_handle_t device;
static lan_camera_t bridge;
static bool lan_active, lan_stop, usb_stream;
static unsigned lan_failures, lan_pauses;
static const char *last_lan_error;
static unsigned model_heap_before, model_heap_after;
static atomic_uint dropped, errors;
static atomic_bool broken;
static struct {
    bool host,wanted,running,opening,ai_busy,ai_loaded,led;
    unsigned addr,mode_addr,vid,pid,usb,uvc,ma,tries,revision,frames,seq,bytes,ai_bytes,failures;
    unsigned width,height,interval,model_id,upload_id,received,ai_runs;
    int64_t timestamp,started,last_ai,ai_begin,busy_us;
    char manufacturer[32],product[48];
    size_t count;
    uvc_host_frame_info_t (*modes)[MODES];
    const char *state;
    selection_t selection;
    result_t result;
    uint8_t *latest,*matched,*work;
    char *ram;
} v;
static const struct {unsigned size;uint8_t digest[32];} pinned[MODEL_COUNT]={
#include "pinned.inc"
};
static int64_t now(void){return esp_timer_get_time();}
// All log entries use static labels. No USB strings, image data or credentials.
enum { USB_LOG_CAP = 16 };
typedef struct {
    const char *stage;
    esp_err_t result;
    uint32_t at_ms;
    unsigned value;
} usb_log_entry_t;
static usb_log_entry_t usb_log[USB_LOG_CAP];
static unsigned usb_log_sequence;
static void usb_log_locked(const char *stage, esp_err_t result, unsigned value){
    usb_log[usb_log_sequence++ % USB_LOG_CAP] = (usb_log_entry_t){stage,result,(uint32_t)(now()/1000),value};
}
static void usb_note(const char *stage, esp_err_t result, unsigned value){
    LOCK();
    usb_log_locked(stage,result,value);
    UNLOCK();
}
static bool budget(size_t extra){
    return heap_caps_get_free_size(IR)>RAM_RESERVE && heap_caps_get_free_size(VISION_EXT)>EXT_RESERVE+extra;
}
static void clear_result(void){
    v.revision++; v.ai_runs=0;v.ai_begin=now();v.busy_us=0;v.ai_bytes=0; v.result=(result_t){0};v.last_ai=0;
}
static void invalidate(void){
    v.running=false;v.bytes=0;clear_result();
}
static void copy_usb(char *out,size_t cap,const usb_str_desc_t *str){
    unsigned n=0;
    if(str && str->bLength>=2) for(;n+1<cap && n<(str->bLength-2u)/2;n++){
        uint16_t c=str->wData[n];out[n]=c>=32&&c<127?c:'?';
    }
    out[n]=0;
}
static void device_event(const usb_host_client_event_msg_t *event,void *ctx){
    if(event->event==USB_HOST_CLIENT_EVENT_DEV_GONE){
        if(device!=event->dev_gone.dev_hdl)return;
        LOCK();
        usb_log_locked("device_gone",ESP_OK,v.addr);
        v.addr=v.mode_addr=v.count=0;
        if(!lan_active){v.tries=0;v.state="offline";invalidate();}
        v.product[0]=v.manufacturer[0]=0;v.vid=v.pid=v.usb=v.uvc=v.ma=0;
        UNLOCK();
        usb_host_device_close(client,device);device=NULL;
        return;
    }
    if(device || event->event!=USB_HOST_CLIENT_EVENT_NEW_DEV)return;
    unsigned addr=event->new_dev.address;
    esp_err_t error=usb_host_device_open(client,addr,&device);
    usb_note("new_device_open",error,addr);
    if(error!=ESP_OK)return;
    const usb_device_desc_t *d=NULL;
    const usb_config_desc_t *cfg=NULL;
    usb_device_info_t info={0};
    error=usb_host_get_device_descriptor(device,&d);
    if(error==ESP_OK)error=usb_host_get_active_config_descriptor(device,&cfg);
    if(error==ESP_OK)error=usb_host_device_info(device,&info);
    if(error!=ESP_OK){
        LOCK();
        usb_log_locked("descriptor_read",error,addr);
        if(!lan_active)v.state="descriptor_error";
        UNLOCK();
        errors++;
        usb_host_device_close(client,device);
        device=NULL;
        return;
    }
    unsigned uvc=0;
    bool control=false;
    const uint8_t *p=(const uint8_t*)cfg;
    for(unsigned off=0;off+2<=cfg->wTotalLength;){
        const uint8_t *q=p+off;
        if(q[0]<2 || off+q[0]>cfg->wTotalLength)break;
        if(q[1]==4 && q[0]>=9)control=q[5]==14 && q[6]==1;
        if(control && q[1]==0x24 && q[0]>=5 && q[2]==1)uvc=q[3]+256*q[4];
        off+=q[0];
    }
    LOCK();
    v.addr=addr;v.vid=d->idVendor;v.pid=d->idProduct;v.uvc=uvc;v.ma=2*cfg->bMaxPower;
    v.usb=info.speed==USB_SPEED_FULL?12:0;
    copy_usb(v.manufacturer,sizeof(v.manufacturer),info.str_desc_manufacturer);
    copy_usb(v.product,sizeof(v.product),info.str_desc_product);
    const char *kind=uvc?"connected":"no_uvc";
    if(!lan_active)v.state=kind;
    usb_log_locked(kind,ESP_OK,addr);
    UNLOCK();
}
static void uvc_event(const uvc_host_driver_event_data_t *event,void *ctx){
    if(event->type!=UVC_HOST_DRIVER_EVENT_DEVICE_CONNECTED || event->device_connected.uvc_stream_index)return;
    unsigned addr=event->device_connected.dev_addr;
    size_t count=MODES;
    LOCK();
    memset(v.modes,0,sizeof(*v.modes));
    v.count=0;
    esp_err_t result=uvc_host_get_frame_list(addr,0,v.modes,&count);
    usb_log_locked("uvc_modes",result,result==ESP_OK?count:0);
    if(result==ESP_OK){
        v.mode_addr=addr;v.count=count<MODES?count:MODES;
    }
    UNLOCK();
}
static bool supported(unsigned w,unsigned h,unsigned dt){
    if(!v.addr || v.addr!=v.mode_addr || !v.usb || dt<666666 || dt>10000000 ||
       !((w==160&&h==120)||(w==320&&h==240)))return false;
    for(int i=0;i<v.count;i++){
        const uvc_host_frame_info_t *m=&(*v.modes)[i];
        if(m->format!=UVC_VS_FORMAT_MJPEG || m->h_res!=w || m->v_res!=h)continue;
        if(dt==m->default_interval)return true;
        if(!m->interval_type && dt>=m->interval_min && dt<=m->interval_max &&
            (!m->interval_step || (dt-m->interval_min)%m->interval_step==0))return true;
        for(unsigned k=0;k<m->interval_type && k<CONFIG_UVC_INTERVAL_ARRAY_SIZE;k++)
            if(m->interval[k]==dt)return true;
    }
    return false;
}
static bool capture(const uvc_host_frame_t *f,void *ctx){
    size_t n=f->data_len;
    if(n<4 || n>FRAME || n>f->data_buffer_len || f->data[0]!=255 || f->data[1]!=216 ||
       f->data[n-2]!=255 || f->data[n-1]!=217 || !xSemaphoreTake(lock,0)){dropped++;return true;}
    if(v.running && v.wanted && v.latest){
        memcpy(v.latest,f->data,n);
        v.bytes=n;v.frames++;v.seq++;v.timestamp=now();
        if(v.frames>8 && now()-v.started>10000000)v.tries=0;
    }
    UNLOCK();
    return true;
}
static void transfer(const uvc_host_stream_event_data_t *event,void *ctx){
    if(event->type==UVC_HOST_DEVICE_DISCONNECTED)broken=true;
    else if(event->type==UVC_HOST_TRANSFER_ERROR)errors++;
    else dropped++;
}
static void usb_task(void *unused){
    ulTaskNotifyTake(pdTRUE,portMAX_DELAY);
    for(;;){
        uint32_t flags=0;
        esp_err_t result=usb_host_lib_handle_events(portMAX_DELAY,&flags);
        if(result!=ESP_OK){
            usb_note("host_events",result,flags);
            vTaskDelay(pdMS_TO_TICKS(250));
        }
    }
}
static void camera_task(void *unused){
    usb_host_config_t cfg={.intr_flags=ESP_INTR_FLAG_LEVEL1};
    usb_host_client_config_t observer={.max_num_event_msg=5,.async.client_event_callback=device_event};
    uvc_host_driver_config_t u={.driver_task_stack_size=5120,.driver_task_priority=4,.xCoreID=1,
         .create_background_task=true,.event_cb=uvc_event};
    // Dispatch enumeration only after both clients are registered.
    TaskHandle_t daemon=NULL;
    esp_err_t result=usb_host_install(&cfg);
    bool installed=result==ESP_OK;
    usb_note("host_install_internal_phy",result,0);
    if(installed){
        result=xTaskCreate(usb_task,"usb",4096,NULL,4,&daemon)==pdPASS?ESP_OK:ESP_ERR_NO_MEM;
        usb_note("host_task",result,0);
    }
    if(result==ESP_OK){
        result=usb_host_client_register(&observer,&client);
        usb_note("observer_register",result,0);
    }
    if(result==ESP_OK){
        result=uvc_host_install(&u);
        usb_note("uvc_install",result,0);
    }
    if(result!=ESP_OK){
        if(client){usb_host_client_deregister(client);client=NULL;}
        if(daemon)vTaskDelete(daemon);
        esp_err_t cleanup=installed?usb_host_uninstall():ESP_OK;
        LOCK();
        usb_log_locked("init_cleanup",cleanup,0);
        v.state=cleanup==ESP_OK?"init_retry":"usb_init_failed";
        UNLOCK();
        vTaskDelete(NULL);
        return;
    }
    LOCK();v.host=true;v.state="waiting_usb";UNLOCK();
    xTaskNotifyGive(daemon);
    uvc_host_stream_hdl_t stream=NULL;
    int64_t retry=0;
    int previous_link=-1;
    for(;;){
        usb_host_client_handle_events(client,pdMS_TO_TICKS(50));
        // Read-only root-port status. Host port power is not a VBUS measurement.
        usb_dwc_dev_t *hw=USB_DWC_LL_GET_HW(0);
        bool attached=usb_dwc_ll_hprt_get_conn_status(hw);
        bool enabled=usb_dwc_ll_hprt_get_port_en(hw);
        int link=attached | (enabled << 1);
        LOCK();
        if(link!=previous_link){
            usb_log_locked(!attached?"port_no_attach":enabled?"port_enabled":"port_attach",ESP_OK,link);
            previous_link=link;
        }
        if(lan_active){UNLOCK();continue;}
        if(stream && (!v.wanted || !v.running || broken || !budget(0) ||
                   now()-(v.bytes?v.timestamp:v.started)>4000000)){
            v.opening=true;
            bool backoff=v.wanted && v.addr;
            invalidate();
            if(backoff){v.tries++;v.state="retry";retry=now()+(500000LL<<v.tries);}
            else if(v.addr)v.state="stopped";
            UNLOCK();
            if(!broken)uvc_host_stream_stop(stream);
            uvc_host_stream_close(stream);stream=NULL;broken=false;
            LOCK();v.opening=false;usb_stream=false;UNLOCK();
            continue;
        }
        if(!v.wanted && !v.ai_busy && v.latest){
            free(v.latest);free(v.matched);free(v.work);
            v.latest=v.matched=v.work=NULL;
        }
        if(v.tries>=3){v.wanted=false;v.led=false;v.selection.type=NONE;v.state="retry_limit";}
        if(stream || !v.wanted || now()<retry || !supported(v.width,v.height,v.interval)){UNLOCK();continue;}
        if(!budget(FRAME*6) || heap_caps_get_free_size(IR)<RAM_RESERVE+30000){
            v.wanted=false;v.state="reserve";UNLOCK();continue;
        }
        if(!v.latest){
            v.latest=heap_caps_malloc(FRAME,VISION_EXT);v.matched=heap_caps_malloc(FRAME,VISION_EXT);v.work=heap_caps_malloc(FRAME,VISION_EXT);
            if(!v.latest || !v.matched || !v.work){
                free(v.latest);free(v.matched);free(v.work);v.latest=v.matched=v.work=NULL;
                v.wanted=false;v.state="no_memory";UNLOCK();continue;
            }
        }
        v.opening=true;broken=false;
        uvc_host_stream_config_t config={
            .event_cb=transfer,.frame_cb=capture,.usb={.dev_addr=v.addr},
            .vs_format={.format=UVC_VS_FORMAT_MJPEG,.h_res=v.width,.v_res=v.height,.fps=10000000.f/v.interval},
            .advanced={.number_of_frame_buffers=3,.frame_size=FRAME,.frame_heap_caps=VISION_EXT,.number_of_urbs=3,.urb_size=4096}};
        UNLOCK();
        esp_err_t err=uvc_host_stream_open(&config,pdMS_TO_TICKS(1200),&stream);
        uvc_host_stream_format_t negotiated={0};
        if(!err)err=uvc_host_stream_format_get(stream,&negotiated);
        if(!err && (negotiated.format!=UVC_VS_FORMAT_MJPEG || negotiated.h_res!=config.vs_format.h_res ||
                    negotiated.v_res!=config.vs_format.v_res || negotiated.fps>15.1f))err=ESP_ERR_NOT_SUPPORTED;
        if(!err)err=uvc_host_stream_start(stream);
        if(err && stream){uvc_host_stream_close(stream);stream=NULL;}
        LOCK();v.opening=false;
        if(err){usb_log_locked("stream_open_start",err,v.tries+1);errors++;v.tries++;v.state="open_failed";retry=now()+(500000LL<<v.tries);}
        else {usb_stream=true;v.state="stream";v.started=now();v.frames=v.ai_runs=0;v.running=true;}
        UNLOCK();
    }
}

// One producer owns ingress. Only the newest complete frame is published.
static void network_task(void *unused)
{
    uint8_t *incoming = unused;
    for (;;) {
        LOCK();
        bool stop = lan_stop;
        unsigned fps = bridge.fps;
        UNLOCK();
        if (stop) break;
        int64_t start = now();
        size_t length = 0;
        // Never allocate an HTTP client below reserve. Model setup can briefly
        // occupy internal memory. Keep the current frame only while it is fresh.
        bool ready = budget(0);
        if (!ready) {
            LOCK();
            bool pause = v.running && v.ai_busy && now()-v.timestamp < 2000000;
            if (pause) lan_pauses++;
            UNLOCK();
            if (pause) {
                vTaskDelay(pdMS_TO_TICKS(50));
                continue;
            }
        }
        const char *error = ready ? lan_camera_read(&bridge,incoming,&length) : "lan_memory";
        LOCK();
        if (!lan_stop && length && !error) {
            if (!v.running) { v.started=now(); v.frames=0; v.running=true; }
            uint8_t *old=v.latest;
            v.latest=incoming;
            incoming=old;
            v.timestamp=now();
            v.bytes=length;
            v.frames++;
            v.seq++;
            if (!v.failures && strcmp(v.state,"ai_reserve")) v.state="stream";
        } else if (!lan_stop && (error || !v.running || now()-v.timestamp>2000000)) {
            if (error) {
                lan_failures++;
                last_lan_error=error;
            }
            if (v.running) {
                invalidate();
                v.selection.type=NONE;
                v.led=false;
            }
            v.state=error ? error : "lan_wait";
        }
        UNLOCK();
        int64_t wait=(error ? 750000 : 1000000/fps)-(now()-start);
        vTaskDelay(wait>10000 ? pdMS_TO_TICKS(wait/1000) : 1);
    }
    free(incoming);
    for (;;) {
        LOCK();
        if (!v.ai_busy) break;
        UNLOCK();
        vTaskDelay(pdMS_TO_TICKS(25));
    }
    free(v.latest);free(v.work);free(v.matched);
    v.latest=v.work=v.matched=NULL;
    memset(&bridge,0,sizeof(bridge));
    lan_active=false;
    v.state=v.host ? (v.addr ? "connected" : "waiting_usb") : NULL;
    UNLOCK();
    vTaskDelete(NULL);
}

static unsigned dwell_ms=900,cooldown_ms=5000,action,gesture_id,art;
static unsigned fires;
static const char *gestures[]={"one","two","three","four","five","like","ok","call","dislike"};
static void automate(const result_t *r,unsigned type,unsigned rev){
    static unsigned generation;
    static int64_t since,last;
    static const char *previous="";
    static bool latched;
    if(generation!=rev){generation=rev;previous="";since=0;latched=false;}
    const char *label=r->count?r->boxes[0].label:"";
    if(type==GESTURE && r->count && r->boxes[0].confidence<.8f)label="";
    if(strcmp(label,previous)){previous=label;since=now();latched=false;}
    if(!v.led || now()-last<cooldown_ms*1000LL)return;
    uint8_t msg[35]={IOT_CONFIG_VISION,0,5};
    int len=3,cmd=TOTET_UART_IOT_CONFIG;
    if(art){
        msg[1]=1;msg[2]=2;memcpy(msg+3,r->pixel,32);len=35;
    }else{
        if(!*label || latched || now()-since<dwell_ms*1000LL)return;
        if(type==GESTURE && (strcmp(label,gestures[gesture_id]) || r->boxes[0].confidence<.8f))return;
        if(type==GESTURE && action){
            static const uint8_t games[]={0,IOT_GAME_MENU,IOT_GAME_TRAIL,IOT_GAME_PADDLE,IOT_GAME_PAUSE,IOT_GAME_EXIT};
            if(action<=5){
                msg[0]=games[action];msg[1]=(action==2||action==3);len=2;cmd=TOTET_UART_GAME_COMMAND;
            }else{
                cmd=action==6?TOTET_UART_SET_MODE:TOTET_UART_SET_BRIGHTNESS;
                msg[0]=action==6?DISPLAY_SINE:6;len=1;
            }
        }else if(type==PERSON)
            len+=snprintf((char*)msg+3,32,"HELLO %d",r->count);
        else len+=snprintf((char*)msg+3,32,"%s",label);
    }
    if(display_master_queue(cmd,msg,len)==ESP_OK){latched=true;last=now();fires++;}
}
static void infer_task(void *unused){
    unsigned rev=0,last=0;
    for(;;){
        vTaskDelay(pdMS_TO_TICKS(50));
        LOCK();
        if((rev!=v.revision || !v.running || !v.selection.type || !budget(0)) && v.ai_loaded){
            v.ai_busy=true;UNLOCK();engine_unload();LOCK();
            v.ai_loaded=false;v.ai_busy=false;
        }
        if(!v.running || !v.selection.type || !v.bytes || last==v.seq){UNLOCK();continue;}
        if(!budget(v.ai_loaded?0:3*1024*1024) || (!v.ai_loaded && heap_caps_get_largest_free_block(VISION_EXT)<1800000)){
            v.state="ai_reserve";v.led=false;v.selection.type=NONE;clear_result();UNLOCK();continue;
        }
        bool loading = !v.ai_loaded;
        if (loading) model_heap_before=heap_caps_get_free_size(IR);
        v.ai_busy=true;rev=v.revision;last=v.seq;
        result_t r={.seq=last};
        selection_t cfg=v.selection;
        unsigned len=v.bytes,w=v.width,h=v.height;
        int64_t timestamp=v.timestamp;
        memcpy(v.work,v.latest,len);
        UNLOCK();
        int64_t start=now();
        bool ok=engine_run(&cfg,v.ram,v.work,len,w,h,&r);
        if(!ok)engine_unload();
        r.total=now()-timestamp;
        LOCK();
        if (loading) model_heap_after=heap_caps_get_free_size(IR);
        v.ai_busy=false;v.ai_loaded=ok;
        if(!ok){v.failures++;if(v.failures>=3){v.selection.type=NONE;v.led=false;v.state="decode_failed";clear_result();}}
        if(ok && v.running && v.revision==rev){
            v.busy_us+=now()-start;v.failures=0;v.result=r;v.ai_runs++;v.last_ai=now();
            uint8_t *swap=v.matched;v.matched=v.work;v.work=swap;v.ai_bytes=len;
            automate(&r,cfg.type,rev);
        }
        UNLOCK();
        // One core at low priority. Rest at least twice the measured work interval.
        int ms=(now()-start)/1000;
        vTaskDelay(pdMS_TO_TICKS(ms>100?2*ms:200));
    }
}
static int integer(const cJSON *obj,const char *key,int low,int high){
    const cJSON *value=cJSON_GetObjectItemCaseSensitive(obj,key);
    if(!cJSON_IsNumber(value) || value->valueint!=value->valuedouble ||
       value->valueint<low || value->valueint>high)return -1;
    return value->valueint;
}
static const char *network_start(const cJSON *b)
{
    const char *ip=cJSON_GetStringValue(cJSON_GetObjectItemCaseSensitive(b,"ip"));
    const char *key=cJSON_GetStringValue(cJSON_GetObjectItemCaseSensitive(b,"key"));
    int fps=integer(b,"fps",2,5);
    if (lan_active || usb_stream || v.opening || v.running || v.wanted || v.ai_busy ||
        (v.state && !strcmp(v.state,"starting"))) return "camera_busy";
    if (!ip || strlen(ip)>=sizeof(bridge.ip) || !lan_camera_peer(ip)) return "lan_route";
    if (!key || strlen(key)!=32 || strspn(key,"0123456789abcdef")!=32 || fps<2) return "lan_config";
    if (!budget(4*FRAME) || heap_caps_get_largest_free_block(VISION_EXT)<FRAME ||
        heap_caps_get_free_size(IR)<RAM_RESERVE+16384) return "lan_memory";
    if (!v.latest) v.latest=heap_caps_malloc(FRAME,VISION_EXT);
    if (!v.matched) v.matched=heap_caps_malloc(FRAME,VISION_EXT);
    if (!v.work) v.work=heap_caps_malloc(FRAME,VISION_EXT);
    uint8_t *incoming=heap_caps_malloc(FRAME,VISION_EXT);
    strcpy(bridge.ip,ip);
    strcpy(bridge.key,key);
    bridge.fps=fps;
    if (!incoming || !v.latest || !v.work || !v.matched ||
        xTaskCreatePinnedToCore(network_task,"camera_lan",6144,incoming,2,NULL,1)!=pdPASS) {
        free(incoming);free(v.latest);free(v.work);free(v.matched);
        v.latest=v.work=v.matched=NULL;
        memset(&bridge,0,sizeof(bridge));
        return "lan_memory";
    }
    lan_active=true;lan_stop=false;lan_failures=lan_pauses=0;
    last_lan_error=NULL;
    model_heap_before=model_heap_after=0;
    v.width=LAN_WIDTH;v.height=LAN_HEIGHT;
    v.failures=0;v.wanted=true;v.state="lan_wait";
    clear_result();
    return NULL;
}

bool vision_init(void){
    if(!lock)lock=xSemaphoreCreateMutex();
    return lock!=NULL;
}
static const char *probe_locked(const cJSON *body){
    if(!cJSON_IsTrue(cJSON_GetObjectItemCaseSensitive(body,"vbus_checked")))return "usb_vbus_unconfirmed";
    if(v.host)return NULL;
    if(v.state && strcmp(v.state,"init_retry")){
        return !strcmp(v.state,"starting") ? "usb_starting" : "usb_init_failed";
    }
    const size_t internal=heap_caps_get_free_size(IR);
    const size_t psram=heap_caps_get_free_size(VISION_EXT);
    if(internal<RAM_RESERVE+55000){
        usb_log_locked("probe_internal",ESP_ERR_NO_MEM,internal);
        return "usb_internal_reserve";
    }
    if(psram<=EXT_RESERVE+4000000){
        usb_log_locked("probe_psram",ESP_ERR_NO_MEM,psram);
        return "usb_psram_reserve";
    }
    if(!v.modes)v.modes=heap_caps_calloc(1,sizeof(*v.modes),VISION_EXT);
    if(!v.modes){
        usb_log_locked("mode_table",ESP_ERR_NO_MEM,sizeof(*v.modes));
        return "usb_mode_alloc";
    }
    if(xTaskCreatePinnedToCore(camera_task,"camera",5120,NULL,3,NULL,1)!=pdPASS){
        usb_log_locked("camera_task",ESP_ERR_NO_MEM,heap_caps_get_largest_free_block(IR));
        free(v.modes);
        v.modes=NULL;
        return "usb_task_alloc";
    }
    v.state="starting";
    return NULL;
}

static bool command(const cJSON *b,const char *op){
    if(!strcmp(op,"stop")){
        v.selection.type=NONE;v.wanted=false;v.led=false;v.tries=0;invalidate();
        if(lan_active)lan_stop=true;
        if(v.host || lan_active)v.state="stopped";
        return true;
    }
    if(!strcmp(op,"start")){
        unsigned w=integer(b,"width",160,320),h=integer(b,"height",120,240),dt=integer(b,"interval",666666,10000000);
        if(v.wanted || v.running || v.opening || !supported(w,h,dt))return false;
        v.width=w;v.height=h;v.interval=dt;v.wanted=true;v.tries=0;return true;
    }
    if(!strcmp(op,"ai_stop") || !strcmp(op,"unload")){
        v.selection.type=NONE;v.led=false;clear_result();
        if(!strcmp(op,"unload")){
            if(v.ai_busy || v.ai_loaded)return false;
            free(v.ram);v.ram=NULL;v.received=v.model_id=v.upload_id=0;
        }
        return true;
    }
    if(!strcmp(op,"upload")){
        int type=integer(b,"type",PERSON,GESTURE);
        if(type<0 || v.ai_busy || v.ai_loaded || v.selection.type || !budget(1000000))return false;
        free(v.ram);v.received=v.model_id=v.upload_id=0;
        v.ram=heap_caps_aligned_alloc(16,pinned[type].size,VISION_EXT);
        if(!v.ram)return false;
        v.upload_id=type;return true;
    }
    if(!strcmp(op,"ai")){
        selection_t s={integer(b,"type",1,MODEL_COUNT-1),integer(b,"score",1,99),integer(b,"nms",1,99),
            integer(b,"x",0,90),integer(b,"y",0,90),integer(b,"w",10,100),integer(b,"h",10,100),0};
        int mode=integer(b,"art",0,4);
        if(v.upload_id || !v.running || s.type<1 || (s.type>=PERSON && s.type<=GESTURE && v.model_id!=s.type) ||
           s.score<0 || s.nms<0 || s.x<0 || s.y<0 || s.w<0 || s.h<0 || s.x+s.w>100 || s.y+s.h>100 || mode<0)return false;
        static TaskHandle_t ai;
        if(!ai && xTaskCreatePinnedToCore(infer_task,"vision",12288,NULL,1,&ai,1)!=pdPASS)return false;
        clear_result();v.selection=s;v.failures=0;v.led=false;v.state="stream";art=mode;v.selection.art=mode;return true;
    }
    if(!strcmp(op,"rule")){
        v.led=false;
        if(cJSON_IsFalse(cJSON_GetObjectItemCaseSensitive(b,"enable")))return true;
        int dwell=integer(b,"dwell",500,10000),cool=integer(b,"cooldown",1000,60000);
        int a=integer(b,"action",0,7),g=integer(b,"gesture",0,8);
        if(!v.selection.type || !cJSON_IsTrue(cJSON_GetObjectItemCaseSensitive(b,"enable")) ||
           dwell<0 || cool<0 || a<0 || g<0)return false;
        dwell_ms=dwell;cooldown_ms=cool;action=a;gesture_id=g;v.led=true;clear_result();return true;
    }
    return false;
}
const char *vision_command(const cJSON *body){
    const char *op=cJSON_GetStringValue(cJSON_GetObjectItemCaseSensitive(body,"command"));
    if(!lock)return "vision_unavailable";
    if(!op)return "vision_missing_command";
    LOCK();
    const char *reason=NULL;
    if(!strcmp(op,"lan_start"))reason=network_start(body);
    else if(lan_active && (!strcmp(op,"probe") || !strcmp(op,"start")))reason="camera_busy";
    else if(!strcmp(op,"probe"))reason=probe_locked(body);
    else if(!strcmp(op,"start") && !v.addr)reason=v.host?"usb_no_descriptor":"usb_host_off";
    else if(!strcmp(op,"start") && !v.uvc)reason="usb_no_uvc";
    else if(!strcmp(op,"start") && (v.wanted || v.running || v.opening))reason="usb_stream_busy";
    else if(!command(body,op))reason=!strcmp(op,"start")?"usb_mode_unsupported":"vision_rejected";
    UNLOCK();
    return reason;
}
bool vision_chunk(httpd_req_t *req){
    if(!lock || !req->content_len || req->content_len>8192)return false;
    unsigned size=req->content_len,pos=0;
    uint8_t *buf=heap_caps_malloc(size,VISION_EXT);
    if(!buf)return false;
    while(pos<size){
        int n=httpd_req_recv(req,(char*)buf+pos,size-pos);
        if(n<=0){free(buf);return false;}
        pos+=n;
    }
    LOCK();
    unsigned id=v.upload_id;
    bool ok=id && size<=pinned[id].size-v.received;
    if(ok){
        memcpy(v.ram+v.received,buf,size);v.received+=size;
        if(v.received==pinned[id].size){
            uint8_t digest[32];v.upload_id=0;
            ok=!mbedtls_sha256((uint8_t *)v.ram,v.received,digest,0) && !memcmp(digest,pinned[id].digest,32);
            if(ok)v.model_id=id;
            else{free(v.ram);v.ram=NULL;v.received=0;}
        }
    }
    UNLOCK();free(buf);return ok;
}


static esp_err_t no_frame(httpd_req_t *req,const char *reason){
    httpd_resp_set_status(req,"503 Service Unavailable");
    return httpd_resp_sendstr(req,reason);
}
static atomic_bool sending;
static struct {httpd_req_t *req;uint8_t *data;size_t n;unsigned seq;} frame_job;
static void send_task(void *ctx){
    char header[16];
    snprintf(header,sizeof(header),"%u",frame_job.seq);
    httpd_resp_set_hdr(frame_job.req,"X-Frame-Id",header);
    httpd_resp_set_type(frame_job.req,"image/jpeg");
    httpd_resp_send(frame_job.req,(char*)frame_job.data,frame_job.n);
    httpd_req_async_handler_complete(frame_job.req);
    free(frame_job.data);sending=false;
    vTaskDelete(NULL);
}
esp_err_t vision_frame(httpd_req_t *req,bool overlay){
    if(!lock || atomic_exchange(&sending,true))return no_frame(req,"busy");
    LOCK();
    unsigned n=overlay?v.ai_bytes:v.bytes;
    frame_job.data=v.running && n && budget(FRAME)?heap_caps_malloc(n,VISION_EXT):NULL;
    if(frame_job.data){
        frame_job.seq=overlay?v.result.seq:v.seq;frame_job.n=n;
        memcpy(frame_job.data,overlay?v.matched:v.latest,n);
    }
    UNLOCK();
    if(!frame_job.data || httpd_req_async_handler_begin(req,&frame_job.req)!=ESP_OK){
        free(frame_job.data);sending=false;
        return no_frame(req,"no_frame");
    }
    if(xTaskCreate(send_task,"preview",4096,NULL,2,NULL)!=pdPASS){
        no_frame(frame_job.req,"reserve");
        httpd_req_async_handler_complete(frame_job.req);free(frame_job.data);sending=false;
    }
    return ESP_OK;
}
cJSON *vision_status(bool modes){
    cJSON *o=cJSON_CreateObject();
    if(!o || !lock)return o;
    LOCK();
#define NUM(k,x) cJSON_AddNumberToObject(o,k,(double)(x))
    cJSON_AddStringToObject(o,"state",v.state?v.state:"off");
    cJSON_AddStringToObject(o,"source",lan_active?"lan":"usb");
    NUM("lan_errors",lan_failures);NUM("ai_runs",v.ai_runs);
    NUM("lan_pauses",lan_pauses);
    NUM("model_heap_before",model_heap_before);NUM("model_heap_after",model_heap_after);
    cJSON_AddStringToObject(o,"last_lan_error",last_lan_error ? last_lan_error : "");
    cJSON_AddStringToObject(o,"manufacturer",v.manufacturer);
    cJSON_AddStringToObject(o,"product",v.product);
    NUM("host",v.host);NUM("wanted",v.wanted);NUM("running",v.running);NUM("connected",v.addr);
    NUM("vid",v.vid);NUM("pid",v.pid);NUM("uvc",v.uvc);NUM("mbps",v.usb);NUM("declared_ma",v.ma);
    NUM("seq",v.seq);NUM("bytes",v.bytes);NUM("timestamp_us",v.timestamp);NUM("drops",atomic_load(&dropped));
    NUM("usb_errors",atomic_load(&errors));NUM("retries",v.tries);NUM("width",v.width);NUM("height",v.height);
    NUM("ram_model",v.model_id);NUM("selected",v.selection.type);NUM("loaded",v.ai_loaded);NUM("busy",v.ai_busy);
    NUM("rule",v.led);NUM("fires",fires);NUM("internal",heap_caps_get_free_size(IR));NUM("largest",heap_caps_get_largest_free_block(IR));
    NUM("psram",heap_caps_get_free_size(VISION_EXT));
    double dt=v.running?(v.timestamp-v.started)/1e6:0;
    NUM("fps",dt>0 && v.frames>1?(v.frames-1)/dt:0);double adt=v.last_ai?(now()-v.ai_begin)/1e6:0;
    NUM("ai_fps",adt>0?v.ai_runs/adt:0);NUM("busy_pct",adt>0?v.busy_us/(adt*10000):0);
    result_t *r=&v.result;
    NUM("result_seq",r->seq);NUM("pre_us",r->pre);NUM("run_us",r->run);NUM("post_us",r->post);
    NUM("total_us",r->total);NUM("track",r->track);NUM("failures",v.failures);
    if(r->seq && v.selection.type==COLOR){
        cJSON_AddItemToObject(o,"rgb",cJSON_CreateIntArray(r->rgb,3));
        cJSON_AddItemToObject(o,"hsv",cJSON_CreateIntArray(r->hsv,3));
        char hex[9];snprintf(hex,sizeof(hex),"#%02X%02X%02X",r->rgb[0],r->rgb[1],r->rgb[2]);
        cJSON_AddStringToObject(o,"hex",hex);
    }
    cJSON *list=cJSON_AddArrayToObject(o,"boxes");
    for(int i=0;i<r->count;i++){
        box_t b=r->boxes[i];cJSON *row=cJSON_CreateObject();
        cJSON_AddItemToArray(list,row);cJSON_AddStringToObject(row,"label",b.label);
        cJSON_AddNumberToObject(row,"id",b.id);cJSON_AddNumberToObject(row,"score",b.confidence);
        int coords[]={b.x,b.y,b.x2,b.y2};cJSON_AddItemToObject(row,"box",cJSON_CreateIntArray(coords,4));
    }
    NUM("usb_log_seq",usb_log_sequence);
    if(modes){
        NUM("dma_free",heap_caps_get_free_size(MALLOC_CAP_INTERNAL|MALLOC_CAP_DMA));
        NUM("dma_largest",heap_caps_get_largest_free_block(MALLOC_CAP_INTERNAL|MALLOC_CAP_DMA));
        cJSON *log=cJSON_AddArrayToObject(o,"usb_log");
        unsigned length=usb_log_sequence<USB_LOG_CAP?usb_log_sequence:USB_LOG_CAP;
        for(unsigned i=0;i<length;i++){
            usb_log_entry_t e=usb_log[(usb_log_sequence-length+i)%USB_LOG_CAP];
            cJSON *row=cJSON_CreateObject();
            cJSON_AddItemToArray(log,row);
            cJSON_AddNumberToObject(row,"ms",e.at_ms);
            cJSON_AddStringToObject(row,"stage",e.stage);
            cJSON_AddStringToObject(row,"result",esp_err_to_name(e.result));
            cJSON_AddNumberToObject(row,"value",e.value);
        }
        const char *names[]={"?","MJPEG","YUY2","H264","H265","NV12"};
        list=cJSON_AddArrayToObject(o,"modes");
        for(int i=0;i<v.count;i++){
            uvc_host_frame_info_t *m=&(*v.modes)[i];cJSON *row=cJSON_CreateObject();cJSON_AddItemToArray(list,row);
            cJSON_AddStringToObject(row,"format",names[m->format<=5?m->format:0]);
            cJSON_AddNumberToObject(row,"w",m->h_res);cJSON_AddNumberToObject(row,"h",m->v_res);
            cJSON *a=cJSON_AddArrayToObject(row,"intervals");
            cJSON_AddItemToArray(a,cJSON_CreateNumber(m->default_interval));
            for(unsigned j=0;j<m->interval_type && j<CONFIG_UVC_INTERVAL_ARRAY_SIZE;j++)
                cJSON_AddItemToArray(a,cJSON_CreateNumber(m->interval[j]));
            if(!m->interval_type){
                cJSON_AddNumberToObject(row,"min",m->interval_min);
                cJSON_AddNumberToObject(row,"max",m->interval_max);
                cJSON_AddNumberToObject(row,"step",m->interval_step);
            }
        }
    }
    UNLOCK();return o;
}
