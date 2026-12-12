#include "peripherals.h"
#include "peripheral_model.h"
#include <Arduino.h>
#include <Preferences.h>
#include <driver/adc.h>
#include <driver/gpio.h>
#include <driver/pcnt.h>
#include <driver/rmt.h>

namespace {
// Preserve the NVS layout and calibration, never claim pins of a removed GY-31.
constexpr bool HasTcs3200=false;
constexpr gpio_num_t Dht=GPIO_NUM_4, ColorS2=GPIO_NUM_26, ColorS3=GPIO_NUM_5, ColorOut=GPIO_NUM_36;
constexpr int Switch=39;
constexpr adc1_channel_t AxisX=ADC1_CHANNEL_6, AxisY=ADC1_CHANNEL_7; // GPIO34,35
constexpr auto DhtChannel=RMT_CHANNEL_0;
constexpr auto ColorUnit=PCNT_UNIT_0;
constexpr uint32_t DhtInterval=2500, ColorWindow=25;
constexpr uint32_t SaturationHz=150000;

struct Settings {
    uint8_t version=1, enabled=0;
    AxisCalibration x={0,2048,4095,120,100,false}, y={0,2048,4095,120,100,false};
    ColorCalibration color;
};

Preferences preferences;
Settings settings;
iot_sample_t sample={};
ButtonGesture button;
uint32_t joyAt, envAt, colorAt, envSampleAt, colorSampleAt;
uint8_t dhtPhase, colorPhase, colorIndex;
uint32_t frequencies[4];
bool nvsOpen, rmtInstalled, pcntReady, firstAxis=true, axisConfigured, axisConfirmed;
bool environmentSeen, colorSeen;
RingbufHandle_t dhtBuffer;

void setState(unsigned index,uint8_t state,uint8_t error=0)
{
    sample.state[index]=state;
    sample.errors[index]=error;
    const uint8_t mask=1u<<index;
    if (state==IOT_READY) sample.valid|=mask;
    else sample.valid&=~mask;
}

bool dhtInit()
{
    rmt_config_t config=RMT_DEFAULT_CONFIG_RX(Dht,DhtChannel);
    config.clk_div=80; // One tick per microsecond.
    config.rx_config.idle_threshold=180;
    config.rx_config.filter_ticks_thresh=10;
    if (rmt_config(&config)!=ESP_OK || rmt_driver_install(DhtChannel,512,0)!=ESP_OK) return false;
    rmtInstalled=true;
    return rmt_get_ringbuf_handle(DhtChannel,&dhtBuffer)==ESP_OK && dhtBuffer &&
        gpio_set_pull_mode(Dht,GPIO_FLOATING)==ESP_OK && gpio_set_level(Dht,1)==ESP_OK &&
        gpio_set_direction(Dht,GPIO_MODE_INPUT_OUTPUT_OD)==ESP_OK;
}

bool colorInit()
{
    gpio_set_level(ColorS2,0);
    gpio_set_level(ColorS3,0);
    if (gpio_set_direction(ColorS2,GPIO_MODE_OUTPUT)!=ESP_OK ||
        gpio_set_direction(ColorS3,GPIO_MODE_OUTPUT)!=ESP_OK) return false;
    pcnt_config_t config={};
    config.pulse_gpio_num=ColorOut;
    config.ctrl_gpio_num=PCNT_PIN_NOT_USED;
    config.unit=ColorUnit;
    config.channel=PCNT_CHANNEL_0;
    config.pos_mode=PCNT_COUNT_INC;
    config.neg_mode=PCNT_COUNT_DIS;
    config.lctrl_mode=PCNT_MODE_KEEP;
    config.hctrl_mode=PCNT_MODE_KEEP;
    config.counter_h_lim=30000;
    config.counter_l_lim=-1;
    pcntReady=pcnt_unit_config(&config)==ESP_OK;
    return pcntReady && pcnt_counter_pause(ColorUnit)==ESP_OK && pcnt_set_filter_value(ColorUnit,60)==ESP_OK &&
        pcnt_filter_enable(ColorUnit)==ESP_OK;
}

void apply(uint8_t next,uint32_t now)
{
    if (!HasTcs3200) next &= ~IOT_COLOR;
    const uint8_t changed=settings.enabled^next;
    settings.enabled=next; sample.enabled=next;
    if (changed&IOT_JOYSTICK) {
        firstAxis=true;
        axisConfirmed=false;
        axisConfigured=(next&IOT_JOYSTICK) && adc1_config_width(ADC_WIDTH_BIT_12)==ESP_OK &&
            adc1_config_channel_atten(AxisX,ADC_ATTEN_DB_12)==ESP_OK &&
            adc1_config_channel_atten(AxisY,ADC_ATTEN_DB_12)==ESP_OK;
        setState(0,!(next&IOT_JOYSTICK) ? IOT_DISABLED : axisConfigured ? IOT_UNVERIFIED : IOT_ERROR,
            (next&IOT_JOYSTICK) && !axisConfigured ? 1 : 0);
    }
    if (changed&IOT_SWITCH) {
        button=ButtonGesture{};
        sample.button_event=0;
        if (next&IOT_SWITCH) pinMode(Switch,INPUT);
    }
    if (changed&IOT_ENVIRONMENT) {
        dhtPhase=0; envAt=now; environmentSeen=false;
        if (rmtInstalled) {
            rmt_rx_stop(DhtChannel);
            rmt_driver_uninstall(DhtChannel);
            rmtInstalled=false;
        }
        if (!(next&IOT_ENVIRONMENT)) {
            gpio_set_direction(Dht,GPIO_MODE_INPUT);
            setState(1,IOT_DISABLED);
        } else {
            const bool ready=dhtInit();
            setState(1,ready ? IOT_UNVERIFIED : IOT_ERROR,ready ? 0 : 1);
        }
    }
    if (changed&IOT_COLOR) {
        colorPhase=colorIndex=0; colorAt=now; colorSeen=false;
        sample.color_calibrated=0;
        if (pcntReady) pcnt_counter_pause(ColorUnit);
        if (!(next&IOT_COLOR)) {
            gpio_set_direction(ColorS2,GPIO_MODE_INPUT);
            gpio_set_direction(ColorS3,GPIO_MODE_INPUT);
            setState(2,IOT_DISABLED);
        } else {
            const bool ready=colorInit();
            setState(2,ready ? IOT_UNVERIFIED : IOT_ERROR,ready ? 0 : 1);
        }
    }
}

void readJoystick(uint32_t now)
{
    if (!axisConfigured || now-joyAt<20) return;
    joyAt=now;
    const int x=adc1_get_raw(AxisX), y=adc1_get_raw(AxisY);
    if (x<0 || y<0) { setState(0,IOT_ERROR,2); return; }
    sample.raw_x=x; sample.raw_y=y;
    const int16_t sx=settings.x.value(x), sy=settings.y.value(y);
    sample.x=firstAxis ? sx : (3*sample.x+sx)/4;
    sample.y=firstAxis ? sy : (3*sample.y+sy)/4;
    firstAxis=false;
    sample.direction=joystickDirection(sample.x,sample.y);
    setState(0,axisConfirmed ? IOT_READY : IOT_UNVERIFIED);
    if (settings.enabled&IOT_SWITCH) {
        const uint8_t event=button.update(digitalRead(Switch)==LOW,now);
        if (event) { sample.button_event=event; ++sample.button_sequence; }
    }
}

bool dhtCapture(const rmt_item32_t *items,size_t count)
{
    unsigned bits=0;
    bool preamble=false;
    uint16_t highs[40];
    for (size_t i=0;i<count;++i) {
        const unsigned ticks[]={items[i].duration0,items[i].duration1};
        const bool levels[]={items[i].level0!=0,items[i].level1!=0};
        for (unsigned j=0;j<2;++j) {
            if (!ticks[j] || !levels[j]) continue;
            if (!preamble) { preamble=ticks[j]>=72 && ticks[j]<=105; continue; }
            highs[bits++]=ticks[j];
            if (bits==40) return decodeDht11(highs,bits,sample.temperature_tenths,sample.humidity_tenths);
        }
    }
    return false;
}

void readEnvironment(uint32_t now)
{
    if (sample.errors[1]==1) return;
    if (!dhtPhase) {
        if (now-envAt<DhtInterval) return;
        gpio_set_level(Dht,0);
        envAt=now; dhtPhase=1;
        return;
    }
    if (dhtPhase==1) {
        if (now-envAt<19) return;
        size_t size;
        if (void *old=xRingbufferReceive(dhtBuffer,&size,0)) vRingbufferReturnItem(dhtBuffer,old);
        const bool started=rmt_rx_start(DhtChannel,true)==ESP_OK;
        gpio_set_level(Dht,1);
        dhtPhase=started ? 2 : 0;
        if (!started) setState(1,IOT_ERROR,1);
        envAt=now;
        return;
    }
    size_t size;
    auto *items=static_cast<rmt_item32_t *>(xRingbufferReceive(dhtBuffer,&size,0));
    if (!items && now-envAt<12) return;
    rmt_rx_stop(DhtChannel);
    const bool valid=items && dhtCapture(items,size/sizeof(*items));
    if (items) vRingbufferReturnItem(dhtBuffer,items);
    dhtPhase=0;
    if (valid) { environmentSeen=true; envSampleAt=now; setState(1,IOT_READY); }
    else setState(1,environmentSeen ? IOT_STALE : IOT_ERROR,items ? 3 : 2);
}

void readColor(uint32_t now)
{
    if (sample.errors[2]==1) return;
    if (colorPhase==0) {
        if (colorIndex==0 && now-colorAt<330) return;
        constexpr bool s2[]={false,true,false,true}, s3[]={false,true,true,false};
        gpio_set_level(ColorS2,s2[colorIndex]); gpio_set_level(ColorS3,s3[colorIndex]);
        colorAt=now; colorPhase=1;
    } else if (colorPhase==1) {
        if (now-colorAt<2) return;
        if (pcnt_counter_clear(ColorUnit)!=ESP_OK || pcnt_counter_resume(ColorUnit)!=ESP_OK) {
            setState(2,IOT_ERROR,1); return;
        }
        colorAt=now; colorPhase=2;
    } else {
        const uint32_t elapsed=now-colorAt;
        if (elapsed<ColorWindow) return;
        int16_t count=0;
        if (pcnt_counter_pause(ColorUnit)!=ESP_OK || pcnt_get_counter_value(ColorUnit,&count)!=ESP_OK) {
            setState(2,IOT_ERROR,1); return;
        }
        if (elapsed>100) {
            colorIndex=colorPhase=0; colorAt=now;
            setState(2,IOT_STALE,4); return;
        }
        frequencies[colorIndex++]=count>0 ? uint32_t(count)*1000/elapsed : 0;
        colorPhase=0; colorAt=now;
        if (colorIndex<4) return;
        colorIndex=0;
        memcpy(sample.hz,frequencies,sizeof(frequencies));
        for (uint32_t hz:frequencies) if (hz>=SaturationHz) { setState(2,IOT_ERROR,3); return; }
        if (!frequencies[3]) { setState(2,colorSeen ? IOT_STALE : IOT_ERROR,2); return; }
        colorSeen=true; colorSampleAt=now;
        sample.color_calibrated=settings.color.normalize(frequencies,sample.rgb);
        setState(2,IOT_READY);
    }
}

bool save(const Settings &value)
{
    return nvsOpen && preferences.putBytes("config",&value,sizeof(value))==sizeof(value);
}

bool setEnabled(uint8_t mask,bool enabled,uint32_t now)
{
    if (!HasTcs3200 && (mask&IOT_COLOR)) return false;
    auto next=settings;
    if (enabled) next.enabled|=mask;
    else next.enabled&=~mask;
    if (mask==IOT_JOYSTICK && !enabled) next.enabled&=~IOT_SWITCH;
    if ((next.enabled&IOT_SWITCH) && !(next.enabled&IOT_JOYSTICK)) return false;
    if (next.enabled!=settings.enabled && !save(next)) return false;
    apply(next.enabled,now);
    return true;
}

bool saveAxis(unsigned axis, const AxisCalibration &cal)
{
    auto next=settings;
    (axis==0 ? next.x : next.y)=cal;
    if (!cal.valid() || !save(next)) return false;
    settings=next; firstAxis=true;
    return true;
}

bool saveColor(bool white,uint32_t now)
{
    if (!HasTcs3200) return false;
    if (!(sample.valid&IOT_COLOR) || now-colorSampleAt>=950) return false;
    auto next=settings;
    memcpy(white ? next.color.white : next.color.dark,sample.hz,sizeof(sample.hz));
    if (!save(next)) return false;
    settings=next;
    return true;
}
}

