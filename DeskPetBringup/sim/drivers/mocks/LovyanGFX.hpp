#pragma once
#include "Arduino.h"
namespace lgfx {
struct Config {
    int spi_host=0,spi_mode=0,freq_write=0,freq_read=0,dma_channel=0;
    bool spi_3wire=false,use_lock=false;
    int pin_sclk=-1,pin_mosi=-1,pin_miso=-1,pin_dc=-1;
    int pin_cs=-1,pin_rst=-1,pin_busy=-1,panel_width=0,panel_height=0;
    int offset_x=0,offset_y=0,offset_rotation=0,dummy_read_pixel=0,dummy_read_bits=0;
    bool readable=false,invert=false,rgb_order=false,dlen_16bit=false,bus_shared=false;
    int pin_bl=-1,freq=0,pwm_channel=-1;
};
inline Config busConfig,panelConfig,lightConfig;
struct Bus_SPI {Config config(){return busConfig;}void config(Config c){busConfig=c;}};
struct Light_PWM {Config config(){return lightConfig;}void config(Config c){lightConfig=c;}};
struct Panel_ST7789 {
    Config config(){return panelConfig;}void config(Config c){panelConfig=c;}
    void setBus(Bus_SPI*){}void setLight(Light_PWM*){}
};
inline int draws=0,windowX=0,windowY=0,windowW=0,windowH=0,pixels=0;
inline bool initOK=true;
inline int inits=0, brightness=0;
struct LGFX_Device {
    void setPanel(Panel_ST7789*){}bool init(){++inits;return initOK;}void setBrightness(uint8_t b){brightness=b;}void fillScreen(int){}
    void startWrite(){}void endWrite(){}
    void setAddrWindow(int x,int y,int w,int h){windowX=x;windowY=y;windowW=w;windowH=h;}
    void pushPixels(uint16_t*,uint32_t n,bool){++draws;pixels=int(n);}
};
}
