#include "desktop_services.hpp"
#include "third_party/picojson.h"
#include <chrono>
#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <filesystem>
#include <fstream>
#include <stdexcept>

namespace catmate::simulator {
namespace {
picojson::value response(const char* host,const std::string& path) {
    const std::string bytes=httpsGet(host,path);
    picojson::value value;
    if(bytes.empty()||!picojson::parse(value,bytes).empty())throw std::runtime_error("response");
    return value;
}
const std::string& text(const picojson::value& value) {
    if(!value.is<std::string>())throw std::runtime_error("field");
    return value.get<std::string>();
}
std::string readKey() {
#ifdef _WIN32
    const auto* home=_wgetenv(L"USERPROFILE");
#else
    const auto* home=std::getenv("HOME");
#endif
    std::string key;
    if(home) std::ifstream(std::filesystem::path(home)/".config"/"catmate"/"weather-key")>>key;
    return key;
}
Sky classify(const std::string& condition) {
    for(auto [word,sky]:{std::pair{"雷",Sky::Storm},{"雪",Sky::Snow},{"冰雹",Sky::Snow},{"冰粒",Sky::Snow},{"雨",Sky::Rain},
                         {"雾",Sky::Fog},{"霾",Sky::Fog},{"尘",Sky::Fog},{"沙",Sky::Fog},{"晴",Sky::Sunny},{"阴",Sky::Cloudy},{"云",Sky::Cloudy}})
        if(condition.find(word)!=std::string::npos)return sky;
    return Sky::Unknown;
}
WeatherReport report(const std::string& condition,double temp,Sky sky,const std::string& provider,const std::string& stamp) {
    if(!std::isfinite(temp)||temp< -80||temp>65||condition.empty()||stamp.size()<16||stamp[13]!=':')
        throw std::runtime_error("observation");
    return {condition+" "+std::to_string(std::lround(temp))+"°","武汉 · "+provider+" "+stamp.substr(5,11),{},sky};
}
}
WeatherReport fetchWuhanWeather() {
    try {
        const auto key=readKey();
        if(!key.empty()){
            if(key.size()!=32||key.find_first_not_of("0123456789abcdefABCDEF")!=std::string::npos)
                return {{},{},"高德密钥格式错误"};
            const auto root=response("restapi.amap.com","/v3/weather/weatherInfo?city=420100&extensions=base&output=JSON&key="+key);
            if(!root.is<picojson::object>()||text(root.get("status"))!="1")
                return {{},{},"高德请求失败，请检查密钥"};
            const auto& rows=root.get("lives");
            if(!rows.is<picojson::array>()||rows.get<picojson::array>().empty())throw std::runtime_error("empty");
            const auto& row=rows.get<picojson::array>().front();
            if(!row.is<picojson::object>())throw std::runtime_error("row");
            const auto& cond=text(row.get("weather"));
            return report(cond,std::stod(text(row.get("temperature"))),classify(cond),"高德",text(row.get("reporttime")));
        }
        const auto root=response("api.open-meteo.com","/v1/forecast?latitude=30.59&longitude=114.31&current=temperature_2m,weather_code&timezone=Asia%2FShanghai");
        if(!root.is<picojson::object>())throw std::runtime_error("response");
        const auto& cur=root.get("current");
        if(!cur.is<picojson::object>()||!cur.get("temperature_2m").is<double>()||!cur.get("weather_code").is<double>())
            throw std::runtime_error("current");
        int code=static_cast<int>(cur.get("weather_code").get<double>());
        const char* cond="多云";
        if(code==0||code==1)cond="晴";
        else if(code==45||code==48)cond="雾";
        else if((code>=71&&code<=77)||code==85||code==86)cond="雪";
        else if(code>=95)cond="雷雨";
        else if(code>=51)cond="雨";
        auto stamp=text(cur.get("time"));if(stamp.size()>10)stamp[10]=' ';
        return report(cond,cur.get("temperature_2m").get<double>(),classify(cond),"Open-Meteo",stamp);
    } catch(const std::exception&) {return {{},{},"天气更新失败，请稍后刷新"};}
}
void DesktopServices::startClock(Environment& env,uint64_t now,std::time_t utc) {
    if(utc<=0) return;
    clockUtc=utc;clockTick=now;lastMinute=-1;
    tick(env,now);
}
void DesktopServices::connect(Environment& env,uint64_t now,std::time_t utc) {
    online=true;sample=false;env.network="已连接";
    if(utc>0){env.clockSynced=true;startClock(env,now,utc);}
    if(!pending.valid() && (last.summary.empty()||env.weatherStatus!=WeatherStatus::Fresh||now>=nextFetch))
        refresh(env,now);
    std::printf("wifidone OK: Beijing time %s %s; Wuhan weather service active.\n",env.date,env.clock);
    std::fflush(stdout);
}
void DesktopServices::provision(Environment& env) {
    online=false;sample=false;++generation;nextFetch=0;env.network="待配网";
    env.weather=last.summary.empty()?"暂无天气":last.summary.c_str();
    env.sky=last.sky;env.weatherStatus=last.summary.empty()?WeatherStatus::Missing:WeatherStatus::Cached;
    env.weatherDetail=last.detail.c_str();
}
void DesktopServices::sampleMode(){++generation;sample=true;}
void DesktopServices::refresh(Environment& env,uint64_t now) {
    sample=false;nextFetch=now;
    if(!online){
        env.weather=last.summary.empty()?"暂无天气":last.summary.c_str();env.sky=last.sky;
        env.weatherDetail=last.summary.empty()?"等待联网":last.detail.c_str();
        env.weatherStatus=last.summary.empty()?WeatherStatus::Error:WeatherStatus::Cached;
        return;
    }
    if(pending.valid())return;
    requestedGeneration=generation;
    env.weatherStatus=WeatherStatus::Loading;
    env.weather=last.summary.empty()?"获取中":last.summary.c_str();
    env.weatherDetail=last.detail.c_str();env.sky=last.sky;
    pending=std::async(std::launch::async,reader);
}
void DesktopServices::tick(Environment& env,uint64_t now) {
    if(clockUtc && now>=clockTick){
        std::time_t cn=clockUtc+8*3600+(now-clockTick)/1000;
        if(cn/60!=lastMinute){
            std::tm value{};
#ifdef _WIN32
            gmtime_s(&value,&cn);
#else
            gmtime_r(&cn,&value);
#endif
            std::strftime(clockText,sizeof(clockText),"%H:%M",&value);
            std::strftime(dateText,sizeof(dateText),"%Y-%m-%d",&value);
            env.clock=clockText;env.date=dateText;lastMinute=cn/60;
        }
    }
    if(pending.valid()&&pending.wait_for(std::chrono::seconds(0))==std::future_status::ready){
        auto result=pending.get();
        if(requestedGeneration==generation && online && !sample){
            if(result.error.empty()){
                last=std::move(result);env.sky=last.sky;env.weather=last.summary.c_str();env.weatherStatus=WeatherStatus::Fresh;
                detail=last.detail;nextFetch=now+900000;
            }else{
                env.weather=last.summary.empty()?"暂无天气":last.summary.c_str();env.sky=last.sky;
                env.weatherStatus=last.summary.empty()?WeatherStatus::Error:WeatherStatus::Cached;
                detail=last.summary.empty()?result.error:last.detail;nextFetch=now+60000;
            }
            env.weatherDetail=detail.c_str();std::printf("Weather: %s | %s\n",env.weather,env.weatherDetail);std::fflush(stdout);
        }
    }
    if(online&&!sample&&!pending.valid()&&now>=nextFetch)refresh(env,now);
}
}