void peripheralsBegin()
{
    nvsOpen=preferences.begin("totet-iot",false);
    if (!nvsOpen || preferences.getBytesLength("config")!=sizeof(Settings)) return;
    Settings prior;
    if (preferences.getBytes("config",&prior,sizeof(prior))!=sizeof(prior) || prior.version!=1 ||
        prior.enabled>15 || ((prior.enabled&IOT_SWITCH) && !(prior.enabled&IOT_JOYSTICK)) ||
        !prior.x.valid() || !prior.y.valid()) return;
    settings=prior;
    settings.enabled=0;
    apply(prior.enabled,millis());
}

void peripheralsTick(uint32_t now)
{
    if (settings.enabled&IOT_JOYSTICK) readJoystick(now);
    if (settings.enabled&IOT_ENVIRONMENT) readEnvironment(now);
    if (HasTcs3200 && (settings.enabled&IOT_COLOR)) readColor(now);
}

iot_sample_t peripheralsRead(uint32_t now)
{
    auto current=sample;
    current.environment_age_ms=environmentSeen ? min(now-envSampleAt,65535u) : UINT16_MAX;
    current.environment_uptime_ms=envSampleAt;
    current.color_age_ms=colorSeen ? min(now-colorSampleAt,65535u) : UINT16_MAX;
    return current;
}

