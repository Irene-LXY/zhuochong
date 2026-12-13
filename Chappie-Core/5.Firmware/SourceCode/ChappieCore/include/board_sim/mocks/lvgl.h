#pragma once
#include "Arduino.h"
typedef union {uint16_t full;} lv_color_t;
struct lv_area_t {int x1,y1,x2,y2;};
struct lv_disp_draw_buf_t {lv_color_t *first=nullptr,*second=nullptr;uint32_t size=0;};
struct lv_disp_drv_t {
    int hor_res=0,ver_res=0,full_refresh=0;
    lv_disp_draw_buf_t* draw_buf=nullptr;
    void (*flush_cb)(lv_disp_drv_t*,const lv_area_t*,lv_color_t*)=nullptr;
};
inline lv_disp_drv_t registeredDisplay;
inline int flushAcks=0;
inline void lv_disp_draw_buf_init(lv_disp_draw_buf_t* b,lv_color_t* a,lv_color_t* c,uint32_t n){b->first=a;b->second=c;b->size=n;}
inline void lv_disp_drv_init(lv_disp_drv_t* d){*d=lv_disp_drv_t{};}
inline void lv_disp_drv_register(lv_disp_drv_t* d){registeredDisplay=*d;}
inline void lv_disp_flush_ready(lv_disp_drv_t*){++flushAcks;}
