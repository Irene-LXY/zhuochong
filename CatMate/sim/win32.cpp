#include <windows.h>
#include <windowsx.h>
#include <mmsystem.h>
#include <shellapi.h>
#include "lvgl.h"
#include "ui.hpp"
#include "simulator_console.hpp"
#include "desktop_services.hpp"
#include <sstream>
#include <algorithm>
#include <array>
#include <cmath>
#include <cstdio>
#include <cstring>
#include <deque>
#include <vector>

namespace {
using namespace catmate;
constexpr int width=240, height=280;
HWND window;
std::array<uint32_t,width*height> pixels{};
lv_color_t tile[width*24];
BITMAPINFO bitmap{};
bool dirty=false, quick=false, testing=false;
uint64_t virtualMs=0;
Environment environment;
simulator::DesktopServices services([]{
    if(testing) return simulator::WeatherReport{{},{},"天气更新失败"};
    return simulator::fetchWuhanWeather();
});
struct Touch {int x,y;bool pressed;};
Touch pointer{};
std::deque<Touch> inputs;
uint64_t nowMs(){return testing?virtualMs:GetTickCount64();}
const wchar_t* prefName(){return quick?L"QuickV1":L"NormalV1";}
constexpr auto prefKey=L"Software\\CatMate\\Simulator";
Preferences load() {
    Preferences p;
    DWORD data[7]{}, size=sizeof(data);
    if(testing || RegGetValueW(HKEY_CURRENT_USER,prefKey,prefName(),RRF_RT_REG_BINARY,nullptr,data,&size)!=ERROR_SUCCESS
       || size!=sizeof(data)) return p;
    p.work=data[0];p.shortBreak=data[1];p.longBreak=data[2];p.rounds=data[3];
    p.volume=data[4];p.sound=data[5]!=0;p.completed=data[6];
    return p.valid()?p:Preferences{};
}
void save(const Preferences& p) {
    if(testing) return;
    DWORD values[]={DWORD(p.work),DWORD(p.shortBreak),DWORD(p.longBreak),DWORD(p.rounds),
                    DWORD(p.volume),DWORD(p.sound),DWORD(p.completed)};
    RegSetKeyValueW(HKEY_CURRENT_USER,prefKey,prefName(),REG_BINARY,values,sizeof(values));
}
void beep(unsigned ms,unsigned volume) {
    if(testing||!volume||!ms) return;
    static std::vector<uint8_t> wav;
    PlaySoundW(nullptr,nullptr,0);
    constexpr unsigned rate=16000;
    unsigned count=std::min(ms,1000u)*rate/1000;
    wav.assign(44+count*2,0);
    auto put=[&](size_t offset,uint32_t value,int bytes){
        for(int i=0;i<bytes;i++) wav[offset+i]=static_cast<uint8_t>(value>>(8*i));
    };
    memcpy(wav.data(),"RIFF",4);put(4,wav.size()-8,4);memcpy(wav.data()+8,"WAVEfmt ",8);
    put(16,16,4);put(20,1,2);put(22,1,2);put(24,rate,4);put(28,rate*2,4);put(32,2,2);put(34,16,2);
    memcpy(wav.data()+36,"data",4);put(40,count*2,4);
    for(unsigned i=0;i<count;i++){
        double envelope=std::min({1.0,i/100.0,(count-i-1)/160.0});
        auto sample=static_cast<int16_t>(std::sin(i*(6.2831853*660/rate))*volume*140*envelope);
        put(44+2*i,static_cast<uint16_t>(sample),2);
    }
    PlaySoundW(reinterpret_cast<LPCWSTR>(wav.data()),nullptr,SND_MEMORY|SND_ASYNC|SND_NODEFAULT);
}
void cycleSky() {
    services.sampleMode();environment.weatherDetail="";
    switch(environment.sky){
    case Sky::Unknown:environment.sky=Sky::Sunny;environment.weather="晴 26°";break;
    case Sky::Sunny:environment.sky=Sky::Rain;environment.weather="小雨 15°";break;
    default:environment.sky=Sky::Unknown;environment.weather="暂无天气";break;
    }
    environment.weatherStatus=environment.sky==Sky::Unknown?WeatherStatus::Missing:WeatherStatus::Sample;
}
void flush(lv_disp_drv_t* display,const lv_area_t* region,lv_color_t* src) {
    for(int y=region->y1;y<=region->y2;y++)for(int x=region->x1;x<=region->x2;x++){
        lv_color32_t c;c.full=lv_color_to32(*src++);
        pixels[y*width+x]=(uint32_t(c.ch.red)<<16)|(uint32_t(c.ch.green)<<8)|c.ch.blue;
    }
    dirty=true;lv_disp_flush_ready(display);
}
void readTouch(lv_indev_drv_t*,lv_indev_data_t* data) {
    if(!inputs.empty()){pointer=inputs.front();inputs.pop_front();}
    data->point.x=pointer.x;data->point.y=pointer.y;
    data->state=pointer.pressed?LV_INDEV_STATE_PRESSED:LV_INDEV_STATE_RELEASED;data->continue_reading=!inputs.empty();
}
uint32_t monthMarks(int month) {
    DWORD mask=0,size=sizeof(mask);
    if(!testing) RegGetValueW(HKEY_CURRENT_USER,prefKey,(L"Calendar."+std::to_wstring(month)).c_str(),
                              RRF_RT_REG_DWORD,nullptr,&mask,&size);
    return mask;
}
void saveMarks(int month,uint32_t mask) {
    if(!testing) RegSetKeyValueW(HKEY_CURRENT_USER,prefKey,(L"Calendar."+std::to_wstring(month)).c_str(),
                                REG_DWORD,&mask,sizeof(mask));
}
void init() {
    services.startClock(environment,nowMs(),std::time(nullptr));
    lv_init();static lv_disp_draw_buf_t buffer;
    lv_disp_draw_buf_init(&buffer,tile,nullptr,width*24);
    static lv_disp_drv_t d;lv_disp_drv_init(&d);d.hor_res=width;d.ver_res=height;d.flush_cb=flush;d.draw_buf=&buffer;
    lv_disp_drv_register(&d);
    static lv_indev_drv_t i;lv_indev_drv_init(&i);i.type=LV_INDEV_TYPE_POINTER;i.read_cb=readTouch;lv_indev_drv_register(&i);
    mount({nowMs,save,beep,[](){return environment;},[](){services.provision(environment);},
           [](){services.refresh(environment,nowMs());},monthMarks,saveMarks},load(),quick);
    auto& h=bitmap.bmiHeader;h.biSize=sizeof(h);h.biWidth=width;h.biHeight=-height;h.biPlanes=1;h.biBitCount=32;h.biCompression=BI_RGB;
}
void pump(uint32_t delta) {
    if(simulator::takeWifiDone())services.connect(environment,nowMs(),std::time(nullptr));
    services.tick(environment,nowMs());lv_tick_inc(delta);tick();lv_timer_handler();tick();
    if(dirty){InvalidateRect(window,nullptr,FALSE);dirty=false;}
}
int paint(HDC dc){
    return StretchDIBits(dc,0,0,width,height,0,0,width,height,pixels.data(),&bitmap,DIB_RGB_COLORS,SRCCOPY);
}
LRESULT CALLBACK handler(HWND hwnd,UINT msg,WPARAM w,LPARAM l) {
    switch(msg) {
    case WM_ERASEBKGND:return 1;
    case WM_PAINT:{PAINTSTRUCT ps;auto dc=BeginPaint(hwnd,&ps);paint(dc);EndPaint(hwnd,&ps);return 0;}
    case WM_LBUTTONDOWN:SetCapture(hwnd);inputs.push_back({GET_X_LPARAM(l),GET_Y_LPARAM(l),true});return 0;
    case WM_MOUSEMOVE:if(GetCapture()==hwnd)inputs.push_back({GET_X_LPARAM(l),GET_Y_LPARAM(l),true});return 0;
    case WM_LBUTTONUP:inputs.push_back({GET_X_LPARAM(l),GET_Y_LPARAM(l),false});if(GetCapture()==hwnd)ReleaseCapture();return 0;
    case WM_CAPTURECHANGED:
        if(inputs.empty()?pointer.pressed:inputs.back().pressed) inputs.push_back({-100,-100,false});return 0;
    case WM_KEYDOWN:if(w=='W'&&!(l&(1L<<30)))cycleSky();return 0;
    case WM_TIMER:{static auto previous=nowMs();auto now=nowMs();pump(static_cast<uint32_t>(now-previous));previous=now;return 0;}
    case WM_DESTROY:KillTimer(hwnd,1);PostQuitMessage(0);return 0;
    }
    return DefWindowProcW(hwnd,msg,w,l);
}
bool hasText(lv_obj_t* parent,const char* text){
    if(lv_obj_check_type(parent,&lv_label_class)&&!strcmp(lv_label_get_text(parent),text))return true;
    for(unsigned i=0;i<lv_obj_get_child_cnt(parent);i++)if(hasText(lv_obj_get_child(parent,i),text))return true;
    return false;
}
void advance(unsigned ms){while(ms){unsigned dt=std::min(ms,10u);virtualMs+=dt;pump(dt);ms-=dt;}}
void tap(int x,int y,unsigned held=60){
    SendMessageW(window,WM_LBUTTONDOWN,MK_LBUTTON,MAKELPARAM(x,y));advance(held);
    SendMessageW(window,WM_LBUTTONUP,0,MAKELPARAM(x,y));advance(80);
}
int selfTest(){
    RECT r{};GetClientRect(window,&r);if(r.right!=width||r.bottom!=height)return 11;
    advance(120);auto dc=GetDC(window);int lines=paint(dc);ReleaseDC(window,dc);
    if(lines!=height||pixels[4*width+4]==pixels[100*width+100])return 12;
    tap(55,248);tap(175,76);
    if(!hasText(lv_scr_act(),"本机北京时间")) return 23;
    tap(55,248);tap(115,248);
    tap(110,100,700);advance(400);
    if(!hasText(lv_scr_act(),"陪你坐一会儿"))return 20;
    SendMessageW(window,WM_LBUTTONDOWN,MK_LBUTTON,MAKELPARAM(110,100));advance(60);
    SendMessageW(window,WM_MOUSEMOVE,MK_LBUTTON,MAKELPARAM(136,100));advance(60);
    SendMessageW(window,WM_LBUTTONUP,0,MAKELPARAM(136,100));advance(80);
    if(!hasText(lv_scr_act(),"有点困了"))return 21;
    std::istringstream command("wifidone\r\n");simulator::readCommands(command);advance(60);
    if(!hasText(lv_scr_act(),"已连接"))return 22;
    tap(55,248);tap(175,76);
    if(!hasText(lv_scr_act(),"北京时间")) return 24;
    tap(204,64);tap(176,248);tap(55,248);tap(55,76);
    if(!hasText(lv_scr_act(),"猫猫叮嘱")) return 25;
    tap(55,248);tap(115,248);
    advance(2700);tap(180,248);tap(180,248);advance(400);
    if(!hasText(lv_scr_act(),"专注中"))return 13;
    tap(34,185);advance(380);if(!hasText(lv_scr_act(),"再摸一下吧"))return 14;
    advance(1720);if(!hasText(lv_scr_act(),"一起安静读书"))return 15;
    tap(180,248);advance(1400);if(!hasText(lv_scr_act(),"已暂停"))return 16;
    tap(180,248);advance(8000);if(!hasText(lv_scr_act(),"短休息"))return 17;
    advance(2500); // Let the completion celebration finish before opening the tools menu.
    tap(55,248);SendMessageW(window,WM_KEYDOWN,'W',0);advance(100);
    if(!hasText(lv_scr_act(),"26°"))return 18;
    tap(55,248);tap(50,132);tap(200,118);
    return hasText(lv_scr_act(),"65%")?0:19;
}
}
int main() {
    HINSTANCE instance=GetModuleHandleW(nullptr);
    int argc=0;auto args=CommandLineToArgvW(GetCommandLineW(),&argc);
    for(int i=1;i<argc;i++){if(!wcscmp(args[i],L"--quick"))quick=true;
        if(!wcscmp(args[i],L"--self-test"))testing=quick=true;}
    LocalFree(args);SetProcessDPIAware();init();
    WNDCLASSW wc{};wc.hInstance=instance;wc.lpfnWndProc=handler;wc.lpszClassName=L"CatMateLVGL";
    wc.hCursor=LoadCursor(nullptr,IDC_ARROW);if(!RegisterClassW(&wc))return 2;
    DWORD style=WS_OVERLAPPED|WS_CAPTION|WS_SYSMENU|WS_MINIMIZEBOX;RECT r{0,0,width,height};AdjustWindowRect(&r,style,FALSE);
    window=CreateWindowW(wc.lpszClassName,quick?L"CatMate · 10 秒体验":L"CatMate · 240 × 280",style,
        CW_USEDEFAULT,CW_USEDEFAULT,r.right-r.left,r.bottom-r.top,nullptr,nullptr,instance,nullptr);
    if(!window)return 3;
    ShowWindow(window,testing?SW_SHOWNOACTIVATE:SW_SHOW);UpdateWindow(window);
    if(testing){int result=selfTest();DestroyWindow(window);return result;}
    simulator::startConsole();
    if(!SetTimer(window,1,10,nullptr))return 4;
    MSG message;
    while(GetMessageW(&message,nullptr,0,0)>0){TranslateMessage(&message);DispatchMessageW(&message);}
    return 0;
}
