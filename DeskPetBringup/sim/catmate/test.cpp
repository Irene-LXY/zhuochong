// Real LVGL + CatMate + ChappieCore ports. Stub only the platform and HTTP transport.
#include <cassert>
#include <cstdio>
#include <string>
#include "Preferences.h"
#include "catmate/app.h"
#include "catmate/weather.h"
#include "board_pins.h"
#include "lvgl.h"
#include "Wire.h"
#include "LovyanGFX.hpp"

namespace Weather {
bool pending = false, fail = false;
bool request() { assert(!pending); return pending = true; }
bool receive(Observation& out) {
    if (!pending) return false;
    pending = false;
    if (!fail) assert(parse(R"({"current":{"weather_code":61,"temperature_2m":15.3,"time":"2026-12-13T12:00"}})", out));
    return true;
}
}
using State = NetworkFlow::State;
State state = State::Provisioning;
int requests = 0;
void advance(unsigned ms) {
    for (unsigned i=0; i<ms; i+=5) {
        Mock::now += 5;
        if (CatMateBoard::poll(state)) ++requests;
    }
}
void tap(int x, int y) {
    auto& regs = Wire.devices.at(Board::TOUCH_ADDRESS);
    regs[2]=1; regs[3]=x>>8; regs[4]=x; regs[5]=y>>8; regs[6]=y;
    advance(75); regs[2]=0; advance(75);
}
bool label(const char* text, lv_obj_t* obj=lv_scr_act()) {
    if (lv_obj_check_type(obj, &lv_label_class) && !strcmp(lv_label_get_text(obj),text)) return true;
    for (unsigned i=0;i<lv_obj_get_child_cnt(obj);++i)
        if (label(text,lv_obj_get_child(obj,i))) return true;
    return false;
}
int main(int argc,char** argv) {
    assert(argc==2);
    std::string mode=argv[1];
    Weather::Observation sample{};
    assert(!Weather::parse("{}",sample));
    assert(!Weather::parse(R"({"current":{"temperature_2m":"10","weather_code":1,"time":"2026-12-13T12:00"}})",sample));
    Mock::psram=mode=="psram";
    if (mode!="no-power") Wire.add(0x34);
    if (mode!="no-touch") Wire.add(Board::TOUCH_ADDRESS);
    // Both an invalid record and an empty store must yield valid defaults.
    if (mode=="internal") Preferences::values["settings"]={1,2,3};
    lgfx::initOK=mode!="bad-display";
    bool ready=CatMateBoard::begin();
    if (mode=="no-power" || !lgfx::initOK) {
        assert(!ready && !lgfx::draws && !lgfx::brightness);
        assert(lgfx::inits==(mode=="no-power"?0:1));
        assert(!CatMateBoard::poll(state));
        puts("PASS startup failure leaves panel dark and UI inactive");
        return 0;
    }
    assert(ready && lgfx::inits==1 && !lgfx::brightness);
    assert((Wire.devices.at(0x34)[0x28]&0xf0)==0xc0 && (Wire.devices.at(0x34)[0x12]&4));
    advance(100);
    assert(lgfx::draws && lgfx::brightness && label("待配网") && label("番茄钟"));
    assert(lv_disp_get_default()->driver->draw_buf->size==240u*(Mock::psram ? 280 : 24));
    if (mode=="no-touch") {
        assert(Mock::now>=3000);
        puts("PASS missing touch times out with live display");
        return 0;
    }
    tap(240,248); assert(label("番茄钟"));
    tap(175,248); assert(label("准备专注") && label("25:00"));
    tap(175,248); assert(label("专注中"));
    advance(1000); assert(label("24:59"));
    tap(175,248); assert(label("已暂停"));
    tap(55,248); tap(55,248); assert(label("电量未知"));
    tap(55,135); tap(204,114); assert(label("65%"));
    assert(Mock::pwm.back().op=="duty" && Mock::pwm.back().second>0);
    advance(150); assert(Mock::pwm.back().second==0 && !Preferences::values.at("settings").empty());
    tap(175,248); assert(label("请求配网"));
    state=State::ConnectingSaved; advance(80); assert(label("连接中"));
    state=State::Connected; advance(80); assert(label("已连接"));
    tap(175,248); assert(requests==1);
    tap(55,248);tap(55,75);
    assert(label("服务已更新") && label("15°"));
    Weather::fail=true; tap(175,248);assert(label("上次缓存") && label("15°"));
    tap(55,248);tap(175,75);assert(label("今天"));
    tap(110,138); assert(Preferences::values.size()>1);
    bool marked=false;
    for (const auto& pair:Preferences::values)
        if (pair.first[0]=='m' && pair.second.size()==4) marked=true;
    assert(marked);
    state=State::Offline;advance(80);assert(label("离线走时"));
    assert(lv_mem_test()==LV_RES_OK);
    puts("PASS mock touch registers -> CST816 -> LVGL -> timer, storage, sound, provision, weather, calendar and display");
}
