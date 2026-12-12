#pragma once
#include "cJSON.h"
#include "esp_http_server.h"
bool vision_init(void);
bool vision_command(const cJSON *body);
cJSON *vision_status(bool modes);
esp_err_t vision_frame(httpd_req_t *req,bool overlay);
bool vision_chunk(httpd_req_t *req);
