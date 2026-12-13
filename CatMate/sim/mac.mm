#import <Cocoa/Cocoa.h>
#include "ui.hpp"
#include "simulator_console.hpp"
#include "desktop_services.hpp"
#include <sstream>
#include "lvgl.h"
#include <algorithm>
#include <chrono>
#include <cstdio>
#include <cstring>
#include <deque>
#include <map>
#include <stdexcept>
#include <vector>
using namespace catmate;
namespace {
constexpr int W=240, H=280;
uint8_t pixels[W*H*4];
lv_color_t tile[W*24];
bool changed=false, scripted=false, fast=false;
uint64_t virtualMs=0;
auto origin=std::chrono::steady_clock::now();
struct Touch { int x,y; bool down; };
Touch pointer{0,0,false};
std::deque<Touch> queue;
Environment environment;
simulator::DesktopServices services([]{
    if(scripted) return simulator::WeatherReport{{},{},"天气更新失败"};
    return simulator::fetchWuhanWeather();
});
unsigned weatherRequests=0,lastVolume=0;
unsigned tones=0;
uint64_t nowMs() {
    if(scripted) return virtualMs;
    return std::chrono::duration_cast<std::chrono::milliseconds>(std::chrono::steady_clock::now()-origin).count();
}
void flush(lv_disp_drv_t* d,const lv_area_t* area,lv_color_t* src) {
    for(int y=area->y1;y<=area->y2;y++) for(int x=area->x1;x<=area->x2;x++,src++) {
        uint8_t* p=&pixels[4*(y*W+x)]; lv_color32_t c; c.full=lv_color_to32(*src);
        p[0]=c.ch.red; p[1]=c.ch.green; p[2]=c.ch.blue; p[3]=255;
    }
    changed=true; lv_disp_flush_ready(d);
}
void readPointer(lv_indev_drv_t*,lv_indev_data_t* data) {
    if(!queue.empty()) {pointer=queue.front();queue.pop_front();}
    data->point.x=pointer.x;data->point.y=pointer.y;
    data->state=pointer.down?LV_INDEV_STATE_PRESSED:LV_INDEV_STATE_RELEASED;
    data->continue_reading=!queue.empty();
}
NSBitmapImageRep* bitmap() {
    unsigned char* p=pixels;
    return [[NSBitmapImageRep alloc] initWithBitmapDataPlanes:&p pixelsWide:W pixelsHigh:H
          bitsPerSample:8 samplesPerPixel:4 hasAlpha:YES isPlanar:NO colorSpaceName:NSDeviceRGBColorSpace
          bytesPerRow:W*4 bitsPerPixel:32];
}
NSString* prefsKey() {return fast?@"catmate.quick.v1":@"catmate.normal.v1";}
NSUserDefaults* defaults() {
    static NSUserDefaults* instance=[[NSUserDefaults alloc] initWithSuiteName:@"cn.catmate.desktop.simulator"];
    return instance;
}
Preferences load() {
    Preferences p;
    if(scripted) return p;
    NSDictionary* v=[defaults() dictionaryForKey:prefsKey()];
    if(v) {
        p.work=[v[@"work"] intValue];p.shortBreak=[v[@"short"] intValue];p.longBreak=[v[@"long"] intValue];
        if(v[@"volume"]) p.volume=[v[@"volume"] intValue];
        p.rounds=[v[@"rounds"] intValue];p.completed=[v[@"count"] unsignedIntValue];p.sound=[v[@"sound"] boolValue];
    }
    return p.valid()?p:Preferences{};
}
void save(const Preferences& p) {
    if(!scripted) [defaults() setObject:@{@"work":@(p.work),@"short":@(p.shortBreak),@"long":@(p.longBreak),
          @"rounds":@(p.rounds),@"volume":@(p.volume),@"count":@(p.completed),@"sound":@(p.sound)} forKey:prefsKey()];
}
Environment env() {return environment;}
void requestProvision() {services.provision(environment);}
void requestWeather() {++weatherRequests;services.refresh(environment,nowMs());}
void cycleSky() {
    services.sampleMode();environment.weatherDetail="";
    switch(environment.sky) {
        case Sky::Unknown:environment.sky=Sky::Sunny;environment.weather="晴 26°";break;
        case Sky::Sunny:environment.sky=Sky::Rain;environment.weather="小雨 15°";break;
        default:environment.sky=Sky::Unknown;environment.weather="暂无天气";break;
    }
    environment.weatherStatus=environment.sky==Sky::Unknown?WeatherStatus::Missing:WeatherStatus::Sample;
}
void tone(unsigned ms,unsigned volume) {
    ++tones;lastVolume=volume;
    if(scripted) return;
    static NSSound* sound=[NSSound soundNamed:@"Tink"];
    [sound stop];sound.volume=volume/100.f;[sound play];
    static unsigned sequence=0;
    unsigned current=++sequence;
    dispatch_after(dispatch_time(DISPATCH_TIME_NOW,ms*NSEC_PER_MSEC),dispatch_get_main_queue(),^{
        if(current==sequence) [sound stop];
    });
}
std::map<int,uint32_t> testMarks;
uint32_t monthMarks(int month) {
    if(scripted) return testMarks[month];
    return (uint32_t)[defaults() integerForKey:[NSString stringWithFormat:@"calendar.%d",month]];
}
void saveMarks(int month,uint32_t days) {
    if(scripted){testMarks[month]=days;return;}
    [defaults() setInteger:days forKey:[NSString stringWithFormat:@"calendar.%d",month]];
}
void initUI() {
    services.startClock(environment,nowMs(),std::time(nullptr));
    lv_init(); static lv_disp_draw_buf_t buffer; lv_disp_draw_buf_init(&buffer,tile,nullptr,W*24);
    static lv_disp_drv_t d; lv_disp_drv_init(&d); d.hor_res=W;d.ver_res=H;d.flush_cb=flush;d.draw_buf=&buffer;
    lv_disp_drv_register(&d);
    static lv_indev_drv_t in;lv_indev_drv_init(&in);in.type=LV_INDEV_TYPE_POINTER;in.read_cb=readPointer;
    lv_indev_drv_register(&in);mount({nowMs,save,tone,env,requestProvision,requestWeather,monthMarks,saveMarks},load(),fast);
}
void pump(unsigned delta) {if(simulator::takeWifiDone())services.connect(environment,nowMs(),std::time(nullptr));
    services.tick(environment,nowMs());lv_tick_inc(delta);tick();lv_timer_handler();tick();}
void advance(unsigned ms) {
    while(ms) {auto delta=std::min(10u,ms);ms-=delta;virtualMs+=delta;pump(delta);}
}
void click(int x,int y) {
    queue.push_back({x,y,true});advance(60);queue.push_back({x,y,false});advance(80);
}
void shot(NSString* dir,NSString* name) {
    NSData* data=[bitmap() representationUsingType:NSBitmapImageFileTypePNG properties:@{}];
    if(![data writeToFile:[dir stringByAppendingPathComponent:[name stringByAppendingString:@".png"]] atomically:YES])
        throw std::runtime_error("Unable to save preview");
}
bool hasText(lv_obj_t* obj,const char* text) {
    if(lv_obj_check_type(obj,&lv_label_class) && strcmp(lv_label_get_text(obj),text)==0) return true;
    for(uint32_t i=0;i<lv_obj_get_child_cnt(obj);i++) if(hasText(lv_obj_get_child(obj,i),text)) return true;
    return false;
}
void expect(const char* text) {if(!hasText(lv_scr_act(),text)) throw std::runtime_error(text);}
// Check the rendered font and LVGL geometry, including the label inside each button.
void checkLayout(lv_obj_t* parent) {
    lv_area_t bounds;lv_obj_get_coords(parent,&bounds);
    std::vector<lv_area_t> buttons;
    for(unsigned i=0;i<lv_obj_get_child_cnt(parent);++i) {
        auto* child=lv_obj_get_child(parent,i);
        if(lv_obj_has_flag(child,LV_OBJ_FLAG_HIDDEN)) continue;
        lv_area_t rect;lv_obj_get_coords(child,&rect);
        const bool label=lv_obj_check_type(child,&lv_label_class);
        const bool button=lv_obj_has_flag(child,LV_OBJ_FLAG_CLICKABLE);
        if(label||button) {
            if(rect.x1<bounds.x1||rect.x2>bounds.x2||rect.y1<bounds.y1||rect.y2>bounds.y2)
                throw std::runtime_error(label?lv_label_get_text(child):"button outside parent");
        }
        if(label) {
            lv_point_t size;
            lv_txt_get_size(&size,lv_label_get_text(child),lv_obj_get_style_text_font(child,0),
                lv_obj_get_style_text_letter_space(child,0),0,LV_COORD_MAX,LV_TEXT_FLAG_NONE);
            if(size.x>lv_obj_get_content_width(child)||size.y>lv_obj_get_content_height(child))
                throw std::runtime_error(std::string("clipped label: ")+lv_label_get_text(child));
        }
        if(button) {
            for(const auto& other:buttons)
                if(rect.x1<=other.x2 && other.x1<=rect.x2 && rect.y1<=other.y2 && other.y1<=rect.y2)
                    throw std::runtime_error("overlapping touch targets");
            buttons.push_back(rect);
        }
        checkLayout(child);
    }
}
void waitText(const char* text,unsigned limit) {
    const auto end=virtualMs+limit;
    while(!hasText(lv_scr_act(),text)&&virtualMs<end) advance(10);
    expect(text);
}
void transitionFrames(NSString* dir,NSString* name,const char* text,bool home) {
    waitText(text,11000);
    std::vector<std::vector<uint8_t>> frames;
    for(int i=0;i<=8;i++) {
        if(i) advance(40);
        lv_refr_now(nullptr);checkLayout(lv_scr_act());
        shot(dir,[NSString stringWithFormat:@"%@-%02d",name,i]);
        const int top=home?44:164,width=home?216:44,height=home?126:44;
        std::vector<uint8_t> frame;
        for(int y=top;y<top+height;y++) for(int x=12;x<12+width;x++) {
            auto* px=pixels+4*(y*W+x);frame.insert(frame.end(),px,px+3);
        }
        frames.push_back(std::move(frame));
    }
    // Pixel distance to the final pose must decrease through the transition.
    long previous=0,full=0;
    for(size_t i=0;i<frames.size();i++) {
        long distance=0;
        for(size_t k=0;k<frames[i].size();k++) distance+=std::abs(frames[i][k]-frames.back()[k]);
        if(i==0) full=distance;
        else if(distance>=previous || previous-distance>full*0.32)
            throw std::runtime_error(std::string("discontinuous blend: ")+name.UTF8String);
        previous=distance;
    }
}
void checkTransitions(NSString* dir,bool home) {
    environment={};environment.clock="23:59";environment.network="已连接";
    environment.weather="多云 -12°";environment.sky=Sky::Cloudy;
    Preferences prefs;prefs.work=99;prefs.rounds=8;
    mount({nowMs,save,tone,env,requestProvision,requestWeather,monthMarks,saveMarks},prefs,false);
    advance(100);checkLayout(lv_scr_act());click(180,248);expect("99:00");checkLayout(lv_scr_act());
    mount({nowMs,save,tone,env,requestProvision,requestWeather,monthMarks,saveMarks},prefs,true);
    advance(100);click(180,248);click(180,248);
    if(home) click(50,248);
    advance(500);
    click(home?110:33,home?98:186);waitText("再摸一下吧",600);advance(420);
    NSString* prefix=home?@"home":@"timer";
    transitionFrames(dir,[prefix stringByAppendingString:@"-back-to-focus"],"一起安静读书",home);
    transitionFrames(dir,[prefix stringByAppendingString:@"-complete"],"收获一颗番茄",home);
    transitionFrames(dir,[prefix stringByAppendingString:@"-rest"],"休息一会儿",home);
    expect("短休息");
}
void checkWeatherAndCalendar(NSString* dir) {
    mount({nowMs,save,tone,env,requestProvision,requestWeather,monthMarks,saveMarks},{},false);
    advance(80);click(55,247);click(175,76);
    expect("北京时间");checkLayout(lv_scr_act());
    // Sunday March 1 needs a sixth row. February 2024 has a leap day.
    services.connect(environment,nowMs(),1772366400);advance(100);
    expect("2026 年 3 月");
    click(212,108); // Sunday, first week: mark March 1.
    if(monthMarks(202603)!=1u) throw std::runtime_error("March 1 calendar touch");
    click(58,194); // Tuesday, last week: mark March 31.
    if(monthMarks(202603)!=(1u|(1u<<30))) throw std::runtime_error("sixth calendar row");
    shot(dir,@"11-calendar");
    click(32,64);expect("2026 年 2 月");click(204,64);expect("2026 年 3 月");
    click(212,108);if(monthMarks(202603)!=(1u<<30)) throw std::runtime_error("unmark date");
    click(204,64);click(176,248);expect("2026 年 3 月");
    requestProvision();advance(80);expect("离线走时");
    services.connect(environment,nowMs(),1709164800);advance(100);
    expect("2024 年 2 月");
    click(120,178);if(monthMarks(202402)!=(1u<<28)) throw std::runtime_error("leap day");
    click(54,248);click(54,76);
    services.sampleMode();environment.weatherStatus=WeatherStatus::Sample;
    environment.weatherDetail="武汉 · 手动场景";
    const char* samples[]={"暂无天气","晴 26°","多云 18°","小雨 15°","雷阵雨 23°","小雪 -1°","雾 10°"};
    std::vector<std::vector<uint8_t>> images;
    for(int i=0;i<7;i++){
        environment.sky=static_cast<Sky>(i);environment.weather=samples[i];advance(80);
        expect("猫猫叮嘱");checkLayout(lv_scr_act());lv_refr_now(nullptr);
        std::vector<uint8_t> icon;
        for(int y=61;y<113;y++)for(int x=20;x<72;x++){
            auto* px=pixels+4*(y*W+x);icon.insert(icon.end(),px,px+3);
        }
        if(std::find(images.begin(),images.end(),icon)!=images.end())
            throw std::runtime_error("identical weather icons");
        images.push_back(std::move(icon));
        if(environment.sky==Sky::Rain) shot(dir,@"10-weather");
    }
    puts("PASS: startup calendar, wifidone, offline clock, six rows, leap day, month navigation, day marks and seven weather icons");
}
void capture(NSString* dir) {
    if(![[NSFileManager defaultManager] createDirectoryAtPath:dir withIntermediateDirectories:YES attributes:nil error:nil])
        throw std::runtime_error("Unable to create preview directory");
    advance(100);expect("陪你坐一会儿");shot(dir,@"01-home");
    click(60,248);click(174,78);expect("本机北京时间");checkLayout(lv_scr_act());
    click(60,248);click(115,248);
    click(30,150);advance(350);expect("再摸一下吧");shot(dir,@"02-pet");
    click(205,152);click(204,151);expect("开心得想打滚");
    advance(1700);expect("陪你坐一会儿");
    queue.push_back({110,90,true});advance(650);queue.push_back({110,90,false});advance(80);
    advance(400);expect("陪你坐一会儿");
    queue.push_back({50,100,true});advance(60);queue.push_back({80,100,true});advance(60);
    queue.push_back({80,100,false});advance(80);expect("有点困了");
    advance(2650);expect("陪你坐一会儿");
    cycleSky();advance(20);expect("晒着太阳，好开心");cycleSky();advance(9200);expect("听着雨声睡着了");
    shot(dir,@"09-rain");cycleSky();advance(40);
    click(170,248);expect("准备专注");shot(dir,@"03-ready");
    click(184,24);expect("番茄钟时长");click(201,118);expect("26 分钟");click(105,70);expect("短休息");
    click(115,248);click(170,248);advance(1100);expect("专注中");shot(dir,@"04-focus");
    click(33,200);advance(360);expect("再摸一下吧");advance(1650);expect("一起安静读书");
    click(170,248);expect("已暂停");advance(1100);click(170,248);click(60,248);expect("专注中");
    while(!hasText(lv_scr_act(),"收获一颗番茄") && virtualMs<60000) advance(60);
    expect("收获一颗番茄");shot(dir,@"05-finish");advance(2500);click(170,248);expect("短休息");
    shot(dir,@"06-rest");click(60,248);click(60,248);expect("书房工具");shot(dir,@"07-menu");
    click(58,133);expect("设置");click(202,118);expect("65%");
    if(lastVolume!=65) throw std::runtime_error("volume output");
    click(34,118);expect("60%");shot(dir,@"08-settings");click(112,170);unsigned silent=tones;
    click(34,118);if(tones!=silent) throw std::runtime_error("muted volume preview");
    click(176,248);expect("网络设置");click(170,248);expect("待配网");
    std::istringstream command("wifidone\r\n");
    simulator::readCommands(command);advance(60);expect("已连接");
    click(60,248);click(60,75);click(175,248);
    for(int i=0;i<100 && !hasText(lv_scr_act(),"天气服务不可用");++i){std::this_thread::sleep_for(std::chrono::milliseconds(1));advance(10);}
    expect("天气服务不可用");
    if(weatherRequests!=1) throw std::runtime_error("weather refresh port");
    checkWeatherAndCalendar(dir);
    NSString* transitions=[dir stringByAppendingPathComponent:@"transitions"];
    if(![[NSFileManager defaultManager] createDirectoryAtPath:transitions withIntermediateDirectories:YES attributes:nil error:nil])
        throw std::runtime_error("Unable to save transition frames");
    checkTransitions(transitions,true);checkTransitions(transitions,false);
    puts("PASS: six measured portrait transitions and text / button bounds at 240x280");
    puts("PASS: native touch gestures, resident pet, weather samples, timer navigation, completion, volume and service ports");
}
}
@interface PetView : NSView
@end
@implementation PetView
- (BOOL)acceptsFirstResponder {return YES;}
- (void)keyDown:(NSEvent*)e {
    if([e.charactersIgnoringModifiers.lowercaseString isEqualToString:@"w"]) {cycleSky();return;}
    [super keyDown:e];
}
- (BOOL)isFlipped {return YES;}
- (void)drawRect:(NSRect)r {
    [[NSGraphicsContext currentContext] setImageInterpolation:NSImageInterpolationNone];
    NSImage* im=[[NSImage alloc] initWithSize:NSMakeSize(W,H)];[im addRepresentation:bitmap()];
    [im drawInRect:self.bounds fromRect:NSZeroRect operation:NSCompositingOperationCopy fraction:1
      respectFlipped:YES hints:nil];
}
- (void)sample:(NSEvent*)e down:(BOOL)down {
    NSPoint p=[self convertPoint:e.locationInWindow fromView:nil];
    int x=std::clamp(int(p.x*W/self.bounds.size.width),0,W-1);
    int y=std::clamp(int(p.y*H/self.bounds.size.height),0,H-1);queue.push_back({x,y,(bool)down});
}
- (void)mouseDown:(NSEvent*)e {[self sample:e down:YES];}
- (void)mouseDragged:(NSEvent*)e {[self sample:e down:YES];}
- (void)mouseUp:(NSEvent*)e {[self sample:e down:NO];}
@end
@interface AppDelegate : NSObject <NSApplicationDelegate>
@end
@implementation AppDelegate
- (BOOL)applicationShouldTerminateAfterLastWindowClosed:(NSApplication*)sender {return YES;}
@end
int main(int argc,char** argv) {
    @autoreleasepool {
        NSString* out=nil;
        for(int i=1;i<argc;i++) {
            if(strcmp(argv[i],"--quick")==0) fast=true;
            else if(strcmp(argv[i],"--capture")==0 && i+1<argc) {scripted=fast=true;out=@(argv[++i]);}
            else {fprintf(stderr,"Usage: catmate [--quick | --capture DIRECTORY]\n");return 2;}
        }
        if(scripted) {initUI();try {capture(out);} catch(const std::exception& err){fprintf(stderr,"Failed: %s\n",err.what());return 1;}return 0;}
        [NSApplication sharedApplication];[NSApp setActivationPolicy:NSApplicationActivationPolicyRegular];
        AppDelegate* delegate=[AppDelegate new];[NSApp setDelegate:delegate];initUI();simulator::startConsole();
        NSRect frame=NSMakeRect(0,0,W,H);
        NSWindow* win=[[NSWindow alloc] initWithContentRect:frame styleMask:NSWindowStyleMaskTitled |
            NSWindowStyleMaskClosable|NSWindowStyleMaskMiniaturizable backing:NSBackingStoreBuffered defer:NO];
        win.title=fast?@"小猫书房 · 10 秒体验":@"小猫书房 · 240 × 280";
        PetView* view=[[PetView alloc] initWithFrame:frame];win.contentView=view;[win center];
        [win makeFirstResponder:view];[win makeKeyAndOrderFront:nil];[NSApp activateIgnoringOtherApps:YES];
        __block uint64_t prev=nowMs();
        [NSTimer scheduledTimerWithTimeInterval:0.01 repeats:YES block:^(NSTimer* timer){
            uint64_t n=nowMs();pump((unsigned)(n-prev));prev=n;if(changed){[view setNeedsDisplay:YES];changed=false;}
        }];
        [NSApp run];(void)delegate;
    }
    return 0;
}
