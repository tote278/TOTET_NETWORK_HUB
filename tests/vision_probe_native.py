"""Run the firmware probe decision with injected heap and RTOS results on a native compiler."""
from pathlib import Path
import subprocess,tempfile
root=Path(__file__).resolve().parents[1]
src=(root/'components/vision/vision.c').read_text()
probe=src[src.index('static const char *probe_locked'):src.index('static bool command(')]
stub=r'''
#include <assert.h>
#include <stdbool.h>
#include <stdlib.h>
#include <string.h>
typedef bool cJSON;
#define cJSON_GetObjectItemCaseSensitive(obj,key) (obj)
#define cJSON_IsTrue(obj) (*(obj))
#define IR 1
#define VISION_EXT 2
#define RAM_RESERVE (96*1024)
#define EXT_RESERVE (2*1024*1024)
#define ESP_ERR_NO_MEM 5
#define pdPASS 1
static struct {bool host;const char *state; int (*modes)[32];} v;
static size_t internal,ext;
static int task_ok,alloc_ok,attempts;
static size_t heap_caps_get_free_size(int caps){return caps==IR?internal:ext;}
#define heap_caps_calloc(n,size,caps) (alloc_ok?calloc(n,size):NULL)
#define xTaskCreatePinnedToCore(...) (++attempts,task_ok)
#define usb_log_locked(...) ((void)0)
'''
main=r'''
int main(void){
 bool yes=true,no=false;
 internal=153304;ext=6097153;
 assert(!strcmp(probe_locked(&no),"usb_vbus_unconfirmed"));
 internal--;assert(!strcmp(probe_locked(&yes),"usb_internal_reserve"));internal++;
 ext--;assert(!strcmp(probe_locked(&yes),"usb_psram_reserve"));ext++;
 assert(!strcmp(probe_locked(&yes),"usb_mode_alloc") && attempts==0);
 alloc_ok=1;assert(!strcmp(probe_locked(&yes),"usb_task_alloc") && !v.modes);
 task_ok=1;assert(!probe_locked(&yes) && attempts==2);
 assert(!strcmp(probe_locked(&yes),"usb_starting") && attempts==2);
 v.host=true;assert(!probe_locked(&yes) && attempts==2);
 free(v.modes);
}
'''
with tempfile.TemporaryDirectory() as tmp:
 binary=Path(tmp)/'probe'
 subprocess.run(['cc','-std=c11','-Wall','-Wextra','-Werror','-x','c','-','-o',str(binary)],input=stub+probe+main,text=True,check=True)
 subprocess.run([str(binary)],check=True)
print('PASS native probe refusal reasons, exact memory boundaries, allocation, retry and idempotence')
