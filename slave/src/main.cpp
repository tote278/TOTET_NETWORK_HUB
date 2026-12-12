#include <Arduino.h>
#include <Preferences.h>
#include <esp_timer.h>
#include "screen.h"
#include "peripherals.h"
#include "game_engine.h"
#include "local_control.h"

extern "C" {
#include "display_link.h"
}

namespace {
constexpr uint8_t Rows[]={13,14,16,17}, Cols[]={19,21,22,25};
constexpr char Keys[]="123A456B789C*0#D";
constexpr uint32_t HeartbeatMs=2000, PeerTimeoutMs=6500, DiagnosticMs=45000;
constexpr uint32_t SaveDelayMs=900;
constexpr uint32_t DefaultCountdownMs=300000;
constexpr uint16_t PersistVersion=2;

struct Stored {
    uint16_t version=PersistVersion;
    display_settings_t settings={0,DISPLAY_AUTO,5,4,1,"TOTET"};
    uint8_t mapping[16];
    uint8_t pixels[32]={};
    uint8_t frameCount=0, frames[DISPLAY_FRAME_CAP][32]={};
};

struct StudioStored {
    uint16_t version=1;
    Orientation orientation;
    uint8_t fps=40;
    FontOverrides font;
    uint8_t frameCount=0;
    uint16_t durations[DISPLAY_FRAME_CAP]={};
    uint8_t frames[DISPLAY_FRAME_CAP][32]={};
};

HardwareSerial masterSerial(2);
Preferences nvs;
Stored stored;
StudioStored studio;
ClockState clockState;
ModeTimer effectTimer;
ScreenFrame lastRendered;
GameEngine game;
uint32_t savedHighScores;
uint8_t savedArcadeScores[ArcadeGames::Count];
uint8_t gameButtonSequence;
uint8_t previousDirection;
uint32_t gameInputAt;
uint8_t peripheralView;
uint32_t peripheralViewAt;
uint8_t temporaryView;
constexpr uint8_t VisionView=255;
bool visionPixels;
char visionData[33];
uint32_t temporaryViewAt, temporaryViewMs;
totet_uart_reader_t reader={};
display_replay_t peer={};
uint32_t bootId, lastSeen, lastHeartbeat, lastReport, dirtyAt, lastScan, pressedAt;
uint32_t timerStarted, countdownStarted, dnsTotal, dnsBlocked;
uint64_t lastFrame, diagnosticSince;
uint16_t nextSequence, lastCommand;
bool dirty, studioDirty, hasNvs, commandOk, longSent, dnsFresh, timerRunning, countdownRunning;
uint8_t diagnostic;
uint8_t candidate=0xff, stable=0xff;
uint32_t changedAt;
char addressText[16]="OFFLINE";

bool online(uint32_t now) { return peer.peer && now-lastSeen < PeerTimeoutMs; }

uint64_t monotonicMs() { return static_cast<uint64_t>(esp_timer_get_time())/1000; }

void send(uint8_t type,const uint8_t *payload=nullptr,uint8_t size=0)
{
    totet_uart_frame_t frame={};
    frame.boot_id=bootId; frame.sequence=++nextSequence; frame.type=type; frame.length=size;
    if (size) memcpy(frame.payload,payload,size);
    uint8_t wire[TOTET_UART_WIRE_CAP];
    const size_t count=totet_uart_encode(&frame,wire,sizeof(wire));
    if (count && masterSerial.availableForWrite()>=(int)count) masterSerial.write(wire,count);
}

void state()
{
    const auto &s=stored.settings;
    uint8_t bytes[57+DISPLAY_TEXT_CAP]={};
    display_write_u32(bytes,s.revision);
    bytes[4]=s.mode; bytes[5]=s.brightness; bytes[6]=s.speed; bytes[7]=s.power;
    bytes[8]=clockState.valid();
    const size_t length=strlen(s.text);
    memcpy(bytes+9,stored.mapping,16);
    memcpy(bytes+25,stored.pixels,32);
    memcpy(bytes+57,s.text,length);
    send(TOTET_UART_STATE_REPORT,bytes,57+length);
}

void ack(bool ok,uint16_t sequence)
{
    uint8_t data[]={static_cast<uint8_t>(sequence>>8),static_cast<uint8_t>(sequence)};
    send(ok ? TOTET_UART_ACK:TOTET_UART_NACK,data,sizeof(data));
}

void setDirty(uint32_t now)
{
    dirty=true; dirtyAt=now;
    if (online(now)) state();
}

void studioConfig(const uint8_t *p,uint64_t now)
{
    switch (p[0]) {
    case DISPLAY_STUDIO_SETTINGS:
        studio.orientation.rotation=p[5]; studio.orientation.mirror=p[6];
        memcpy(studio.orientation.order,p+7,4);
        studio.fps=p[11];
        break;
    case DISPLAY_STUDIO_DIAGNOSTIC:
        diagnostic=p[5]; diagnosticSince=now;
        return;
    case DISPLAY_STUDIO_GLYPH: {
        uint8_t *glyph=studio.font.columns[p[5]-32];
        memcpy(glyph,p+7,3);
        if (p[6]) glyph[0] |= 0x80;
        break;
    }
    case DISPLAY_STUDIO_TIMELINE:
        studio.frameCount=p[5];
        for (unsigned i=0;i<studio.frameCount;++i) {
            const uint8_t *item=p+6+34*i;
            studio.durations[i]=static_cast<uint16_t>(item[0])<<8 | item[1];
            memcpy(studio.frames[i],item+2,32);
        }
        effectTimer.mode=255;
        break;
    }
    studioDirty=true;
}

bool configure(const totet_uart_frame_t &f,uint32_t now)
{
    if (!display_validate_config(f.payload,f.length) || display_read_u32(f.payload+1)!=stored.settings.revision) return false;
    if (f.payload[0]==1) {
        memcpy(stored.mapping,f.payload+5,16);
    } else if (f.payload[0]==2) memcpy(stored.pixels,f.payload+5,32);
    else if (f.payload[0]==3) {
        auto &s=stored.settings;
        s.mode=f.payload[5]; s.brightness=f.payload[6]; s.speed=f.payload[7]; s.power=f.payload[8];
        memcpy(stored.mapping,f.payload+9,16); memcpy(stored.pixels,f.payload+25,32);
        memcpy(s.text,f.payload+57,f.length-57); s.text[f.length-57]=0;
    } else if (f.payload[0]==4) {
        stored.frameCount=f.payload[5];
        memcpy(stored.frames,f.payload+6,32*stored.frameCount);
        studio.frameCount=0;
        studioDirty=true;
    } else {
        studioConfig(f.payload,monotonicMs());
        if (f.payload[0]==DISPLAY_STUDIO_DIAGNOSTIC) return true;
    }
    ++stored.settings.revision;
    setDirty(now);
    return true;
}

void receive(const totet_uart_frame_t &f,uint32_t now)
{
    const uint32_t priorMaster=peer.peer;
    if (f.type==TOTET_UART_HELLO && f.length==1 && display_hello(&peer,f.boot_id,f.payload[0],DISPLAY_ROLE_MASTER)) {
        lastSeen=now;
        if (f.boot_id!=priorMaster) { dnsFresh=false; strcpy(addressText,"OFFLINE"); }
        const uint8_t capabilities[]={DISPLAY_ROLE_SLAVE,0,0,0,0x1f | DISPLAY_CAP_STUDIO | IOT_CAPABILITY | IOT_CONTROL_CAPABILITY};
        send(TOTET_UART_DEVICE_INFO,capabilities,sizeof(capabilities));
        state();
        return;
    }
    if (!online(now)) return;
    const auto accepted=display_accept(&peer,f.boot_id,f.sequence);
    if (accepted==DISPLAY_DUPLICATE && f.sequence==lastCommand) ack(commandOk,f.sequence);
    if (accepted!=DISPLAY_NEW) return;
    lastSeen=now;
    switch (f.type) {
    case TOTET_UART_IOT_CONFIG:
        lastCommand=f.sequence;
        commandOk=iot_config_valid(f.payload,f.length);
        if (commandOk && f.payload[0]==IOT_CONFIG_VISION) {
            commandOk=!game.active() && !diagnostic && stored.settings.power && (!temporaryView || temporaryView==VisionView);
            if (commandOk) {
                temporaryView=VisionView; temporaryViewAt=now; temporaryViewMs=1000u*f.payload[2];
                visionPixels=f.payload[1];
                memcpy(visionData,f.payload+3,f.length-3);
                visionData[f.length-3]=0;
            }
        } else if (commandOk && f.payload[0]==IOT_CONFIG_VIEW && f.length==3) {
            commandOk=!game.active() && !diagnostic && stored.settings.power;
            if (commandOk) {
                temporaryView=f.payload[1]; temporaryViewAt=now; temporaryViewMs=f.payload[2]*1000u;
            }
        } else if (commandOk && f.payload[0]==IOT_CONFIG_VIEW) {
            temporaryView=0;
            peripheralView=f.payload[1]; peripheralViewAt=now;
            game.exit(); diagnostic=0;
        } else if (commandOk) commandOk=peripheralsConfigure(f.payload,f.length,now);
        ack(commandOk,f.sequence);
        break;
    case TOTET_UART_IOT_REQUEST:
        if (f.length==1 && (f.payload[0]==IOT_SAMPLE_VERSION || f.payload[0]==IOT_EXTENDED_VERSION)) {
            uint8_t bytes[IOT_SAMPLE_BYTES];
            auto sample=peripheralsRead(now);
            sample.game_state=static_cast<uint8_t>(game.state());
            sample.game_kind=static_cast<uint8_t>(game.currentKind());
            sample.game_score=game.score();
            sample.game_high[0]=game.highScore(GameKind::Trail);
            sample.game_high[1]=game.highScore(GameKind::Loop);
            if (f.payload[0]==IOT_SAMPLE_VERSION && sample.game_kind>1) sample.game_kind=0;
            if (iot_sample_encode(&sample,bytes)) {
                bytes[0]=f.payload[0];
                send(TOTET_UART_IOT_SAMPLE,bytes,sizeof(bytes));
            }
        }
        break;
    case TOTET_UART_GAME_COMMAND:
        lastCommand=f.sequence;
        commandOk=iot_game_command_valid(f.payload,f.length);
        if (commandOk) {
            diagnostic=0;
            temporaryView=0;
            switch (f.payload[0]) {
            case IOT_GAME_EXIT: game.exit(); break;
            case IOT_GAME_MENU: game.menu(); break;
            case IOT_GAME_TRAIL: case IOT_GAME_LOOP:
                gameButtonSequence=peripheralsRead(now).button_sequence;
                game.start(f.payload[0]==IOT_GAME_TRAIL ? GameKind::Trail : GameKind::Loop,f.payload[1],now);
                break;
            case IOT_GAME_PAUSE:
                commandOk=game.state()==GameState::Playing || game.state()==GameState::Paused;
                if (commandOk) game.togglePause(now);
                break;
            default:
                gameButtonSequence=peripheralsRead(now).button_sequence;
                game.start(static_cast<GameKind>(f.payload[0]-IOT_GAME_PADDLE+2),f.payload[1],now);
                break;
            }
        }
        ack(commandOk,f.sequence);
        break;
    case TOTET_UART_HEARTBEAT: break;
    case TOTET_UART_GET_STATE: state(); break;
    case TOTET_UART_TIME_SYNC: {
        const bool first=!clockState.valid();
        if (f.length==4 && clockState.sync(display_read_u32(f.payload),monotonicMs()) && first) state();
        break;
    }
    case TOTET_UART_DNS_STATS:
        if (f.length==12) {
            dnsTotal=display_read_u32(f.payload); dnsBlocked=display_read_u32(f.payload+4); dnsFresh=true;
            snprintf(addressText,sizeof(addressText),"%u.%u.%u.%u",f.payload[8],f.payload[9],f.payload[10],f.payload[11]);
        }
        break;
    case TOTET_UART_SET_MODE: case TOTET_UART_SET_TEXT: case TOTET_UART_SET_BRIGHTNESS:
    case TOTET_UART_SET_SPEED: case TOTET_UART_SET_POWER: case TOTET_UART_CONFIG_UPDATE: {
        const uint32_t revision=stored.settings.revision;
        lastCommand=f.sequence;
        commandOk=f.type==TOTET_UART_CONFIG_UPDATE ? configure(f,now) : display_apply(&stored.settings,f.type,f.payload,f.length);
        if (commandOk && f.type==TOTET_UART_SET_MODE) { diagnostic=0; peripheralView=0; temporaryView=0; }
        ack(commandOk,f.sequence);
        if (commandOk && f.type!=TOTET_UART_CONFIG_UPDATE && revision!=stored.settings.revision) setDirty(now);
        break;
    }
    default: break;
    }
}

uint8_t keys()
{
    uint8_t result=0xff;
    for (unsigned row=0;row<4;++row) {
        pinMode(Rows[row],OUTPUT_OPEN_DRAIN); digitalWrite(Rows[row],LOW);
        for (unsigned col=0;col<4;++col) if (digitalRead(Cols[col])==LOW) {
            if (result!=0xff) { pinMode(Rows[row],INPUT); return 0xfe; }
            result=row*4+col;
        }
        pinMode(Rows[row],INPUT);
    }
    return result;
}

void action(uint8_t key,bool longPress,uint32_t now)
{
    if (key>=16) return;
    diagnostic=0;
    peripheralView=0;
    temporaryView=0;
    const char label=Keys[key];
    if (!game.active() && longPress && label=='A') {
        gameButtonSequence=peripheralsRead(now).button_sequence;
        game.menu();
        return;
    }
    if (game.active()) {
        if (!longPress) game.key(label,now);
        return;
    }
    bool changed=false;
    if (!longPress) {
        const uint32_t revision=stored.settings.revision;
        if (stored.mapping[key]<DISPLAY_MODE_COUNT) (void)display_apply(&stored.settings,TOTET_UART_SET_MODE,&stored.mapping[key],1);
        else (void)display_key(&stored.settings,Keys[key]);
        changed=stored.settings.revision!=revision;
        if ((changed || Keys[key]=='0') && stored.settings.mode==DISPLAY_STOPWATCH) { timerStarted=now; timerRunning=true; }
        if (changed && stored.settings.mode==DISPLAY_COUNTDOWN) { countdownStarted=now; countdownRunning=true; }
    } else if (Keys[key]=='0') { timerStarted=now; timerRunning=true; }
    if (online(now)) {
        const uint8_t payload[]={key,static_cast<uint8_t>(longPress)};
        send(TOTET_UART_KEY_EVENT,payload,sizeof(payload));
    }
    if (changed) setDirty(now);
}

void keypad(uint32_t now)
{
    if (now-lastScan<10) return;
    lastScan=now;
    const uint8_t pressed=keys();
    if (pressed==0xfe) { stable=candidate=0xfe; return; }
    if (stable==0xfe && pressed!=0xff) return;
    if (pressed!=candidate) { candidate=pressed; changedAt=now; }
    if (candidate!=stable && now-changedAt>=35) {
        if (stable<16 && !longSent) action(stable,false,now);
        stable=candidate; pressedAt=now; longSent=false;
    }
    if (stable<16 && !longSent && now-pressedAt>=650) { action(stable,true,now); longSent=true; }
}

void renderPeripheral(ScreenFrame &frame,uint32_t now,uint64_t ms)
{
    const iot_sample_t sample=peripheralsRead(now);
    uint8_t selected=temporaryView ? temporaryView : peripheralView;
    const uint32_t elapsed=now-(temporaryView ? temporaryViewAt : peripheralViewAt);
    if (selected==IOT_VIEW_CYCLE) {
        const unsigned stage=elapsed/3500%3;
        if (stage==0) {
            char label[11];
            if (clockState.labels(ms,label,false)) frame.clockText(label);
            else frame.text("NO SYNC",2);
            return;
        }
        selected=stage;
    }
    char label[12]="NO DATA";
    if (selected==IOT_VIEW_COLOR && (sample.valid&IOT_COLOR) && sample.color_calibrated && sample.color_age_ms<950) {
        snprintf(label,sizeof(label),"%s",iot_color_label(sample.rgb));
    }
    if ((sample.valid&IOT_ENVIRONMENT) && sample.environment_age_ms<3200) {
        if (selected==IOT_VIEW_TEMP) {
            const int t=sample.temperature_tenths;
            snprintf(label,sizeof(label),"%s%u.%uC",t<0?"-":"",unsigned(abs(t)/10),unsigned(abs(t)%10));
        } else if (selected==IOT_VIEW_HUMIDITY) snprintf(label,sizeof(label),"RH %u",sample.humidity_tenths/10);
    }
    frame.text(label,(32-int(strlen(label))*4+1)/2);
}

void render(uint32_t now,uint64_t ms)
{
    auto &s=stored.settings;
    const bool changed=effectTimer.mode!=s.mode;
    const uint64_t elapsed=effectTimer.elapsed(s.mode,ms);
    if (!changed && ms-lastFrame<(1000u+studio.fps-1)/studio.fps) return;
    lastFrame=ms;
    const uint32_t step=elapsed/(205-s.speed*18);
    ScreenFrame frame;
    char label[24]="";
    if (diagnostic && ms-diagnosticSince>=DiagnosticMs) diagnostic=0;
    if (temporaryView && now-temporaryViewAt>=temporaryViewMs) temporaryView=0;
    if (diagnostic) frame=diagnosticFrame(diagnostic,ms-diagnosticSince);
    else if (game.active()) game.render(frame,now);
    else if (temporaryView==VisionView) {
        if (visionPixels) memcpy(frame.columns,visionData,32);
        else if (strlen(visionData)>7) frame.scrollText(visionData,now-temporaryViewAt,8);
        else frame.text(visionData,(32-int(strlen(visionData))*4)/2);
    }
    else if (peripheralView || temporaryView) renderPeripheral(frame,now,ms);
    else switch (s.mode) {
    case DISPLAY_CLOCK: case DISPLAY_DATE: {
        char timeLabel[11];
        const bool date=s.mode==DISPLAY_DATE;
        if (!clockState.labels(ms,timeLabel,date)) frame.text("NO SYNC",2);
        else if (date) frame.scrollText(timeLabel,elapsed,s.speed);
        else frame.clockText(timeLabel);
        break;
    }
    case DISPLAY_TEXT:
        frame.scrollText(s.text,elapsed,s.speed,&studio.font); break;
    case DISPLAY_ADDRESS:
        if (online(now) && dnsFresh && (step/64)%2) {
            snprintf(label,sizeof(label),"D%lu B%lu",(unsigned long)dnsTotal,(unsigned long)dnsBlocked);
        } else strlcpy(label,online(now)?addressText:"OFFLINE",sizeof(label));
        frame.text(label,scrollX(elapsed,4*strlen(label),s.speed)); break;
    case DISPLAY_STOPWATCH: case DISPLAY_COUNTDOWN: {
        const uint32_t elapsed=s.mode==DISPLAY_STOPWATCH ? (timerRunning ? now-timerStarted:0) :
            (countdownRunning ? DefaultCountdownMs-min(DefaultCountdownMs,now-countdownStarted):DefaultCountdownMs);
        snprintf(label,sizeof(label),"%02lu:%02lu",(unsigned long)((elapsed/60000)%100),(unsigned long)((elapsed/1000)%60));
        frame.text(label,6); break;
    }
    case DISPLAY_PIXELS: memcpy(frame.columns,stored.pixels,32); break;
    case DISPLAY_PLAYLIST:
        if (studio.frameCount) memcpy(frame.columns,studio.frames[timelineFrame(elapsed,studio.durations,studio.frameCount)],32);
        else if (stored.frameCount) memcpy(frame.columns,stored.frames[(step/3)%stored.frameCount],32);
        break;
    default: renderEffect(frame,s.mode,step); break;
    }
    lastRendered=frame;
    screenShow(lastRendered,studio.orientation,s.brightness,diagnostic || game.active() || s.power);
}

void renderReport(uint64_t now)
{
    uint8_t data[DISPLAY_RENDER_BYTES]={};
    const auto &orientation=studio.orientation;
    const auto &settings=stored.settings;
    display_write_u32(data,settings.revision);
    display_write_u32(data+4,clockState.utc(now));
    display_write_u32(data+8,clockState.valid() ? min<uint64_t>(clockState.age(now),UINT32_MAX) : UINT32_MAX);
    data[12]=settings.mode; data[13]=diagnostic;
    data[14]=orientation.rotation; data[15]=orientation.mirror;
    memcpy(data+16,orientation.order,4);
    data[20]=studio.fps;
    data[21]=(diagnostic || game.active() || settings.power ? 1 : 0) | (hasNvs ? 2 : 0) | (dirty || studioDirty ? 4 : 0);
    memcpy(data+22,lastRendered.columns,32);
    send(TOTET_UART_DISPLAY_RENDER,data,sizeof(data));
}

void serialDiagnostic(uint64_t now)
{
    static char line[80];
    static size_t used;
    static bool overflow;
    for (unsigned i=0;i<16 && Serial.available();++i) {
        const char byte=Serial.read();
        if (byte=='\r') continue;
        if (byte=='\n') {
            line[used]=0;
            if (overflow) Serial.println("Console command too long");
            else if (localControlConsole(line)) {}
            else if (peripheralConsole(line,static_cast<uint32_t>(now))) {}
            else if (strcmp(line,"game")==0) {
                Serial.printf("Game state=%u score=%u highs=%u,%u\n",static_cast<unsigned>(game.state()),game.score(),
                    game.highScore(GameKind::Trail),game.highScore(GameKind::Loop));
            } else if (!strcmp(line,"game menu")) game.menu();
            else if (!strcmp(line,"game exit")) game.exit();
            else if (used==7 && !memcmp(line,"display",7)) {
                char date[11]="", time[11]="";
                clockState.labels(now,date);
                clockState.labels(now,time,false);
                Serial.printf("Display utc=%lu sync_age_ms=%llu local='%s %s' mode=%u chain=%u%u%u%u rotation=%u mirror=%u frame=",
                    (unsigned long)clockState.utc(now),(unsigned long long)(clockState.valid() ? clockState.age(now) : 0),
                    date,time,stored.settings.mode,studio.orientation.order[0],studio.orientation.order[1],
                    studio.orientation.order[2],studio.orientation.order[3],studio.orientation.rotation*90,
                    studio.orientation.mirror);
                for (uint8_t value:lastRendered.columns) Serial.printf("%02x",value);
                Serial.println();
            } else if (used==4 && !memcmp(line,"keys",4)) {
                unsigned idle=0;
                for (unsigned col=0;col<4;++col) if (digitalRead(Cols[col])==HIGH) idle |= 1u<<col;
                Serial.printf("Keypad idle=0x%x raw=%u stable=%u\n",idle,keys(),stable);
            } else if (used==6 && !memcmp(line,"diag ",5) && line[5]>='0' && line[5]<='6') {
                diagnostic=line[5]-'0'; diagnosticSince=now;
                Serial.printf("Diagnostic %u\n",diagnostic);
            } else if (used==15 && !memcmp(line,"orient ",7) && line[8]==' ' && line[10]==' ') {
                uint8_t data[12]={DISPLAY_STUDIO_SETTINGS};
                display_write_u32(data+1,stored.settings.revision);
                const uint8_t digits[]={7,9,11,12,13,14};
                for (unsigned p=0;p<sizeof(digits);++p) data[5+p]=line[digits[p]]-'0';
                data[11]=studio.fps;
                if (display_validate_config(data,sizeof(data))) {
                    studioConfig(data,now);
                    ++stored.settings.revision;
                    setDirty(static_cast<uint32_t>(now));
                    Serial.println("Orientation applied");
                } else Serial.println("Invalid orientation");
            }
            memset(line,0,sizeof(line)); used=0; overflow=false;
        } else if (used<sizeof(line)-1) line[used++]=byte;
        else overflow=true;
    }
}

bool validStudio(const StudioStored &value)
{
    if (value.version!=1 || !value.orientation.valid() || value.fps<10 || value.fps>60 ||
        value.frameCount>DISPLAY_FRAME_CAP) return false;
    for (unsigned i=0;i<value.frameCount;++i)
        if (value.durations[i]<DISPLAY_MIN_DURATION || value.durations[i]>DISPLAY_MAX_DURATION) return false;
    return true;
}

void localCommand(const LocalCommand &command,uint32_t now)
{
    temporaryView=0;
    switch (command.kind) {
    case LocalAction::View:
        game.exit();
        diagnostic=0;
        peripheralViewAt=now;
        peripheralView=command.value==5 ? IOT_VIEW_OFF : command.value;
        if (command.value==5 && stored.settings.mode!=DISPLAY_CLOCK) {
            stored.settings.mode=DISPLAY_CLOCK;
            ++stored.settings.revision;
            setDirty(now);
        }
        break;
    case LocalAction::Game: game.start(static_cast<GameKind>(command.value),command.level,now); break;
    case LocalAction::Key: if (game.active()) game.key(command.value,now); break;
    case LocalAction::Menu: game.menu(); break;
    case LocalAction::Exit: game.exit(); peripheralView=IOT_VIEW_OFF; break;
    }
}
}

