#include "vision.h"
bool vision_init(void){return false;}
const char *vision_command(const cJSON *body){return "vision_disabled";}
bool vision_chunk(httpd_req_t *req){return false;}
esp_err_t vision_frame(httpd_req_t *req,bool overlay){
    httpd_resp_set_status(req,"501 Not Implemented");
    return httpd_resp_sendstr(req,"disabled");
}
cJSON *vision_status(bool modes){
    cJSON *o=cJSON_CreateObject();
    cJSON_AddStringToObject(o,"state","disabled");
    return o;
}
