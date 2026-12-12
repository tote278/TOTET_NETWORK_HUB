#include "lan_camera.h"
#include "esp_http_client.h"
#include "esp_random.h"
#include "esp_timer.h"
#include "esp_netif.h"
#include "lwip/inet.h"
#include "mbedtls/md.h"
#include "mbedtls/sha256.h"
#include <inttypes.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <strings.h>
#include <time.h>

bool lan_camera_peer(const char *ip)
{
    struct in_addr addr;
    esp_netif_ip_info_t net;
    esp_netif_t *sta = esp_netif_get_handle_from_ifkey("WIFI_STA_DEF");
    if (!ip || inet_pton(AF_INET, ip, &addr) != 1 || !sta ||
        esp_netif_get_ip_info(sta, &net) != ESP_OK || !net.ip.addr || !net.netmask.addr) return false;
    uint32_t host = ntohl(addr.s_addr);
    bool private = host >> 24 == 10 || host >> 20 == 0xac1 || host >> 16 == 0xc0a8;
    uint32_t suffix = addr.s_addr & ~net.netmask.addr;
    return private && suffix && suffix != ~net.netmask.addr && addr.s_addr != net.ip.addr &&
           ((addr.s_addr ^ net.ip.addr) & net.netmask.addr) == 0;
}

static void hex_text(const unsigned char *src, size_t len, char *out)
{
    static const char digits[] = "0123456789abcdef";
    for (size_t i = 0; i < len; i++) {
        out[2*i] = digits[src[i] >> 4];
        out[2*i+1] = digits[src[i] & 15];
    }
    out[2*len] = 0;
}

static bool sign_text(const char *key, const char *message, char out[65])
{
    unsigned char tag[32];
    if (mbedtls_md_hmac(mbedtls_md_info_from_type(MBEDTLS_MD_SHA256),
                        (const unsigned char *)key, 32, (const unsigned char *)message,
                        strlen(message), tag)) return false;
    hex_text(tag, sizeof(tag), out);
    return true;
}

typedef struct { char signature[65]; char id[11]; bool jpeg; } reply_t;

static esp_err_t header(esp_http_client_event_t *e)
{
    if (e->event_id != HTTP_EVENT_ON_HEADER) return ESP_OK;
    reply_t *reply = e->user_data;
    if (!strcasecmp(e->header_key, "Content-Type"))
        reply->jpeg = !strcasecmp(e->header_value, "image/jpeg");
    if (!strcasecmp(e->header_key, "X-Totet-Mac") && strlen(e->header_value) == 64)
        memcpy(reply->signature, e->header_value, 65);
    if (!strcasecmp(e->header_key, "X-Frame-Id") && strlen(e->header_value) <= 10)
        strcpy(reply->id, e->header_value);
    return ESP_OK;
}

// Accept baseline 352x288 MJPEG only. Check segment bounds before reading SOF.
static bool valid_frame(const uint8_t *p, size_t n)
{
    if (n < 12 || p[0] != 255 || p[1] != 216 || p[n-2] != 255 || p[n-1] != 217) return false;
    for (size_t i = 2; i + 4 <= n;) {
        if (p[i++] != 255) return false;
        while (i < n && p[i] == 255) i++;
        if (i + 3 > n) return false;
        unsigned marker = p[i++];
        size_t len = (p[i] << 8) | p[i+1];
        if (len < 2 || len > n-i || marker == 0xda) return false;
        if (marker == 0xc0) return len >= 8 && p[i+2] == 8 &&
            ((p[i+3] << 8) | p[i+4]) == LAN_HEIGHT && ((p[i+5] << 8) | p[i+6]) == LAN_WIDTH;
        i += len;
    }
    return false;
}

const char *lan_camera_read(lan_camera_t *camera, uint8_t *jpeg, size_t *size)
{
    *size = 0;
    if (!lan_camera_peer(camera->ip)) return "lan_route";
    time_t stamp = time(NULL);
    if (stamp < 1700000000) return "lan_clock";
    char nonce[33], request[80], tag[65], proof[144], hash[65];
    uint8_t random[16], digest[32];
    esp_fill_random(random, sizeof(random));
    hex_text(random, sizeof(random), nonce);
    snprintf(request,sizeof(request),"%lld.%s.%" PRIu32,(long long)stamp,nonce,camera->frame_id);
    if (!sign_text(camera->key, request, tag)) return "lan_auth";
    reply_t reply = {0};
    esp_http_client_config_t cfg = {
        .host=camera->ip, .port=8765, .path="/frame.jpg", .transport_type=HTTP_TRANSPORT_OVER_TCP,
        .timeout_ms=700, .disable_auto_redirect=true, .event_handler=header, .user_data=&reply
    };
    esp_http_client_handle_t http = esp_http_client_init(&cfg);
    if (!http) return "lan_memory";
    const char *err = "lan_offline";
    esp_http_client_set_header(http,"X-Totet-Request",request);
    esp_http_client_set_header(http,"X-Totet-Mac",tag);
    if (esp_http_client_open(http,0) != ESP_OK) goto done;
    int64_t length=esp_http_client_fetch_headers(http);
    int status=esp_http_client_get_status_code(http);
    if (status == 403) {err="lan_auth"; goto done;}
    if (status == 204) {err=NULL; goto done;}
    if (status != 200) goto done;
    err="lan_frame";
    if (length < 12 || length > LAN_JPEG_LIMIT || !reply.jpeg || !reply.id[0] ||
        strspn(reply.id,"0123456789") != strlen(reply.id)) goto done;
    size_t pos=0;
    int64_t deadline=esp_timer_get_time()+800000;
    while (pos<(size_t)length && esp_timer_get_time()<deadline) {
        int n=esp_http_client_read(http,(char *)jpeg+pos,length-pos);
        if (n<=0) break;
        pos+=n;
    }
    if (pos!=length || !valid_frame(jpeg,pos) || mbedtls_sha256(jpeg,pos,digest,0)) goto done;
    hex_text(digest,sizeof(digest),hash);
    snprintf(proof,sizeof(proof),"%s.%s.%s",nonce,reply.id,hash);
    err="lan_auth";
    if (!sign_text(camera->key,proof,tag) || strcmp(tag,reply.signature)) goto done;
    uint64_t id=strtoull(reply.id,NULL,10);
    if (!id || id>UINT32_MAX || camera->frame_id==id) goto done;
    camera->frame_id=(uint32_t)id;
    *size=pos;
    err=NULL;
done:
    esp_http_client_cleanup(http);
    return err;
}