bool peripheralsConfigure(const uint8_t *b,size_t n,uint32_t now)
{
    if (!iot_config_valid(b,n)) return false;
    if (b[0]==IOT_CONFIG_ENABLE) return setEnabled(b[1],b[2],now);
    if (b[0]==IOT_CONFIG_AXIS) {
        const auto u16=[](const uint8_t *a){ return static_cast<uint16_t>(a[0]<<8 | a[1]); };
        const AxisCalibration axis={u16(b+2),u16(b+4),u16(b+6),u16(b+8),b[10],b[11]!=0};
        return saveAxis(b[1],axis);
    }
    if (b[0]==IOT_CONFIG_JOY_VERIFIED && axisConfigured && !firstAxis) { axisConfirmed=true; return true; }
    if (b[0]==IOT_CONFIG_COLOR_WHITE || b[0]==IOT_CONFIG_COLOR_BLACK) return saveColor(b[0]==IOT_CONFIG_COLOR_WHITE,now);
    return false;
}

bool peripheralConsole(const char *line,uint32_t now)
{
    if (strcmp(line,"iot")==0) {
        const auto m=peripheralsRead(now);
        Serial.printf("IoT enabled=%u states=%u,%u,%u errors=%u,%u,%u joy=%u,%u norm=%d,%d event=%u:%u env=%d,%u age=%u color=%lu,%lu,%lu,%lu age=%u calibrated=%u\n",
            m.enabled,m.state[0],m.state[1],m.state[2],m.errors[0],m.errors[1],m.errors[2],m.raw_x,m.raw_y,m.x,m.y,
            m.button_sequence,m.button_event,m.temperature_tenths,m.humidity_tenths,m.environment_age_ms,
            (unsigned long)m.hz[0],(unsigned long)m.hz[1],(unsigned long)m.hz[2],(unsigned long)m.hz[3],m.color_age_ms,m.color_calibrated);
        return true;
    }
    if (strncmp(line,"iot ",4)!=0) return false;
    if (strcmp(line+4,"joy check")==0 && axisConfigured) {
        axisConfirmed=true;
        Serial.println("IoT joystick confirmed for this boot");
        return true;
    }
    constexpr const char *names[]={"joy","dht","color","switch"};
    for (unsigned i=0;i<4;++i) {
        const size_t len=strlen(names[i]);
        if (strncmp(line+4,names[i],len)!=0 || line[4+len]!=' ') continue;
        const char *value=line+5+len;
        if (strcmp(value,"on")!=0 && strcmp(value,"off")!=0) break;
        Serial.println(setEnabled(1u<<i,strcmp(value,"on")==0,now) ? "IoT configuration saved" : "IoT command rejected");
        return true;
    }
    unsigned low,center,high,deadzone,sensitivity,invert;
    char axis,extra;
    if (sscanf(line,"iot axis %c %u %u %u %u %u %u %c",&axis,&low,&center,&high,&deadzone,&sensitivity,&invert,&extra)==7 &&
        (axis=='x' || axis=='y') && high<=4095 && low<=4095 && center<=4095 && deadzone<=400 && sensitivity<=200 && invert<=1) {
        const AxisCalibration cal={uint16_t(low),uint16_t(center),uint16_t(high),uint16_t(deadzone),uint8_t(sensitivity),invert!=0};
        if (saveAxis(axis=='y',cal)) { Serial.println("IoT axis saved"); return true; }
    }
    if ((sample.valid&IOT_COLOR) && now-colorSampleAt<950 &&
        (strcmp(line+4,"white")==0 || strcmp(line+4,"black")==0)) {
        if (saveColor(strcmp(line+4,"white")==0,now)) { Serial.println("IoT color calibration saved"); return true; }
    }
    Serial.println("IoT command rejected");
    return true;
}
