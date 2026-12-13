// Real USB/Wi-Fi translation unit. Never includes mock driver headers.
#include <Arduino.h>
#include <ArduinoJson.h>
#include "board_sim/api.h"
#include "board_sim/models.h"
#include "board_sim/cli.h"
using namespace BoardSim;
namespace {
Clock virtualClock;Pomodoro pomo;
bool sound=true,beepActive=false;uint32_t beepUntil=0;int brightness=50;
int lastX=-1,lastY=-1;bool held=false;String pet="idle";
String weatherName,weatherError;float temperature=0;bool weatherValid=false;uint32_t weatherAt=0;
void output(JsonDocument& doc){doc["mode"]="simulation";doc["physical_peripherals_driven"]=false;Serial.print("[SIM_JSON] ");serializeJson(doc,Serial);Serial.println();}
void error(const char* message){StaticJsonDocument<384>d;d["event"]="error";d["message"]=message;output(d);}
void notice(const char* event){StaticJsonDocument<256>d;d["event"]=event;output(d);}
void stopBeep(){pwm(brightness,false);beepActive=false;notice("beep_stopped");}
void requestBeep(uint32_t now){if(!sound){notice("beep_muted");return;}pwm(brightness,true);beepActive=true;beepUntil=now+100;notice("beep_requested_100ms");}
void finished(uint32_t now){pet="celebrate";notice("pomodoro_done");requestBeep(now);}
void status(){
    StaticJsonDocument<1024>d;d["event"]="status";d["clock_valid"]=virtualClock.valid;
    if(virtualClock.valid){char t[32];snprintf(t,sizeof(t),"%04d-%02d-%02d %02d:%02d:%02d",virtualClock.year,virtualClock.month,virtualClock.day,virtualClock.hour,virtualClock.minute,virtualClock.second);d["virtual_time"]=t;}
    d["pomo_state"]=pomo.name();d["remaining_ms"]=pomo.remaining;d["beep_active"]=beepActive;d["sound"]=sound;d["brightness"]=brightness;
    d["pet"]=pet;d["weather_valid"]=weatherValid;d["weather_error"]=weatherError.c_str();d["weather_cached"]=weatherValid && weatherError.length()>0;
    if(weatherValid){d["weather"]=weatherName.c_str();d["temperature"]=temperature;d["weather_age_ms"]=uint32_t(millis()-weatherAt);}
    output(d);
}
void reset(){virtualClock.reset();pomo.reset();sound=true;beepActive=false;brightness=50;held=false;lastX=lastY=-1;pet="idle";weatherValid=false;weatherName="";weatherError="";}
bool integer(const char* s,int& result){if(!s || !*s)return false;char* end=nullptr;long v=strtol(s,&end,10);if(*end || v<-2147483647L || v>2147483647L)return false;result=int(v);return true;}
void selftest(){
    int passed=0,failed=0;
    auto check=[&](const char* name,bool ok){StaticJsonDocument<256>d;d["event"]="check";d["name"]=name;d["passed"]=ok;output(d);if(ok)++passed;else ++failed;};
    for(int fault=0;fault<4;++fault){auto r=power(fault);char n[40];snprintf(n,sizeof(n),"pmu_fault_%d",fault);check(n,fault==0?(r.ok && r.voltageReg==0xC5 && r.enableReg==0x85):(!r.ok && (fault==3?r.writes==1:r.writes==0)));}
    auto t=touch(120,200,true,0);check("touch_valid",t.ready&&t.valid&&t.x==120&&t.y==200);
    t=touch(240,200,true,0);check("touch_outside",!t.valid);
    t=touch(0,0,false,0);check("touch_release",!t.pressed);
    t=touch(0,0,true,1);check("touch_missing_timeout",!t.ready&&t.waited==3000);
    t=touch(0,0,true,2);check("touch_short_read",!t.valid);
    for(int mode=0;mode<3;++mode){auto r=display(mode);char n[40];snprintf(n,sizeof(n),"display_mode_%d",mode);check(n,r.initialized && r.full==(mode==0) && r.capacity==uint32_t(240*(mode==0?280:24)) && r.pixels==12 && r.acks==2 && r.paused && (mode!=2||r.frees==1));}
    auto w=pwm(50,true);check("pwm_order_and_channels",w.order&&w.buzzerChannel==0&&w.backlightChannel==7&&w.duty==127);
    Clock c;check("reject_invalid_date",!c.set(2026,2,29,0,0,0,0));c.set(2028,2,28,23,59,59,0);c.advance(1);check("leap_day",c.day==29&&c.hour==0);
    c.set(2026,12,31,23,59,59,0);c.advance(1);check("new_year",c.year==2027&&c.month==1&&c.day==1);
    Pomodoro p;p.start(1,0xFFFFFF00u);check("pomo_wrap",p.tick(0x000002E8u)&&p.state==Pomodoro::Done);
    p.start(5,0);p.pause(1000);p.tick(5000);check("pomo_pause",p.remaining==4000);p.resume(6000);check("pomo_resume",p.tick(10000));
    StaticJsonDocument<256>d;d["event"]="test_summary";d["passed"]=passed;d["failed"]=failed;output(d);
}
}
void boardSimBegin(){Serial.println("[SIM] Mock peripherals only. USB and Wi-Fi are real. No LCD/PMU/PWM pins driven.");Serial.println("[SIM] Commands: sim help | sim test | sim status | sim reset");}
void boardSimTick(uint32_t now){virtualClock.tick(now);if(pomo.tick(now))finished(now);if(beepActive && int32_t(now-beepUntil)>=0)stopBeep();}
bool boardSimCommand(const String& command){
    if(command!="sim" && !command.startsWith("sim "))return false;
    if(command=="sim" || command=="sim help"){
        Serial.println("[SIM] sim test | status | reset");
        Serial.println("[SIM] sim power ok|nack|short|mismatch");
        Serial.println("[SIM] sim display full|missing|partial");
        Serial.println("[SIM] sim touch X Y down|up|missing|short (0..4095)");
        Serial.println("[SIM] Demo start button: 80<=X<160,180<=Y<240; rising press starts 5-second demo.");
        Serial.println("[SIM] sim brightness 0..100 | sim sound on|off | sim beep");
        Serial.println("[SIM] sim time YYYY-MM-DD HH:MM:SS | sim time fail|reset");
        Serial.println("[SIM] sim advance 0..2678400 (virtual clock only)");
        Serial.println("[SIM] sim weather {\"weather\":\"Sunny\",\"temperature\":25}");
        Serial.println("[SIM] sim weather fail | sim pomo start 1..3600|pause|resume|reset");return true;
    }
    if(command=="sim test"){selftest();return true;}
    if(command=="sim status"){status();return true;}
    if(command=="sim reset"){reset();notice("reset");return true;}
    if(command.startsWith("sim weather ")){
        String raw=command.substring(12);
        if(raw=="fail"){weatherError="injected_request_failure";notice("weather_failed");return true;}
        StaticJsonDocument<1024>input;auto e=deserializeJson(input,raw.c_str());
        if(e || !input["weather"].is<const char*>() || !input["temperature"].is<float>()){error("weather requires JSON string weather and numeric temperature");return true;}
        String name=String(input["weather"].as<const char*>());float value=input["temperature"].as<float>();
        if(name.length()<1 || name.length()>64 || !isfinite(value) || value<-100 || value>100){error("weather fields out of range");return true;}
        weatherName=name;temperature=value;weatherValid=true;weatherError="";weatherAt=millis();notice("weather_updated");return true;
    }
    if(command.startsWith("sim time ")){
        String raw=command.substring(9);
        if(raw=="fail"){notice("time_sync_failed_previous_time_retained");return true;}
        if(raw=="reset"){virtualClock.reset();notice("clock_waiting_for_sync");return true;}
        int y,m,d,h,n,s;char extra;
        if(sscanf(raw.c_str(),"%d-%d-%d %d:%d:%d%c",&y,&m,&d,&h,&n,&s,&extra)!=6 || !virtualClock.set(y,m,d,h,n,s,millis()))error("invalid date/time (years 2000..2099)");else notice("virtual_time_set");return true;
    }
    char text[1025];command.toCharArray(text,sizeof(text));char* tok[8]{};int count=0;char* save=nullptr;
    for(char* p=strtok_r(text," ",&save);p && count<8;p=strtok_r(nullptr," ",&save))tok[count++]=p;
    if(count==3 && String(tok[1])=="power"){
        String f=tok[2];int fault=f=="ok"?0:f=="nack"?1:f=="short"?2:f=="mismatch"?3:-1;
        if(fault<0){error("unknown power scenario");return true;}auto r=power(fault);StaticJsonDocument<384>d;d["event"]="power";d["ok"]=r.ok;d["reg28"]=r.voltageReg;d["reg12"]=r.enableReg;d["writes"]=r.writes;d["display_allowed"]=r.ok;output(d);return true;
    }
    if(count==3 && String(tok[1])=="display"){
        String s=tok[2];int mode=s=="full"?0:s=="missing"?1:s=="partial"?2:-1;
        if(mode<0){error("unknown display scenario");return true;}auto r=display(mode);StaticJsonDocument<512>d;d["event"]="display";d["full_refresh"]=r.full;d["buffer_pixels"]=r.capacity;d["partial_frees"]=r.frees;d["rectangle_pixels"]=r.pixels;d["flush_acks"]=r.acks;d["paused_no_pixels"]=r.paused;d["buffers_are_tokens"]=true;output(d);return true;
    }
    if(count==5 && String(tok[1])=="touch"){
        int x,y;if(!integer(tok[2],x)||!integer(tok[3],y)||x<0||y<0||x>4095||y>4095){error("raw coordinates must be 0..4095");return true;}
        String action=tok[4];if(action!="down"&&action!="up"&&action!="missing"&&action!="short"){error("invalid touch action");return true;}
        auto r=touch(x,y,action!="up",action=="missing"?1:action=="short"?2:0);
        bool pressed=r.pressed&&r.valid;bool clicked=pressed&&!held&&r.x>=80&&r.x<160&&r.y>=180&&r.y<240;held=pressed;
        if(pressed){lastX=r.x;lastY=r.y;pet="happy";}if(clicked)pomo.start(5,millis());
        StaticJsonDocument<512>d;d["event"]="touch";d["pressed"]=pressed;d["x"]=r.x;d["y"]=r.y;d["demo_start_clicked"]=clicked;d["virtual_wait_ms"]=r.waited;output(d);return true;
    }
    if(count==3 && String(tok[1])=="brightness"){
        int b;if(!integer(tok[2],b)||b<0||b>100){error("brightness must be 0..100");return true;}brightness=b;auto r=pwm(b,false);StaticJsonDocument<256>d;d["event"]="brightness";d["percent"]=b;d["duty"]=r.duty;output(d);return true;
    }
    if(count==3 && String(tok[1])=="sound"){
        if(String(tok[2])!="on"&&String(tok[2])!="off"){error("sound must be on/off");return true;}sound=String(tok[2])=="on";if(!sound&&beepActive)stopBeep();notice("sound_set");return true;
    }
    if(command=="sim beep"){requestBeep(millis());return true;}
    if(count==3 && String(tok[1])=="advance"){
        int s;if(!integer(tok[2],s)||s<0||s>2678400){error("advance range is 0..2678400 seconds");return true;}virtualClock.tick(millis());if(!virtualClock.advance(s))error("set virtual clock first");else notice("virtual_time_advanced");return true;
    }
    if(count>=3 && String(tok[1])=="pomo"){
        String a=tok[2];if(a=="start"&&count==4){int sec;if(!integer(tok[3],sec)||!pomo.start(sec,millis()))error("demo seconds must be 1..3600");else notice("pomo_started");return true;}
        if(count==3&&a=="pause"){auto now=millis();bool done=pomo.tick(now);if(done)finished(now);if(!pomo.pause(now))error("not running");else notice("pomo_paused");return true;}
        if(count==3&&a=="resume"){if(!pomo.resume(millis()))error("not paused");else notice("pomo_resumed");return true;}
        if(count==3&&a=="reset"){pomo.reset();if(beepActive)stopBeep();notice("pomo_reset");return true;}
    }
    error("unknown simulation command; use sim help");return true;
}
