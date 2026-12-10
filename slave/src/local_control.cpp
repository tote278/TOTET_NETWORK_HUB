#include "local_control.h"
#include <Arduino.h>
#include <freertos/queue.h>
#ifdef TOTET_LOCAL_BLE
#include "local_ble.h"
#else
#include <esp_http_server.h>
#include <WiFi.h>
#endif

namespace {
constexpr size_t QueueDepth=8;
StaticQueue_t queueStorage;
uint8_t queueItems[QueueDepth*sizeof(LocalCommand)];
QueueHandle_t queue;

bool queueCommand(const LocalCommand &command)
{
    return queue && xQueueSend(queue,&command,0)==pdTRUE;
}

#ifndef TOTET_LOCAL_BLE
constexpr char LocalAddress[]="192.168.4.1";
constexpr char LocalOrigin[]="http://192.168.4.1";
httpd_handle_t server;
char token[33];
portMUX_TYPE snapshotLock=portMUX_INITIALIZER_UNLOCKED;
iot_sample_t sample={};
uint8_t columns[32]={};

constexpr char Page[]=R"HTML(<!doctype html><html lang="vi"><meta charset="utf-8"><meta name="viewport" content="width=device-width,initial-scale=1"><title>TOTET Local</title>
<style>body{font:16px system-ui;background:#161a20;color:#eef;max-width:34rem;margin:auto;padding:1rem}button,select{padding:.6em;margin:.2em}canvas{width:100%;background:black;image-rendering:pixelated}output{display:block;margin:1em 0}</style>
<h1>TOTET Local</h1><canvas width="32" height="8" aria-label="LED Matrix"></canvas><output id="state">Đang đọc SLAVE…</output>
<div><button data-cmd="view 5">Đồng hồ</button><button data-cmd="view 1">Nhiệt độ</button><button data-cmd="view 2">Độ ẩm</button><button data-cmd="view 3">Màu</button></div>
<div><select id="game" aria-label="Game"><option>Trail</option><option>Loop</option><option>Paddle</option><option>Bricks</option><option>Runner</option><option>Orbit</option><option>Road</option><option>Glide</option><option>Stack</option></select><button id="start">Chơi</button><button data-cmd="key 5">Tạm dừng</button><button data-cmd="exit">Thoát</button></div>
<div><button data-cmd="key 4">◀</button><button data-cmd="key 2">▲</button><button data-cmd="key 8">▼</button><button data-cmd="key 6">▶</button><button data-cmd="key A">A</button></div><output id="notice" aria-live="polite"></output>
<script>const token=')HTML";
constexpr char Script[]=R"HTML(';
const $=id=>document.getElementById(id), c=document.querySelector('canvas').getContext('2d');
async function command(body){try{const r=await fetch('/command',{method:'POST',headers:{'X-TOTET-Local':token,'Content-Type':'text/plain'},body});$('notice').textContent=r.ok?'Đã gửi':'Lệnh bị từ chối';}catch{$('notice').textContent='Mất kết nối SLAVE';}}
for(const b of document.querySelectorAll('[data-cmd]'))b.onclick=()=>command(b.dataset.cmd);
$('start').onclick=()=>command('game '+$('game').selectedIndex+' 2');
async function poll(){try{const r=await fetch('/state');if(!r.ok)throw Error();const s=await r.json();c.clearRect(0,0,32,8);c.fillStyle='#ff364c';for(let x=0;x<32;x++){const col=parseInt(s.frame.slice(x*2,x*2+2),16);for(let y=0;y<8;y++)if(col&(1<<y))c.fillRect(x,y,1,1);}$('state').textContent=[s.t===null?'Nhiệt độ —':s.t/10+' °C',s.h===null?'Độ ẩm —':s.h/10+'%',s.color||'Màu —','Điểm '+s.score].join(' · ');}catch{c.clearRect(0,0,32,8);$('state').textContent='Mất kết nối SLAVE';}setTimeout(poll,500);}poll();</script></html>)HTML";

bool header(httpd_req_t *request,const char *name,const char *value)
{
    char received[48];
    return httpd_req_get_hdr_value_str(request,name,received,sizeof(received))==ESP_OK && !strcmp(received,value);
}

bool checkHost(httpd_req_t *request)
{
    if (header(request,"Host",LocalAddress) || header(request,"Host","192.168.4.1:80")) return true;
    httpd_resp_send_err(request,HTTPD_403_FORBIDDEN,"Destination denied");
    return false;
}

esp_err_t root(httpd_req_t *request)
{
    if (!checkHost(request)) return ESP_OK;
    httpd_resp_set_type(request,"text/html; charset=utf-8");
    httpd_resp_set_hdr(request,"Cache-Control","no-store");
    httpd_resp_set_hdr(request,"Content-Security-Policy","default-src 'none'; script-src 'unsafe-inline'; style-src 'unsafe-inline'; connect-src 'self'; frame-ancestors 'none'");
    if (httpd_resp_send_chunk(request,Page,sizeof(Page)-1)!=ESP_OK ||
        httpd_resp_send_chunk(request,token,sizeof(token)-1)!=ESP_OK ||
        httpd_resp_send_chunk(request,Script,sizeof(Script)-1)!=ESP_OK) return ESP_FAIL;
    return httpd_resp_send_chunk(request,nullptr,0);
}

esp_err_t status(httpd_req_t *request)
{
    if (!checkHost(request)) return ESP_OK;
    iot_sample_t current;
    uint8_t frame[32];
    portENTER_CRITICAL(&snapshotLock);
    current=sample;
    memcpy(frame,columns,sizeof(frame));
    portEXIT_CRITICAL(&snapshotLock);
    char hex[65];
    for (unsigned i=0;i<sizeof(frame);++i) snprintf(hex+2*i,3,"%02x",frame[i]);
    char temp[12]="null", humidity[12]="null", json[186];
    if (current.valid&IOT_ENVIRONMENT) {
        snprintf(temp,sizeof(temp),"%d",current.temperature_tenths);
        snprintf(humidity,sizeof(humidity),"%u",current.humidity_tenths);
    }
    const char *color=(current.valid&IOT_COLOR) && current.color_calibrated ? iot_color_label(current.rgb) : "";
    const int size=snprintf(json,sizeof(json),"{\"t\":%s,\"h\":%s,\"color\":\"%s\",\"score\":%u,\"frame\":\"%s\"}",
        temp,humidity,color,current.game_score,hex);
    httpd_resp_set_type(request,"application/json");
    httpd_resp_set_hdr(request,"Cache-Control","no-store");
    return httpd_resp_send(request,json,size);
}

esp_err_t command(httpd_req_t *request)
{
    if (!checkHost(request)) return ESP_OK;
    if (!header(request,"X-TOTET-Local",token) ||
        (httpd_req_get_hdr_value_len(request,"Origin") && !header(request,"Origin",LocalOrigin)))
        return httpd_resp_send_err(request,HTTPD_403_FORBIDDEN,"Authorization required");
    char body[LocalCommandCap];
    if (!request->content_len || request->content_len>sizeof(body))
        return httpd_resp_send_err(request,HTTPD_400_BAD_REQUEST,"Invalid command length");
    size_t used=0;
    while (used<request->content_len) {
        const int received=httpd_req_recv(request,body+used,request->content_len-used);
        if (received<=0) return ESP_FAIL;
        used+=received;
    }
    LocalCommand parsed;
    if (!localCommandParse(body,used,parsed)) return httpd_resp_send_err(request,HTTPD_400_BAD_REQUEST,"Invalid command");
    if (!queueCommand(parsed)) {
        httpd_resp_set_status(request,"503 Service Unavailable");
        return httpd_resp_sendstr(request,"Busy");
    }
    httpd_resp_set_status(request,"202 Accepted");
    return httpd_resp_sendstr(request,"Queued");
}

void stop()
{
    if (!server) return;
    if (httpd_stop(server)!=ESP_OK) return;
    server=nullptr;
    memset(token,0,sizeof(token));
    xQueueReset(queue);
    WiFi.softAPdisconnect(true);
    WiFi.mode(WIFI_OFF);
}

bool start(const char *pass)
{
    if (server || !localApPasswordValid(pass)) return false;
    WiFi.persistent(false);
    if (!WiFi.mode(WIFI_AP) || !WiFi.softAP("TOTET-LOCAL",pass,1,false,2)) {
        WiFi.mode(WIFI_OFF);
        return false;
    }
    for (unsigned i=0;i<sizeof(token)-1;i+=8) snprintf(token+i,9,"%08lx",static_cast<unsigned long>(esp_random()));
    httpd_config_t config=HTTPD_DEFAULT_CONFIG();
    config.max_open_sockets=4;
    config.recv_wait_timeout=2;
    config.send_wait_timeout=2;
    config.lru_purge_enable=true;
    if (httpd_start(&server,&config)!=ESP_OK) {
        WiFi.softAPdisconnect(true);
        WiFi.mode(WIFI_OFF);
        memset(token,0,sizeof(token));
        return false;
    }
    const httpd_uri_t handlers[]={
        {"/",HTTP_GET,root,nullptr}, {"/state",HTTP_GET,status,nullptr}, {"/command",HTTP_POST,command,nullptr},
    };
    for (const auto &route:handlers) {
        if (httpd_register_uri_handler(server,&route)!=ESP_OK) { stop(); return false; }
    }
    return true;
}
#endif
}

