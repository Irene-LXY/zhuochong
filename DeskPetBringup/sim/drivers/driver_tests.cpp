#include "Arduino.h"
#include "Wire.h"
#include <iostream>
#include <functional>
#include "CTP_driver/CTP_driver.hpp"
#include "board_pins.h"
#include "lv_porting/lv_port_disp.h"

class Bus:public I2C_PORT {
public:
    using I2C_PORT::_I2C_init;using I2C_PORT::_I2C_readBuff;using I2C_PORT::_I2C_read8Bit;
    using I2C_PORT::_I2C_read12Bit;using I2C_PORT::_I2C_read13Bit;using I2C_PORT::_I2C_read16Bit;
    using I2C_PORT::_I2C_read16Bit_lowFirst;using I2C_PORT::_I2C_read24Bit;using I2C_PORT::_I2C_read32Bit;
    using I2C_PORT::_I2C_write1Byte;
};
class Pwm:public GPIO_PORT {public:using GPIO_PORT::_GPIO_PWM_init;using GPIO_PORT::_GPIO_PWM_setDuty;};
int passed=0,failed=0;
void expect(const char* name,std::function<bool()> fn){
    bool ok=false;try{ok=fn();}catch(const std::exception& e){std::cout<<"  exception="<<e.what()<<'\n';}
    std::cout<<(ok?"PASS ":"FAIL ")<<name<<'\n';(ok?passed:failed)++;
}
void resetTime(uint32_t n=0){Mock::now=n;Mock::delayBudget=4000;}
int main(int argc,char** argv){
    if(argc>1 && std::string(argv[1])=="--display"){
        std::string scenario=argc>2?argv[2]:"normal";
        Mock::psram=scenario!="missing";
        Mock::failAllocation=scenario=="partial"?2:0;
        expect("display initialization returns when memory unavailable",[]{resetTime();lv_port_disp_init();return registeredDisplay.draw_buf!=nullptr;});
        if(!registeredDisplay.draw_buf){std::cout<<"RESULT "<<passed<<" passed, "<<failed<<" failed\n";return 1;}
        const bool partial=scenario!="normal";
        expect("display dimensions match hardware",[]{return registeredDisplay.hor_res==240 && registeredDisplay.ver_res==280;});
        expect("draw buffer reports exact allocated pixel capacity",[&]{return registeredDisplay.draw_buf->size==uint32_t(240*(partial?24:280));});
        expect("partial buffers never enable full refresh",[&]{return bool(registeredDisplay.full_refresh)==!partial;});
        expect("partial PSRAM allocation is released",[&]{return scenario!="partial" || Mock::frees==1;});
        expect("LCD SPI pins match board map",[]{return lgfx::busConfig.pin_sclk==Board::LCD_SCLK && lgfx::busConfig.pin_mosi==Board::LCD_MOSI && lgfx::busConfig.pin_dc==Board::LCD_DC;});
        expect("LCD grounded CS and shared reset match map",[]{return lgfx::panelConfig.pin_cs==-1 && lgfx::panelConfig.pin_rst==Board::SHARED_LCD_TOUCH_RESET;});
        expect("LCD dimensions offset and backlight match map",[]{return lgfx::panelConfig.panel_width==240 && lgfx::panelConfig.panel_height==280 && lgfx::panelConfig.offset_y==20 && lgfx::lightConfig.pin_bl==48 && lgfx::lightConfig.pwm_channel==7;});
        lv_color_t colors[12]{};lv_area_t area{2,3,5,5};
        registeredDisplay.flush_cb(&registeredDisplay,&area,colors);
        expect("flush writes correct rectangle and pixel count",[]{return lgfx::windowX==2 && lgfx::windowY==3 && lgfx::windowW==4 && lgfx::windowH==3 && lgfx::pixels==12 && flushAcks==1;});
        int draws=lgfx::draws;disp_disable_update();registeredDisplay.flush_cb(&registeredDisplay,&area,colors);
        expect("disabled refresh sends no SPI pixels but acknowledges LVGL",[&]{return lgfx::draws==draws && flushAcks==2;});
        disp_enable_update();registeredDisplay.flush_cb(&registeredDisplay,&area,colors);
        expect("refresh can resume",[&]{return lgfx::draws==draws+1 && flushAcks==3;});
    }else{
        TwoWire wire;wire.add(0x15);Bus bus;bus._I2C_init(&wire,0x15);
        auto& regs=wire.devices[0x15];regs[0x20]=0xAB;regs[0x21]=0xCD;regs[0x22]=0xEF;regs[0x23]=0x81;
        expect("I2C reads 8-bit register",[&]{return bus._I2C_read8Bit(0x20)==0xAB;});
        expect("I2C reads big-endian 16 bits",[&]{return bus._I2C_read16Bit(0x20)==0xABCD;});
        expect("I2C reads little-endian 16 bits",[&]{return bus._I2C_read16Bit_lowFirst(0x20)==0xCDAB;});
        expect("I2C assembles 24 bits",[&]{return bus._I2C_read24Bit(0x20)==0xABCDEF;});
        expect("I2C assembles unsigned 32-bit high-bit value",[&]{return bus._I2C_read32Bit(0x20)==0xABCDEF81u;});
        expect("I2C masks low nibble of packed 12-bit ADC",[&]{return bus._I2C_read12Bit(0x20)==0xABD;});
        expect("I2C masks low five bits of packed 13-bit ADC",[&]{return bus._I2C_read13Bit(0x20)==((0xAB<<5)|0xD);});
        bus._I2C_write1Byte(0x30,0x77);
        expect("I2C register write reaches addressed device",[&]{return regs[0x30]==0x77;});
        wire.nack=2;
        expect("I2C NACK never looks like valid register data",[&]{return bus._I2C_read8Bit(0x20)==0;});
        wire.nack=0;wire.shortRead=1;uint8_t out[4]={0xCC,0xCC,0xCC,0xCC};bus._I2C_readBuff(0x20,4,out);
        expect("I2C short read clears entire output",[&]{return out[0]==0 && out[1]==0 && out[2]==0 && out[3]==0;});
        wire.shortRead=-1;
        expect("I2C uses repeated-start register read",[&]{bus._I2C_read8Bit(0x20);return !wire.stop;});
        expect("I2C null destination rejected",[&]{return !bus._I2C_readBuff(0x20,4,nullptr);});
        expect("I2C invalid length rejected",[&]{return !bus._I2C_readBuff(0x20,-1,out);});
        Bus empty;
        expect("I2C uninitialized bus fails safely",[&]{return empty._I2C_read8Bit(0x20)==0 && !empty._I2C_write1Byte(0x20,1);});
        wire.shortRead=-1;CTP ctp;
        expect("touch present initializes",[&]{resetTime();ctp.begin(&wire);return true;});
        expect("touch sleep register configured",[&]{return regs[0xFE]==0xFF;});
        regs[2]=0;expect("zero touches releases pointer",[&]{return !ctp.is_touched();});
        regs[2]=1;expect("single touch is detected",[&]{return ctp.is_touched();});
        regs[2]=0xFF;expect("invalid touch count is rejected",[&]{return !ctp.is_touched();});
        regs[2]=1;wire.nack=2;expect("touch bus error releases pointer",[&]{return !ctp.is_touched();});wire.nack=0;
        regs[3]=0xA0;regs[4]=239;regs[5]=0xB1;regs[6]=23;
        int x=-2,y=-2;ctp.get_touch_pos(&x,&y);
        expect("touch ignores event bits and decodes bottom right",[&]{return x==239 && y==279;});
        regs[3]=0;regs[4]=0;regs[5]=0;regs[6]=0;ctp.get_touch_pos(&x,&y);
        expect("touch top left coordinate remains valid",[&]{return x==0 && y==0;});
        regs[4]=239;ctp.get_touch_pos(&x,&y);
        expect("touch top right coordinate remains valid",[&]{return x==239 && y==0;});
        regs[4]=0;regs[5]=1;regs[6]=23;ctp.get_touch_pos(&x,&y);
        expect("touch bottom left coordinate remains valid",[&]{return x==0 && y==279;});
        regs[6]=24;ctp.get_touch_pos(&x,&y);
        expect("touch y=280 is outside panel",[&]{return x==-1 && y==-1;});
        regs[3]=0;regs[4]=240;ctp.get_touch_pos(&x,&y);
        expect("out-of-panel coordinate is rejected",[&]{return x==-1 && y==-1;});
        wire.shortRead=2;ctp.get_touch_pos(&x,&y);
        expect("truncated coordinate packet cannot become touch",[&]{return x==-1 && y==-1;});wire.shortRead=-1;
        TwoWire absent;CTP noTouch;
        expect("missing touch returns within 3-second budget",[&]{resetTime();noTouch.begin(&absent);return Mock::now<=3000;});
        expect("missing touch never reports finger",[&]{return !noTouch.is_touched();});
        expect("null touch bus rejected",[]{CTP t;return !t.begin(nullptr);});
        expect("null coordinate destination rejected",[&]{return !ctp.get_touch_pos(nullptr,&y);});
        TwoWire late;late.add(0x15);late.ackAfter=3;CTP lateTouch;
        expect("touch can appear during bounded startup retries",[&]{resetTime();lateTouch.begin(&late);return late.devices[0x15][0xFE]==0xFF && Mock::now<=3000;});
        expect("missing touch timeout handles millis wrap",[&]{resetTime(0xFFFFFFF0u);uint32_t start=millis();CTP t;t.begin(&absent);return uint32_t(millis()-start)<=3000;});
        Pwm pwm;Mock::pwm.clear();pwm._GPIO_PWM_init(46,0);
        expect("PWM initializes configured channel off",[]{for(auto& c:Mock::pwm)if(c.op=="duty" && c.first==0 && c.second==0)return true;return false;});
        expect("PWM timer configured and silenced before pin attach",[]{return Mock::pwm.size()==3 && Mock::pwm[0].op=="setup" && Mock::pwm[1].op=="duty" && Mock::pwm[2].op=="attach";});
        pwm._GPIO_PWM_setDuty(0,255);
        expect("PWM full duty routed to intended channel",[]{return Mock::pwm.back().first==0 && Mock::pwm.back().second==255;});
        expect("buzzer test uses different timer pair from backlight",[]{return Mock::pwm[0].first==0 && (Mock::pwm[0].first/2)!=(7/2);});
    }
    std::cout<<"RESULT "<<passed<<" passed, "<<failed<<" failed (mock peripherals, real driver source)\n";
    return failed?1:0;
}
