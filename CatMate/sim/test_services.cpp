#include "desktop_services.hpp"
#include <atomic>
#include <cassert>
#include <cstring>
#include <thread>
using namespace catmate;
using namespace catmate::simulator;
namespace {
std::atomic<int> requests{0};
std::atomic<bool> available{true},releaseRequest{true};
WeatherReport read(){
    ++requests;
    while(!releaseRequest)std::this_thread::yield();
    return available?WeatherReport{"小雨 7°","武汉 · 高德 12-06 23:00",{},Sky::Rain}:WeatherReport{{},{},"天气更新失败"};
}
void awaitStatus(DesktopServices& services,Environment& env,uint64_t tick,WeatherStatus expected){
    for(int i=0;i<5000;++i){
        services.tick(env,tick);
        if(env.weatherStatus==expected)return;
        std::this_thread::sleep_for(std::chrono::milliseconds(1));
    }
    assert(false && "weather request did not resolve");
}
}
int main(){
    Environment env;DesktopServices s(read);
    s.startClock(env,0,57598);
    assert(!env.clockSynced && !strcmp(env.date,"1970-01-01") && !strcmp(env.clock,"23:59"));
    assert(env.weatherStatus==WeatherStatus::Missing && requests==0);
    releaseRequest=false;
    s.connect(env,100,57599); // 15:59:59 UTC -> 23:59:59 in Wuhan.
    assert(env.clockSynced && !strcmp(env.clock,"23:59")&&!strcmp(env.date,"1970-01-01")&&env.weatherStatus==WeatherStatus::Loading);
    s.tick(env,1100);assert(!strcmp(env.clock,"00:00")&&!strcmp(env.date,"1970-01-02"));
    releaseRequest=true;awaitStatus(s,env,1100,WeatherStatus::Fresh);
    assert(env.sky==Sky::Rain&&!strcmp(env.weather,"小雨 7°"));
    s.connect(env,1200,57600);assert(requests==1);
    available=false;s.refresh(env,1400);awaitStatus(s,env,1500,WeatherStatus::Cached);
    assert(!strcmp(env.weather,"小雨 7°") && requests==2);
    s.provision(env);s.tick(env,61500);assert(!strcmp(env.clock,"00:01") && requests==2);
    Environment empty;DesktopServices late(read);releaseRequest=false;
    late.connect(empty,0,57600);late.provision(empty);releaseRequest=true;
    for(int i=0;i<20;i++){late.tick(empty,1000);std::this_thread::sleep_for(std::chrono::milliseconds(1));}
    assert(empty.weatherStatus==WeatherStatus::Missing);
    late.connect(empty,2000,57602);awaitStatus(late,empty,2010,WeatherStatus::Error);
    puts("PASS automatic sync, rollover, non-blocking fetch, cache, duplicate command, offline clock and stale response");
}