void setup()
{
    Serial.begin(115200);
    bootId=esp_random() | 1;
    memset(stored.mapping,0xff,sizeof(stored.mapping));
    hasNvs=nvs.begin("totet-display",false);
    if (hasNvs) {
        savedHighScores=nvs.getUInt("game-hi",0);
        if ((savedHighScores>>16)<=253 && (savedHighScores&65535)<=253) {
            game.restoreScores(savedHighScores>>16,savedHighScores&65535);
        }
        if (nvs.getBytesLength("game-arcade") == sizeof(savedArcadeScores) &&
            nvs.getBytes("game-arcade",savedArcadeScores,sizeof(savedArcadeScores)) == sizeof(savedArcadeScores))
            game.restoreArcadeScores(savedArcadeScores);
    }
    if (hasNvs && nvs.getBytesLength("state")==sizeof(Stored)) {
        Stored saved;
        if (nvs.getBytes("state",&saved,sizeof(saved))==sizeof(saved) && saved.version==PersistVersion &&
            saved.settings.mode<DISPLAY_MODE_COUNT && saved.settings.brightness<=15 && saved.settings.speed>=1 &&
            saved.settings.speed<=10 && saved.settings.power<=1 && saved.settings.text[DISPLAY_TEXT_CAP]==0 &&
            saved.frameCount<=DISPLAY_FRAME_CAP) stored=saved;
    }
    if (hasNvs && nvs.getBytesLength("studio")==sizeof(StudioStored)) {
        StudioStored saved;
        if (nvs.getBytes("studio",&saved,sizeof(saved))==sizeof(saved) && validStudio(saved)) studio=saved;
    }
    for (uint8_t pin:Rows) pinMode(pin,INPUT);
    for (uint8_t pin:Cols) pinMode(pin,INPUT_PULLUP);
    if (!screenBegin()) Serial.println("MAX7219 SPI initialization failed");
    masterSerial.setTxBufferSize(512);
    masterSerial.begin(115200,SERIAL_8N1,33,32);
    peripheralsBegin();
    Serial.println("TOTET Smart Display 0.5.0-alpha.1 ready");
}

