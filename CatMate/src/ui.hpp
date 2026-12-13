#pragma once
#include "pomodoro.hpp"
namespace catmate {
enum class Sky { Unknown, Sunny, Cloudy, Rain, Storm, Snow, Fog };
enum class WeatherStatus { Missing, Loading, Sample, Fresh, Cached, Error };
struct Environment {
    // Providers own these UTF-8 strings until the next UI tick (one UI thread).
    const char* network = "离线";
    const char* weather = "暂无天气";
    const char* clock = "待校时";
    const char* battery = "电量未知";
    const char* date = "待校时";
    const char* weatherDetail = "";
    bool clockSynced = false;
    Sky sky = Sky::Unknown;
    WeatherStatus weatherStatus = WeatherStatus::Missing;
};
struct Ports {
    uint64_t (*now)();
    void (*save)(const Preferences&);
    void (*beep)(unsigned milliseconds, unsigned volumePercent);
    Environment (*read)();
    void (*requestProvision)();
    void (*requestWeather)();
    // One bit per day (day 1 is bit 0), keyed by year * 100 + month.
    uint32_t (*readMarks)(int yearMonth);
    void (*saveMarks)(int yearMonth, uint32_t days);
};
void mount(Ports ports, Preferences preferences, bool quick = false);
void tick();
}
