#include "ui.hpp"
#include "lvgl.h"
#include <algorithm>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <string>

extern "C" {
LV_FONT_DECLARE(cat_text);
LV_FONT_DECLARE(cat_title);
LV_FONT_DECLARE(cat_small);
LV_FONT_DECLARE(cat_digits);
LV_IMG_DECLARE(mini_idle);
LV_IMG_DECLARE(mini_joy);
LV_IMG_DECLARE(mini_rest);
LV_IMG_DECLARE(mini_pat);
LV_IMG_DECLARE(mini_focus);
extern const lv_img_dsc_t weather_icons_20[], weather_icons_52[];
LV_IMG_DECLARE(cat_idle);
LV_IMG_DECLARE(cat_focus);
LV_IMG_DECLARE(cat_rest);
LV_IMG_DECLARE(cat_joy);
LV_IMG_DECLARE(cat_pat);
}
namespace catmate {
namespace {
enum class Page { Home, Timer, Durations, Menu, Settings, Weather, Calendar, Network, Controls };
enum class Mood { Idle, Touched, Happy, Sleepy, Focus, Break, Celebrate };
enum class Action { Home, Timer, Durations, Menu, Settings, Weather, Calendar, Network,
                    Controls, Toggle, Skip, Reset, CycleSetting, Minus, Plus, Mute,
                    Provision, WeatherRefresh, PrevMonth, NextMonth, Today, Quieter, Louder, Done };
constexpr unsigned paper=0xfff6e5, ink=0x372e28, rust=0x984032, sage=0x365b4b,
                   faint=0xf1e4cc, white=0xfffcf4, muted=0x655c4b;

Ports io{};
Pomodoro timer;
Page page=Page::Home;
Mood reaction=Mood::Idle;
uint64_t reactUntil=0, celebrateUntil=0, lastActivity=0;
bool refresh=true, debugMode=false;
struct Gesture {
    bool down=false, pending=false;
    int maxDistanceSquared=0;
    lv_point_t start{};
    uint64_t pressed=0, released=0;
} gesture;
int setting=0;
lv_obj_t *progress=nullptr, *petImage=nullptr, *oldImage=nullptr, *remainingLabel=nullptr, *petCaption=nullptr;
lv_obj_t* drops[12]{};
bool smallPortrait=false;
// The animation clock and poses survive layout rebuilds, including phase changes.
struct PortraitMotion {
    Mood from=Mood::Idle, to=Mood::Idle;
    uint64_t start=0;
    bool active=false;
} motion;
constexpr unsigned fadeMs=320;
std::string lastSnapshot;

unsigned lastSecond=~0u;
const char* stage() {
    switch(timer.phase) {
        case Phase::Idle: return "准备专注";
        case Phase::Focus: return "专注中";
        case Phase::ShortBreak: return "短休息";
        case Phase::LongBreak: return "长休息";
    }
    return "";
}
Mood mood(uint64_t now,Sky sky) {
    if(now < celebrateUntil) return Mood::Celebrate;
    if(now < reactUntil) return reaction;
    if(timer.phase == Phase::Focus && !timer.paused) return Mood::Focus;
    if(timer.phase == Phase::ShortBreak || timer.phase == Phase::LongBreak) return Mood::Break;
    const bool rainy=sky==Sky::Rain || sky==Sky::Storm;
    if(now-lastActivity >= (rainy?9000u:60000u)) return Mood::Sleepy;
    return sky==Sky::Sunny ? Mood::Happy : Mood::Idle;
}
const char* moodText(Mood m) {
    static const char* names[]={"陪你坐一会儿","再摸一下吧","开心得想打滚","有点困了","一起安静读书","休息一会儿","这一轮完成啦"};
    return names[static_cast<int>(m)];
}
const lv_img_dsc_t* art(Mood m) {
    switch(m) {
        case Mood::Focus: return smallPortrait?&mini_focus:&cat_focus;
        case Mood::Sleepy: case Mood::Break: return smallPortrait?&mini_rest:&cat_rest;
        case Mood::Happy: case Mood::Celebrate: return smallPortrait?&mini_joy:&cat_joy;
        case Mood::Touched: return smallPortrait?&mini_pat:&cat_pat;
        default: return smallPortrait?&mini_idle:&cat_idle;
    }
}
lv_obj_t* box(lv_obj_t* parent,int x,int y,int w,int h,unsigned color,int radius) {
    auto* obj=lv_obj_create(parent);
    lv_obj_remove_style_all(obj);
    lv_obj_set_pos(obj,x,y); lv_obj_set_size(obj,w,h);
    lv_obj_set_style_bg_color(obj,lv_color_hex(color),0);
    lv_obj_set_style_bg_opa(obj,LV_OPA_COVER,0);
    lv_obj_set_style_radius(obj,radius,0);
    lv_obj_clear_flag(obj,LV_OBJ_FLAG_SCROLLABLE | LV_OBJ_FLAG_CLICKABLE);
    return obj;
}
lv_obj_t* label(lv_obj_t* parent,const char* text,int x,int y,int w,const lv_font_t* font,
                unsigned color=ink,lv_text_align_t align=LV_TEXT_ALIGN_LEFT) {
    auto* obj=lv_label_create(parent); lv_obj_remove_style_all(obj);
    lv_obj_set_width(obj,w); lv_obj_set_pos(obj,x,y);
    lv_obj_set_style_text_font(obj,font,0); lv_obj_set_style_text_color(obj,lv_color_hex(color),0);
    lv_obj_set_style_text_align(obj,align,0); lv_label_set_long_mode(obj,LV_LABEL_LONG_CLIP);
    lv_label_set_text(obj,text);
    return obj;
}
void handle(lv_event_t*);
void bind(lv_obj_t* o,Action act) {
    lv_obj_add_flag(o,LV_OBJ_FLAG_CLICKABLE);
    lv_obj_add_event_cb(o,handle,LV_EVENT_CLICKED,reinterpret_cast<void*>(static_cast<uintptr_t>(act)));
}
void button(const char* name,int x,int y,int w,Action action,bool primary=false) {
    auto* b=box(lv_scr_act(),x,y,w,44,primary?sage:faint,11);
    auto* caption=label(b,name,0,0,w,&cat_text,primary?white:ink,LV_TEXT_ALIGN_CENTER);
    lv_obj_center(caption); bind(b,action);
}
void pair(const char* a, Action ac,const char* b,Action bc) {
    button(a,12,226,103,ac); button(b,123,226,105,bc,true);
}
void title(const char* text) {label(lv_scr_act(),text,13,10,218,&cat_title);}
const char* settingName() {
    static const char* names[]={"专注时长","短休息","长休息","长休间隔"};
    return names[setting];
}
int& settingValue() {
    switch(setting) {
        case 0:return timer.prefs.work; case 1:return timer.prefs.shortBreak;
        case 2:return timer.prefs.longBreak; default:return timer.prefs.rounds;
    }
}
void adjust(int step) {
    static const int maxValue[]={99,30,60,8};
    int& value=settingValue(); value=std::max(1,std::min(value+step,maxValue[setting]));
    io.save(timer.prefs);
}
void tone(unsigned ms) {
    if(timer.prefs.sound && timer.prefs.volume>0) io.beep(ms,timer.prefs.volume);
}
void react(Mood m,uint64_t now) {
    if(now<celebrateUntil) return;
    reaction=m; lastActivity=now; reactUntil=now+(m==Mood::Sleepy?2600:1600); tone(100);
}
void petInput(lv_event_t* e) {
    const auto code=lv_event_get_code(e);
    if(code!=LV_EVENT_PRESSED && code!=LV_EVENT_PRESSING && code!=LV_EVENT_RELEASED && code!=LV_EVENT_PRESS_LOST) return;
    const uint64_t now=io.now();
    if(code==LV_EVENT_PRESS_LOST) {gesture.down=false;return;}
    lv_point_t pt; lv_indev_get_point(lv_indev_get_act(),&pt);
    if(code==LV_EVENT_PRESSED) {
        gesture.down=true;gesture.maxDistanceSquared=0;gesture.pressed=now;gesture.start=pt;return;
    }
    if(!gesture.down) return;
    if(pt.x<0 || pt.y<0 || pt.x>=240 || pt.y>=280) {gesture.down=false;return;}
    const int dx=pt.x-gesture.start.x, dy=pt.y-gesture.start.y;
    gesture.maxDistanceSquared=std::max(gesture.maxDistanceSquared,dx*dx+dy*dy);
    if(code!=LV_EVENT_RELEASED) return;
    gesture.down=false;
    if(gesture.maxDistanceSquared>=16*16) {gesture.pending=false;react(Mood::Sleepy,now);}
    else if(gesture.maxDistanceSquared>8*8 || now-gesture.pressed>=600) return;
    else if(gesture.pending && now-gesture.released<=320) {gesture.pending=false;react(Mood::Happy,now);}
    else {gesture.pending=true;gesture.released=now;}
}
void picture(Mood m,int x,int y,bool mini,Sky sky=Sky::Unknown) {
    const int w=mini?44:216,h=mini?44:126;
    auto* hit=box(lv_scr_act(),x,y,w,h,faint,mini?8:12);
    lv_obj_set_style_clip_corner(hit,true,0);
    smallPortrait=mini;
    for(auto slot:{&oldImage,&petImage}) {
        *slot=lv_img_create(hit);lv_img_set_src(*slot,art(m));lv_obj_center(*slot);
        lv_obj_clear_flag(*slot,LV_OBJ_FLAG_CLICKABLE);
    }
    lv_obj_add_flag(oldImage,LV_OBJ_FLAG_HIDDEN);
    if(sky==Sky::Rain || sky==Sky::Storm || sky==Sky::Snow) {
        for(int i=0;i<12;i++) {
            drops[i]=box(hit,(i*53+9)%216,(i*19)%126,sky==Sky::Snow?3:2,sky==Sky::Snow?3:7,0xd4edf3,2);
            lv_obj_set_style_bg_opa(drops[i],180,0);
        }
    } else if(sky==Sky::Sunny) {
        box(hit,187,8,18,18,0xffe299,9);
    }
    lv_obj_add_flag(hit,LV_OBJ_FLAG_CLICKABLE|LV_OBJ_FLAG_PRESS_LOCK);lv_obj_add_event_cb(hit,petInput,LV_EVENT_ALL,nullptr);
}
void paintPortrait(uint64_t now,Mood wanted) {
    if(!petImage) return;
    if(motion.active && now-motion.start>=fadeMs) {
        motion.from=motion.to;motion.active=false;
    }
    // Finish the current blend before retargeting, even if a second gesture
    // arrives midway. Neither whole sprite has to jump to full opacity.
    if(!motion.active && art(motion.to)!=art(wanted)) {
        motion.from=motion.to;motion.to=wanted;motion.start=now;motion.active=true;
    }
    if(lv_img_get_src(petImage)!=art(motion.to)) lv_img_set_src(petImage,art(motion.to));
    unsigned opacity=255;
    if(motion.active) {
        if(lv_img_get_src(oldImage)!=art(motion.from)) lv_img_set_src(oldImage,art(motion.from));
        lv_obj_clear_flag(oldImage,LV_OBJ_FLAG_HIDDEN);
        // Smoothstep, sampled every 20 ms with exact opaque endpoints.
        unsigned step=static_cast<unsigned>((now-motion.start)/20);
        opacity=255*step*step*(48-2*step)/4096;
    } else lv_obj_add_flag(oldImage,LV_OBJ_FLAG_HIDDEN);
    if(lv_obj_get_style_img_opa(petImage,0)!=opacity) lv_obj_set_style_img_opa(petImage,opacity,0);
}
void subhead(const char* text,Mood m) {
    picture(m,10,4,true);label(lv_scr_act(),text,63,14,169,&cat_title);
}
void headerStatus(const char* text) {
    auto* badge=box(lv_scr_act(),130,13,98,24,0xe4ecd7,12);
    auto* caption=label(badge,text,0,0,98,&cat_small,sage,LV_TEXT_ALIGN_CENTER);
    lv_obj_center(caption);
}
void weatherIcon(lv_obj_t* parent,Sky sky,int x,int y,bool small) {
    auto* image=lv_img_create(parent);
    lv_img_set_src(image,&(small?weather_icons_20:weather_icons_52)[static_cast<unsigned>(sky)]);
    lv_obj_set_pos(image,x,y);
    lv_obj_clear_flag(image,LV_OBJ_FLAG_CLICKABLE);
}
const char* advice(Sky sky,int temperature) {
    switch(sky) {
        case Sky::Storm:return "听到雷声就进屋，等雨停再出门。";
        case Sky::Rain:return "出门带把伞，台阶湿滑，慢点走。";
        case Sky::Snow:return "围好围巾，小心脚下的积雪。";
        case Sky::Fog:return "看不清远处，过马路时多等一会儿。";
        case Sky::Unknown:return "等天气更新，我再帮你看看。";
        default:break;
    }
    if(temperature>=30) return "外面热，记得带水和遮阳帽。";
    if(temperature<=12) return "今天有点凉，出门加件外套。";
    return sky==Sky::Sunny?"阳光正好，休息时一起晒太阳吧。":"带件薄外套，我们出去走走吧。";
}
void weatherPage(const Environment& env,Mood m) {
    subhead("天气",m);
    const char* status="等待天气";
    switch(env.weatherStatus) {
        case WeatherStatus::Fresh:status="服务已更新";break;
        case WeatherStatus::Sample:status="桌面示例";break;
        case WeatherStatus::Cached:status="上次缓存";break;
        case WeatherStatus::Loading:status="正在获取天气";break;
        case WeatherStatus::Error:status="天气服务不可用";break;
        case WeatherStatus::Missing:break;
    }
    headerStatus(status);
    auto* root=lv_scr_act();
    auto* card=box(root,12,55,216,91,env.sky==Sky::Sunny?0xffebbd:0xe2ece8,12);
    weatherIcon(card,env.sky,8,6,false);
    std::string summary=env.weather;
    const auto pos=summary.find_last_of(' ');
    const bool hasTemp=pos!=std::string::npos && summary.find("°",pos)!=std::string::npos;
    const auto condition=hasTemp?summary.substr(0,pos):summary;
    const auto temperature=hasTemp?summary.substr(pos+1):"";
    label(card,hasTemp?temperature.c_str():"--",69,5,141,&cat_title,ink);
    label(card,condition.c_str(),69,32,141,&cat_text,sage);
    label(card,env.weatherDetail[0]?env.weatherDetail:(hasTemp?"武汉 · 手动场景":"等待天气数据"),10,65,196,&cat_small,muted);
    auto* note=box(root,12,153,216,66,white,11);
    label(note,"猫猫叮嘱",10,7,150,&cat_text,sage);
    label(note,advice(env.sky,hasTemp?std::atoi(temperature.c_str()):20),10,35,196,&cat_small,ink);
    pair("返回",Action::Menu,"刷新",Action::WeatherRefresh);
}

// -1 follows today's month, including when the simulated clock crosses midnight.
int viewedMonth=-1;
void markDate(lv_event_t* event) {
    auto* matrix=lv_event_get_target(event);
    const auto selected=lv_btnmatrix_get_selected_btn(matrix);
    if(selected<7 || selected==LV_BTNMATRIX_BTN_NONE ||
       lv_btnmatrix_has_btn_ctrl(matrix,selected,LV_BTNMATRIX_CTRL_DISABLED)) return;
    lv_calendar_date_t date{};
    if(lv_calendar_get_pressed_date(lv_obj_get_parent(matrix),&date)!=LV_RES_OK) return;
    const int key=date.year*100+date.month;
    io.saveMarks(key,io.readMarks(key)^(uint32_t{1}<<(date.day-1)));
    refresh=true;
}
void calendarCellStyle(lv_event_t* event) {
    auto* part=lv_event_get_draw_part_dsc(event);
    if(part->part!=LV_PART_ITEMS || !part->rect_dsc || !part->label_dsc) return;
    auto* matrix=lv_event_get_target(event);
    auto& rect=*part->rect_dsc;
    auto& text=*part->label_dsc;
    if(part->id<7) {text.color=lv_color_hex(sage);return;}
    if(lv_btnmatrix_has_btn_ctrl(matrix,part->id,LV_BTNMATRIX_CTRL_DISABLED)) {
        text.opa=LV_OPA_TRANSP;
        return;
    }
    if(lv_btnmatrix_has_btn_ctrl(matrix,part->id,LV_BTNMATRIX_CTRL_CUSTOM_2)) {
        rect.bg_color=lv_color_hex(0xf4c997);rect.bg_opa=LV_OPA_COVER;
    }
    if(lv_btnmatrix_has_btn_ctrl(matrix,part->id,LV_BTNMATRIX_CTRL_CUSTOM_1)) {
        rect.border_color=lv_color_hex(sage);rect.border_width=2;
    }
}
int currentMonth(const Environment& env,int& day) {
    int y=0,m=0;
    if(std::sscanf(env.date,"%d-%d-%d",&y,&m,&day)!=3 || y<1900 || y>2100 || m<1 || m>12 || day<1 || day>31)
        return -1;
    return y*12+m-1;
}
void monthArrow(int x,const char* text,Action act) {
    auto* arrow=box(lv_scr_act(),x,50,44,28,faint,8);
    auto* name=label(arrow,text,0,0,44,&cat_text,sage,LV_TEXT_ALIGN_CENTER);
    lv_obj_center(name);bind(arrow,act);
}
void calendarPage(const Environment& env,Mood m) {
    subhead("日历",m);
    int day=0;
    const int today=currentMonth(env,day);
    if(today<0) {
        headerStatus("未校时");
        label(lv_scr_act(),"等待校时",16,84,208,&cat_title,sage);
        label(lv_scr_act(),"配网完成后自动校准日期",16,125,208,&cat_text,muted);
        button("返回",12,226,216,Action::Menu);return;
    }
    headerStatus(env.clockSynced?(std::strcmp(env.network,"已连接")==0?"北京时间":"离线走时"):"本机北京时间");
    const int month=viewedMonth<0?today:viewedMonth;
    const int year=month/12, number=month%12+1;
    char buf[32]; std::snprintf(buf,sizeof(buf),"%d 年 %d 月",year,number);
    monthArrow(12,"<",Action::PrevMonth);monthArrow(184,">",Action::NextMonth);
    label(lv_scr_act(),buf,56,53,128,&cat_text,ink,LV_TEXT_ALIGN_CENTER);
    auto* calendar=lv_calendar_create(lv_scr_act());
    lv_obj_set_pos(calendar,12,81);lv_obj_set_size(calendar,216,123);
    lv_obj_clear_flag(calendar,LV_OBJ_FLAG_SCROLLABLE|LV_OBJ_FLAG_CLICKABLE);
    lv_obj_set_style_pad_all(calendar,0,0);lv_obj_set_style_border_width(calendar,0,0);
    lv_obj_set_style_bg_opa(calendar,LV_OPA_TRANSP,0);
    auto* matrix=lv_calendar_get_btnmatrix(calendar);
    lv_obj_remove_style_all(matrix);
    lv_obj_set_width(matrix,lv_pct(100));lv_obj_set_flex_grow(matrix,1);
    lv_obj_set_style_pad_gap(matrix,0,0);
    lv_obj_set_style_text_font(matrix,&cat_small,LV_PART_ITEMS);
    lv_obj_set_style_text_color(matrix,lv_color_hex(ink),LV_PART_ITEMS);
    lv_obj_set_style_radius(matrix,5,LV_PART_ITEMS);
    static const char* weekdays[]={"一","二","三","四","五","六","日"};
    lv_calendar_set_day_names(calendar,weekdays);
    lv_calendar_set_today_date(calendar,today/12,today%12+1,day);
    lv_calendar_set_showed_date(calendar,year,number);
    static lv_calendar_date_t highlights[31];
    int count=0;
    uint32_t mask=io.readMarks(year*100+number);
    for(int i=0;i<31;i++) if(mask&(uint32_t{1}<<i))
        highlights[count++]={static_cast<uint16_t>(year),static_cast<int8_t>(number),static_cast<int8_t>(i+1)};
    lv_calendar_set_highlighted_dates(calendar,highlights,count);
    lv_obj_add_event_cb(matrix,calendarCellStyle,LV_EVENT_DRAW_PART_BEGIN,nullptr);
    lv_obj_add_event_cb(matrix,markDate,LV_EVENT_VALUE_CHANGED,nullptr);
    label(lv_scr_act(),"点日期标记重点日",12,205,216,&cat_small,muted,LV_TEXT_ALIGN_CENTER);
    pair("返回",Action::Menu,"今天",Action::Today);
}
void homeHeader(const Environment& env) {
    auto* root=lv_scr_act();
    label(root,env.clock,12,8,79,&cat_text,ink);
    label(root,env.network,92,12,53,&cat_small,sage,LV_TEXT_ALIGN_RIGHT);
    auto* hit=box(root,148,0,82,44,paper,8);
    const std::string summary=env.weather;
    auto number=summary.find_first_of("-0123456789");
    auto end=summary.find("°",number);
    std::string shortText=(number!=std::string::npos && end!=std::string::npos && end-number<=5)
                           ?summary.substr(number,end-number+2):(env.sky==Sky::Unknown?"暂无天气":"天气");
    if(number==std::string::npos && env.weatherStatus==WeatherStatus::Loading) shortText="获取中";
    if(number==std::string::npos && env.weatherStatus==WeatherStatus::Error) shortText="更新失败";
    // Reserve a full tap target around the small weather mark.
    weatherIcon(hit,env.sky,4,12,true);
    label(hit,shortText.c_str(),27,13,53,&cat_small,ink,LV_TEXT_ALIGN_CENTER);
    bind(hit,Action::Weather);
}
const char* caption(Mood m,Sky sky,uint64_t now) {
    if(now>=reactUntil && timer.phase==Phase::Idle) {
        if((sky==Sky::Rain || sky==Sky::Storm) && m==Mood::Sleepy) return "听着雨声睡着了";
        if(sky==Sky::Sunny && m==Mood::Happy) return "晒着太阳，好开心";
    }
    return moodText(m);
}
void handle(lv_event_t* e) {
    const auto cmd=static_cast<Action>(reinterpret_cast<uintptr_t>(lv_event_get_user_data(e)));
    uint64_t now=io.now(); lastActivity=now; gesture={};
    switch(cmd) {
        case Action::Home: page=Page::Home; break;
        case Action::Timer: page=Page::Timer; break;
        case Action::Durations: page=Page::Durations; break;
        case Action::Menu: page=Page::Menu; break;
        case Action::Settings: page=Page::Settings; break;
        case Action::Weather: page=Page::Weather; break;
        case Action::Calendar: viewedMonth=-1;page=Page::Calendar;break;
        case Action::Today: viewedMonth=-1;break;
        case Action::PrevMonth: case Action::NextMonth: {
            int day=0;const int month=viewedMonth<0?currentMonth(io.read(),day):viewedMonth;
            if(month>=0) viewedMonth=std::clamp(month+(cmd==Action::NextMonth?1:-1),1900*12,2100*12+11);
            break;
        }
        case Action::Network: page=Page::Network; break;
        case Action::Controls: page=Page::Controls; break;
        case Action::Toggle: timer.toggle(now); break;
        case Action::Skip: timer.skip(now); celebrateUntil=0; page=Page::Timer; break;
        case Action::Reset: timer.reset(); celebrateUntil=0; page=Page::Timer; break;
        case Action::CycleSetting: setting=(setting+1)%4; break;
        case Action::Minus: adjust(-1); break;
        case Action::Plus: adjust(1); break;
        case Action::Quieter: case Action::Louder:
            timer.prefs.volume=std::clamp(timer.prefs.volume+(cmd==Action::Louder?5:-5),0,100);
            io.save(timer.prefs);tone(100);break;
        case Action::WeatherRefresh: io.requestWeather();break;
        case Action::Mute: timer.prefs.sound=!timer.prefs.sound; io.save(timer.prefs); break;
        case Action::Provision: io.requestProvision(); break;
        case Action::Done: celebrateUntil=0; page=Page::Timer; break;

    }
    refresh=true;
}
void draw(uint64_t now,const Environment& env) {
    auto* root=lv_scr_act(); lv_obj_clean(root); lv_obj_remove_style_all(root);
    lv_obj_clear_flag(root,LV_OBJ_FLAG_SCROLLABLE);
    lv_obj_set_style_bg_color(root,lv_color_hex(paper),0); lv_obj_set_style_bg_opa(root,255,0);
    remainingLabel=progress=petImage=oldImage=petCaption=nullptr;
    for(auto& drop:drops) drop=nullptr;
    gesture.down=false; lastSecond=~0u;
    const Mood m=mood(now,env.sky);
    char buf[100];
    if(now<celebrateUntil && page!=Page::Home && page!=Page::Timer) {
        title("收获一颗番茄"); picture(Mood::Celebrate,12,48,false);
        snprintf(buf,sizeof(buf),"累计完成 %u 轮",timer.prefs.completed);
        label(root,buf,12,184,216,&cat_title,ink,LV_TEXT_ALIGN_CENTER);
        button("进入休息",12,226,216,Action::Done,true); return;
    }
    switch(page) {
        case Page::Home:
            homeHeader(env);
            picture(m,12,44,false,env.sky);
            petCaption=label(root,now<celebrateUntil?"收获一颗番茄":caption(m,env.sky,now),12,173,216,&cat_title);
            if(timer.phase==Phase::Idle) label(root,"单击轻抚 · 双击逗玩 · 滑动安抚",12,201,216,&cat_small,muted);
            else {label(root,timer.paused?"已暂停":stage(),12,201,105,&cat_text);
                  remainingLabel=label(root,"",130,201,97,&cat_text,rust,LV_TEXT_ALIGN_RIGHT);}
            pair("更多",Action::Menu,"番茄钟",Action::Timer); break;
        case Page::Timer: {
            label(root,"番茄钟",12,9,82,&cat_title);
            auto* edit=box(root,160,0,70,44,paper,8);
            label(edit,"调时长",0,13,70,&cat_text,sage,LV_TEXT_ALIGN_CENTER);bind(edit,Action::Durations);

            snprintf(buf,sizeof(buf),"%u / %d 轮",std::min(timer.inCycle + (timer.phase==Phase::ShortBreak || timer.phase==Phase::LongBreak ? 0u : 1u),(unsigned)timer.prefs.rounds),timer.prefs.rounds);
            auto* badge=box(root,96,12,60,21,0xe4ecd7,10);
            label(badge,buf,0,2,60,&cat_small,sage,LV_TEXT_ALIGN_CENTER);
            auto* panel=box(root,10,50,220,106,(timer.phase==Phase::ShortBreak||timer.phase==Phase::LongBreak)?0xe3e8cf:0xf2dfc9,15);
            label(panel,timer.paused?"已暂停":stage(),0,7,220,&cat_small,sage,LV_TEXT_ALIGN_CENTER);
            remainingLabel=label(panel,"",0,29,220,&cat_digits,ink,LV_TEXT_ALIGN_CENTER);
            auto* track=box(panel,20,89,180,5,0xcfbd98,3); progress=box(track,0,0,1,5,rust,3);
            picture(m,12,164,true);
            petCaption=label(root,caption(m,env.sky,now),62,179,timer.phase==Phase::Idle?163:90,&cat_small,muted);
            if(timer.phase!=Phase::Idle) {
                auto* tools=box(root,157,164,71,44,faint,9);
                label(tools,"阶段操作",0,14,71,&cat_small,ink,LV_TEXT_ALIGN_CENTER);bind(tools,Action::Controls);
            }
            pair("首页",Action::Home,timer.phase==Phase::Idle?"开始专注":(timer.paused?"继续":"暂停"),Action::Toggle);
            break;
        }
        case Page::Controls:
            subhead("阶段操作",m); button("跳过当前阶段",12,70,216,Action::Skip);
            button("重置本轮计时",12,125,216,Action::Reset);
            label(root,"跳过和重置不计完成",12,182,216,&cat_text,muted,LV_TEXT_ALIGN_CENTER);
            button("返回番茄钟",12,226,216,Action::Timer,true); break;
        case Page::Menu:
            subhead("书房工具",m); button("天气",12,58,103,Action::Weather); button("日历",123,58,105,Action::Calendar);
            button("设置",12,113,103,Action::Settings); button("网络",123,113,105,Action::Network);
            label(root,env.battery,12,176,216,&cat_text,muted,LV_TEXT_ALIGN_CENTER);
            button("返回首页",12,226,216,Action::Home,true); break;
        case Page::Durations:
            subhead("番茄钟时长",m); button(settingName(),12,49,216,Action::CycleSetting);
            snprintf(buf,sizeof(buf),"%d %s",settingValue(),setting==3?"轮":"分钟");
            label(root,buf,60,102,120,&cat_title,ink,LV_TEXT_ALIGN_CENTER);
            button("－",12,96,44,Action::Minus); button("＋",184,96,44,Action::Plus);
            label(root,debugMode?"体验固定为秒":"新时长从下一阶段生效",12,166,216,&cat_text,muted,LV_TEXT_ALIGN_CENTER);
            button("返回番茄钟",12,226,216,Action::Timer,true);break;
        case Page::Settings:
            subhead("设置",m);label(root,"提示音量",12,66,216,&cat_text,muted,LV_TEXT_ALIGN_CENTER);
            button("－",12,97,48,Action::Quieter);button("＋",180,97,48,Action::Louder);
            snprintf(buf,sizeof(buf),"%d%%",timer.prefs.volume);
            label(root,buf,64,105,112,&cat_title,ink,LV_TEXT_ALIGN_CENTER);
            button(timer.prefs.sound?"提示音：开启":"提示音：关闭",12,150,216,Action::Mute);
            pair("返回",Action::Menu,"网络设置",Action::Network); break;
        case Page::Network:
            subhead("网络设置",m); label(root,env.network,14,78,212,&cat_title,sage);
            label(root,"通过手机热点页面配网",14,125,212,&cat_text,muted);
            pair("返回",Action::Menu,"请求配网",Action::Provision); break;
        case Page::Weather: weatherPage(env,m);break;
        case Page::Calendar: calendarPage(env,m);break;
    }
}
}  // namespace
void mount(Ports ports, Preferences prefs, bool quick) {
    io=ports; timer=Pomodoro(quick); if(prefs.valid()) timer.prefs=prefs;
    page=Page::Home; debugMode=quick; refresh=true; lastActivity=io.now();
    celebrateUntil=reactUntil=0; gesture={}; motion={}; setting=0; lastSnapshot.clear(); tick();
}
void tick() {
    const uint64_t now=io.now(); const auto prior=timer.phase;
    if(timer.update(now)) {
        celebrateUntil=now+2400; reactUntil=0;gesture.pending=false; io.save(timer.prefs);
        tone(100);
    } else if(prior!=timer.phase) tone(100);
    const Environment env=io.read();
    if(gesture.pending && now-gesture.released>320) {gesture.pending=false;react(Mood::Touched,now);}
    const Mood m=mood(now,env.sky);
    std::string snapshot=std::to_string(static_cast<int>(timer.phase))+"/"+std::to_string(now<celebrateUntil)+
        "/"+std::to_string(env.clockSynced)+"/"+env.clock+"/"+env.network+"/"+env.weather+"/"+env.battery+"/"+env.date+"/"+env.weatherDetail+"/"+
        std::to_string(static_cast<int>(env.sky))+"/"+std::to_string(static_cast<int>(env.weatherStatus));
    if(refresh || snapshot!=lastSnapshot) {
        draw(now,env); refresh=false; lastSnapshot=snapshot;
    }
    paintPortrait(now,m);
    if(petCaption) {
        const char* text=now<celebrateUntil?"收获一颗番茄":caption(m,env.sky,now);
        if(strcmp(text,lv_label_get_text(petCaption))) lv_label_set_text(petCaption,text);
    }
    for(int i=0;i<12 && drops[i];i++) lv_obj_set_y(drops[i],static_cast<int>((now/(env.sky==Sky::Snow?22:8)+i*19)%133)-7);
    const auto seconds=static_cast<unsigned>((timer.remaining(now)+999)/1000);
    if(remainingLabel && seconds!=lastSecond) {
        char text[24]; snprintf(text,sizeof(text),"%02u:%02u",seconds/60,seconds%60);
        lv_label_set_text(remainingLabel,text);
        if(progress && timer.duration) {
            auto elapsed=timer.duration-std::min(timer.duration,timer.remaining(now));
            lv_obj_set_width(progress,std::max(1,static_cast<int>(180*elapsed/timer.duration)));
        }
        lastSecond=seconds;
    }
}
}  // namespace catmate