void loop()
{
    const uint32_t now=millis();
    for (unsigned i=0;i<128 && masterSerial.available();++i) {
        totet_uart_frame_t frame;
        if (totet_uart_read(&reader,(uint8_t)masterSerial.read(),&frame)==TOTET_UART_FRAME) receive(frame,now);
    }
    if (online(now) && now-lastHeartbeat>=HeartbeatMs) {
        lastHeartbeat=now;
        uint8_t bytes[4]; display_write_u32(bytes,stored.settings.revision);
        send(TOTET_UART_HEARTBEAT,bytes,sizeof(bytes));
    }
    if (hasNvs && (dirty || studioDirty) && now-dirtyAt>=SaveDelayMs) {
        dirtyAt=now;
        if (studioDirty) studioDirty=nvs.putBytes("studio",&studio,sizeof(studio))!=sizeof(studio);
        if (dirty && !studioDirty) dirty=nvs.putBytes("state",&stored,sizeof(stored))!=sizeof(stored);
    }
    keypad(now);
    peripheralsTick(now);
    LocalCommand local;
    if (localControlNext(local)) localCommand(local,now);
    if (game.active()) {
        const auto input=peripheralsRead(now);
        if (input.valid&IOT_JOYSTICK) {
            const uint8_t direction=max(abs(input.x),abs(input.y))>=150 ? input.direction : IOT_CENTER;
            if (direction && (direction!=previousDirection || now-gameInputAt>=140)) {
                game.direction(static_cast<GameDirection>(direction-1));
                gameInputAt=now;
            }
            previousDirection=direction;
            if ((input.enabled&IOT_SWITCH) && input.button_sequence!=gameButtonSequence) {
                gameButtonSequence=input.button_sequence;
                if (input.button_event==IOT_SHORT) game.confirm(now);
                if (input.button_event==IOT_LONG) game.togglePause(now);
            }
        }
        game.update(now);
    }
    static uint32_t scoreCheckAt;
    if (hasNvs && now-scoreCheckAt>=1000 && (game.state()==GameState::Off || game.state()==GameState::Over || game.state()==GameState::Won)) {
        scoreCheckAt=now;
        const uint32_t highs=static_cast<uint32_t>(game.highScore(GameKind::Trail))<<16 | game.highScore(GameKind::Loop);
        if (highs!=savedHighScores) {
            if (nvs.putUInt("game-hi",highs)==sizeof(highs)) savedHighScores=highs;
            else Serial.println("Game high score save failed");
        }
        uint8_t arcadeScores[ArcadeGames::Count];
        game.copyArcadeScores(arcadeScores);
        if (memcmp(arcadeScores,savedArcadeScores,sizeof(arcadeScores))!=0) {
            if (nvs.putBytes("game-arcade",arcadeScores,sizeof(arcadeScores))==sizeof(arcadeScores))
                memcpy(savedArcadeScores,arcadeScores,sizeof(arcadeScores));
            else Serial.println("Arcade high score save failed");
        }
    }
    const uint64_t ms=monotonicMs();
    render(now,ms);
    static uint32_t localReportAt;
    if (now-localReportAt>=250) {
        localReportAt=now;
        auto current=peripheralsRead(now);
        current.game_score=game.score();
        current.game_kind=static_cast<uint8_t>(game.currentKind());
        current.game_state=static_cast<uint8_t>(game.state());
        localControlReport(current,lastRendered.columns);
    }
    if (online(now) && now-lastReport>=500) {
        lastReport=now;
        renderReport(ms);
    }
    serialDiagnostic(ms);
    yield();
}
