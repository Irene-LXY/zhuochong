// The two benchmark builds replay the same UI with a 24-row RGB565 buffer.
#include <Arduino.h>
#include <esp_heap_caps.h>
#include <esp_timer.h>
#include <algorithm>
#include <cstdarg>
#include <cstring>
#include "lvgl.h"
#include "ui.hpp"
#ifdef CATMATE_SPI_LCD
#include "spi_display.hpp"
#endif

namespace {
using namespace catmate;
constexpr int width=240,height=280,stripRows=24;
static_assert(sizeof(lv_color_t)==2,"Benchmark requires RGB565");
lv_color_t strip[width*stripRows];
lv_point_t pointer{};
bool pressed=false;
Environment environment;
uint64_t nowMs(){return esp_timer_get_time()/1000;}
uint32_t previousTick=0,frameCount=0;
int64_t renderStart=0,lastFrame=0;
unsigned currentRound=0;
struct Window {
    bool active=false;
    unsigned frames=0,gaps=0;
    int64_t last=0;
    uint32_t intervals[96]{},drawMax=0;
} window;
#ifdef CATMATE_SPI_LCD
uint32_t frameSpiUs=0,maxSpiUs=0;
int64_t firstFrame=0;
#endif

void logLine(const char* fmt,...) {
    char buf[256];va_list args;
    va_start(args,fmt);vsnprintf(buf,sizeof(buf),fmt,args);va_end(args);
    Serial0.println(buf);
    if(Serial) Serial.println(buf);
}
void flush(lv_disp_drv_t* drv,const lv_area_t* area,lv_color_t* pixels) {
#ifdef CATMATE_SPI_LCD
    if(spi_display::clockMHz){
        const int64_t start=esp_timer_get_time();
        spi_display::write(area->x1,area->y1,lv_area_get_width(area),lv_area_get_height(area),pixels);
        frameSpiUs+=static_cast<uint32_t>(esp_timer_get_time()-start);
    }
#endif
    if(lv_disp_flush_is_last(drv)){
        lastFrame=esp_timer_get_time();++frameCount;
        if(window.active){
            if(window.frames && window.gaps<96)
                window.intervals[window.gaps++]=static_cast<uint32_t>(lastFrame-window.last);
#ifdef CATMATE_SPI_LCD
            if(window.frames==0)firstFrame=lastFrame;
            maxSpiUs=std::max(maxSpiUs,frameSpiUs);
#endif
            window.last=lastFrame;++window.frames;
            window.drawMax=std::max(window.drawMax,static_cast<uint32_t>(lastFrame-renderStart));
        }
    }
    lv_disp_flush_ready(drv);
}
void pump(){
    uint32_t t=static_cast<uint32_t>(nowMs());
    lv_tick_inc(t-previousTick);previousTick=t;
    tick();lv_timer_handler();delay(1);
}
void runFor(unsigned ms){
    const uint64_t end=nowMs()+ms;
    while(nowMs()<end)pump();
}
bool hasText(lv_obj_t* obj,const char* target){
    if(lv_obj_check_type(obj,&lv_label_class) && !strcmp(lv_label_get_text(obj),target))return true;
    for(unsigned i=0;i<lv_obj_get_child_cnt(obj);++i)
        if(hasText(lv_obj_get_child(obj,i),target))return true;
    return false;
}
bool expect(const char* target,unsigned timeout){
    const uint64_t end=nowMs()+timeout;
    do {
        if(hasText(lv_scr_act(),target)) return true;
        pump();
    } while(nowMs()<end);
    logLine("FAIL round=%u expected=%s",currentRound,target);
    return false;
}
void pressAt(int x,int y){
    pointer={static_cast<lv_coord_t>(x),static_cast<lv_coord_t>(y)};
    pressed=true;runFor(90);
}
void tap(int x,int y){
    pressAt(x,y);pressed=false;runFor(85);
}
void measure(const char* name,unsigned ms){
#ifdef CATMATE_SPI_LCD
    maxSpiUs=0;
#endif
    window={};window.active=true;
    runFor(ms);window.active=false;
    std::sort(window.intervals,window.intervals+window.gaps);
    int p95=-1,worst=-1;
    if(window.gaps){
        p95=window.intervals[(95*window.gaps+99)/100-1];
        worst=window.intervals[window.gaps-1];
    }
#ifdef CATMATE_SPI_LCD
    const double fps=window.frames>=2?1e6*(window.frames-1)/(window.last-firstFrame):0;
    logLine("ANIM round=%u scene=%s frames=%u fps=%.2f gap_p95_us=%d gap_max_us=%d render_flush_max_us=%u spi_max_us=%u",
            currentRound,name,window.frames,fps,p95,worst,window.drawMax,maxSpiUs);
#else
    logLine("ANIM round=%u scene=%s frames=%u gap_p95_us=%d gap_max_us=%d draw_max_us=%u",
        currentRound,name,window.frames,p95,worst,window.drawMax);
#endif
}
bool openPage(int x,int y,const char* target,const char* name){
    pressAt(x,y);pressed=false;
    const int64_t start=esp_timer_get_time();
    // Observe the target tree before the LVGL refresh that paints it.
    const uint64_t end=nowMs()+2500;
    while(nowMs()<end){
        uint32_t t=static_cast<uint32_t>(nowMs());
        lv_tick_inc(t-previousTick);previousTick=t;
        tick();
        const bool ready=hasText(lv_scr_act(),target);
        const uint32_t before=frameCount;
        lv_timer_handler();
        if(ready && frameCount!=before){
            logLine("PAGE round=%u scene=%s release_to_frame_us=%lu",currentRound,name,
                    static_cast<unsigned long>(lastFrame-start));
            return true;
        }
        delay(1);
    }
    logLine("FAIL round=%u page=%s",currentRound,name);return false;
}
void mountHome(bool rain){
    environment={};environment.date="2026-03-01";environment.clock="10:00";environment.clockSynced=true;
    environment.weatherStatus=WeatherStatus::Sample;environment.network="已连接";
    environment.sky=rain?Sky::Rain:Sky::Unknown;environment.weather=rain?"小雨 15°":"暂无天气";
    pressed=false;
    mount({nowMs,[](const Preferences&){},[](unsigned,unsigned){},[](){return environment;},
           [](){},[](){},[](int)->uint32_t{return 0;},[](int,uint32_t){}},{},true);
    runFor(150);
}
bool roundTrip(){
    mountHome(false);
    tap(175,248);tap(175,248);tap(55,248);
    if(!expect("一起安静读书",800))return false;
    runFor(400);tap(108,100);
    if(!expect("再摸一下吧",1500))return false;
    measure("pet",350);
    if(!expect("一起安静读书",2500))return false;
    measure("back_to_focus",350);
    if(!expect("收获一颗番茄",12000))return false;
    measure("celebrate",350);
    if(!expect("休息一会儿",3500))return false;
    measure("rest",350);
    mountHome(true);measure("rain_home",1200);
    if(!openPage(50,248,"书房工具","menu") ||
       !openPage(175,75,"2026 年 3 月","calendar") ||
       !openPage(205,64,"2026 年 4 月","next_month"))return false;
    logLine("MEM round=%u internal_free=%u internal_min_since_boot=%u",currentRound,
        static_cast<unsigned>(heap_caps_get_free_size(MALLOC_CAP_INTERNAL|MALLOC_CAP_8BIT)),
        static_cast<unsigned>(heap_caps_get_minimum_free_size(MALLOC_CAP_INTERNAL|MALLOC_CAP_8BIT)));
    return true;
}
void runBench(unsigned rounds){
#ifdef CATMATE_SPI_LCD
    if(!spi_display::clockMHz){logLine("Select spi5, check the screen, then type bench.");return;}
    logLine("DISPLAY panel=ST7789T3 requested_spi_MHz=%u flush=blocking",spi_display::clockMHz);
#endif
    logLine("START rounds=%u chip=%s cpu_MHz=%u flash_bytes=%u psram_bytes=%u screen=240x280 rgb565 strip_rows=24",
            rounds,ESP.getChipModel(),getCpuFrequencyMhz(),ESP.getFlashChipSize(),ESP.getPsramSize());
    for(currentRound=1;currentRound<=rounds;currentRound++)if(!roundTrip())return;
    logLine("DONE rounds=%u (replay complete; judge timing from ANIM and PAGE)",rounds);
}
void readCommand(Stream& stream,char (&line)[16],size_t& used){
    while(stream.available()){
        const int c=stream.read();
        if(c=='\r'||c=='\n'){
            if(!used)continue;
            line[used]=0;used=0;
            if(!strcmp(line,"bench"))runBench(1);
            else if(!strcmp(line,"bench20"))runBench(20);
#ifdef CATMATE_SPI_LCD
            else if(!strcmp(line,"spi5")||!strcmp(line,"spi20")||!strcmp(line,"spi40")){
                const unsigned requested=atoi(line+3);
                if(spi_display::begin(requested,strip,stripRows))
                    logLine("Requested %u MHz. Check RGB bars (left to right) and white border before bench.",requested);
                else logLine("Display init failed. Check board power and pin map.");
            }
            else logLine("Commands: spi5 / spi20 / spi40 / bench / bench20");
#else
            else logLine("Commands: bench / bench20 (press Enter)");
#endif
        } else if(c>=32 && used<sizeof(line)-1)line[used++]=static_cast<char>(c);
    }
}
}
void setup(){
    Serial.begin(115200);Serial0.begin(115200);
    lv_init();
    static lv_disp_draw_buf_t buf;
    lv_disp_draw_buf_init(&buf,strip,nullptr,width*stripRows);
    static lv_disp_drv_t disp;
    lv_disp_drv_init(&disp);disp.draw_buf=&buf;disp.hor_res=width;disp.ver_res=height;
    disp.flush_cb=flush;disp.render_start_cb=[](lv_disp_drv_t*){renderStart=esp_timer_get_time();
#ifdef CATMATE_SPI_LCD
        frameSpiUs=0;
#endif
    };
    lv_disp_drv_register(&disp);
    static lv_indev_drv_t input;
    lv_indev_drv_init(&input);input.type=LV_INDEV_TYPE_POINTER;
    input.read_cb=[](lv_indev_drv_t*,lv_indev_data_t* d){
        d->point=pointer;d->state=pressed?LV_INDEV_STATE_PRESSED:LV_INDEV_STATE_RELEASED;
    };
    lv_indev_drv_register(&input);
    previousTick=static_cast<uint32_t>(nowMs());
#ifdef CATMATE_SPI_LCD
    logLine("CatMate SPI ready. Power the panel, then enter spi5 for RGB bars.");
#else
    logLine("CatMate headless ready. Type bench or bench20, then Enter.");
#endif
}
void loop(){
    static char usbLine[16]{},uartLine[16]{};
    static size_t usbUsed=0,uartUsed=0;
    readCommand(Serial,usbLine,usbUsed);readCommand(Serial0,uartLine,uartUsed);delay(2);
}
