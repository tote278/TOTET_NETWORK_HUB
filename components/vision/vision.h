#pragma once
#include "cJSON.h"
#include "esp_http_server.h"
bool vision_init(void);
// NULL indicates success. Errors are immutable strings owned by the component.
const char *vision_command(const cJSON *body);
cJSON *vision_status(bool modes);
esp_err_t vision_frame(httpd_req_t *req,bool overlay);
bool vision_chunk(httpd_req_t *req);
