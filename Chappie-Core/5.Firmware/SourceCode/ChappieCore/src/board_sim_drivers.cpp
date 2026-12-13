// Deliberately isolated translation unit: actual drivers + mock peripherals.
#if !defined(DESKPET_SIM_NATIVE) || defined(DESKPET_SIM_CLI_HOST)
#include <Arduino.h>
#endif
#define DESKPET_SIM_DRIVER_TU 1
#include "board_sim/api.h"
#include "board_sim/mocks/runtime.h"
#define TwoWire SimTwoWire
#define Wire SimWire
#define I2C_PORT SimI2CPort
#define GPIO_PORT SimGPIOPort
#define CTP SimCTP
#include "ChappieCore/HARDWARE-PORT/I2C_PORT/I2C_PORT.cpp"
#include "ChappieCore/HARDWARE-PORT/GPIO_PORT/GPIO_PORT.cpp"
#include "ChappieCore/CTP_driver/CTP_driver.hpp"
#include "ChappieCore/lv_porting/lv_port_disp.cpp"
namespace BoardSim {
class Bus:public I2C_PORT { public:using I2C_PORT::_I2C_init;using I2C_PORT::_I2C_readBuff;using I2C_PORT::_I2C_write1Byte; };
class Pwm:public GPIO_PORT { public:using GPIO_PORT::_GPIO_PWM_init;using GPIO_PORT::_GPIO_PWM_setDuty; };
PowerResult power(int fault){
    SimMock::reset();TwoWire wire;wire.present=fault!=1;wire.shortRead=fault==2?0:-1;wire.ignoreWrites=fault==3;
    wire.regs[0x28]=0xA5;wire.regs[0x12]=0x81;
    Bus bus;bus._I2C_init(&wire,0x34);PowerResult r;uint8_t value=0;
    // Register algorithm follows the supplied hardware handoff, mock-only.
    bool ok=bus._I2C_readBuff(0x28,1,&value);
    if(ok)ok=bus._I2C_write1Byte(0x28,uint8_t((value&0x0F)|0xC0));
    if(ok)ok=bus._I2C_readBuff(0x28,1,&value) && (value&0xF0)==0xC0;
    if(ok)ok=bus._I2C_readBuff(0x12,1,&value);
    if(ok)ok=bus._I2C_write1Byte(0x12,uint8_t(value|0x04));
    if(ok)ok=bus._I2C_readBuff(0x12,1,&value) && (value&0x04)!=0;
    r.ok=ok;r.voltageReg=wire.regs[0x28];r.enableReg=wire.regs[0x12];r.writes=wire.writes;return r;
}
TouchResult touch(int x,int y,bool pressed,int fault){
    SimMock::reset();TwoWire wire;wire.present=fault!=1;CTP ctp;TouchResult r;
    r.ready=ctp.begin(&wire);r.waited=SimMock::now;
    if(fault==2)wire.shortRead=0;
    wire.regs[2]=pressed?1:0;
    wire.regs[3]=uint8_t((x>>8)&15);wire.regs[4]=uint8_t(x);
    wire.regs[5]=uint8_t((y>>8)&15);wire.regs[6]=uint8_t(y);
    r.pressed=ctp.is_touched();
    if(r.pressed)r.valid=ctp.get_touch_pos(&r.x,&r.y);
    return r;
}
DisplayResult display(int mode){
    SimMock::reset();SimMock::psram=mode!=1;SimMock::failAllocation=mode==2?2:0;
    flushAcks=0;lgfx::draws=0;disp_enable_update();lv_port_disp_init();DisplayResult r;
    r.initialized=registeredDisplay.draw_buf!=nullptr;
    if(!r.initialized)return r;
    r.full=registeredDisplay.full_refresh;r.capacity=registeredDisplay.draw_buf->size;
    r.requestedBytes=SimMock::requestedBytes;r.frees=SimMock::frees;
    lv_color_t pixels[12]{};lv_area_t area{2,3,5,5};
    registeredDisplay.flush_cb(&registeredDisplay,&area,pixels);r.pixels=lgfx::pixels;
    int before=lgfx::draws;disp_disable_update();registeredDisplay.flush_cb(&registeredDisplay,&area,pixels);
    r.paused=lgfx::draws==before;r.acks=flushAcks;disp_enable_update();return r;
}
PwmResult pwm(int brightness,bool beep){
    SimMock::reset();Pwm p;PwmResult r;p._GPIO_PWM_init(46,0);
    r.order=SimMock::callCount==3 && SimMock::calls[0].op==0 && SimMock::calls[1].op==1 && SimMock::calls[1].value==0 && SimMock::calls[2].op==2;
    r.duty=brightness*255/100;r.buzzerDuty=beep?128:0;
    // Explicit mock 4kHz; generic helper above is still fixed at 5kHz.
    ledcSetup(0,4000,8);p._GPIO_PWM_setDuty(0,r.buzzerDuty);
    ledcSetup(7,44100,8);ledcWrite(7,0);ledcAttachPin(48,7);ledcWrite(7,r.duty);
    return r;
}
}