bool localControlConsole(const char *line)
{
    if (strncmp(line,"local",5)!=0) return false;
    if (!queue) queue=xQueueCreateStatic(QueueDepth,sizeof(LocalCommand),queueItems,&queueStorage);
    if (!queue) { Serial.println("Local control unavailable"); return true; }
#ifdef TOTET_LOCAL_BLE
    if (!strncmp(line,"local ble ",10)) {
        uint32_t pin=0;
        const bool enabled=localPairingPin(line+10,pin) && localBleStart(pin,queueCommand);
        Serial.println(enabled ? "TOTET-LOCAL BLE active" : "Local BLE unavailable");
    } else if (!strcmp(line,"local off")) {
        localBleStop();
        xQueueReset(queue);
        Serial.println("Local service off");
    } else if (!strcmp(line,"local")) Serial.println(localBleActive() ? "Local BLE active" : "Local service off (BLE profile)");
#else
    if (!strncmp(line,"local ap ",9)) Serial.println(start(line+9) ? "TOTET-LOCAL http://192.168.4.1/" : "Local AP unavailable");
    else if (!strcmp(line,"local off")) {
        stop();
        Serial.println(server ? "Local AP still active" : "Local service off");
    } else if (!strcmp(line,"local")) Serial.println(server ? "Local AP active (RAM)" : "Local service off (AP RAM profile)");
#endif
    else Serial.println("Local command unavailable on this profile");
    return true;
}

bool localControlNext(LocalCommand &parsed)
{
    return queue && xQueueReceive(queue,&parsed,0)==pdTRUE;
}

void localControlReport(const iot_sample_t &current,const uint8_t *frame)
{
#ifdef TOTET_LOCAL_BLE
    (void)frame;
    localBleReport(current);
#else
    if (!server) return;
    portENTER_CRITICAL(&snapshotLock);
    sample=current;
    memcpy(columns,frame,sizeof(columns));
    portEXIT_CRITICAL(&snapshotLock);
#endif
}
