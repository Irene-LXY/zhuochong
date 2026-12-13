#pragma once
#include "ui.hpp"
#include <ctime>
#include <future>
#include <string>

namespace catmate::simulator {
struct WeatherReport {
    std::string summary, detail, error;
    Sky sky=Sky::Unknown;
};
using WeatherReader=WeatherReport(*)();
WeatherReport fetchWuhanWeather();
// Implemented by the platform HTTPS client. Never log the request path (it may contain a key).
std::string httpsGet(const std::string& host,const std::string& path);

class DesktopServices {
public:
    explicit DesktopServices(WeatherReader read=fetchWuhanWeather):reader(read){}
    void startClock(Environment&,uint64_t now,std::time_t utc);
    void connect(Environment&,uint64_t now,std::time_t utc);
    void provision(Environment&);
    void refresh(Environment&,uint64_t now);
    void tick(Environment&,uint64_t now);
    void sampleMode();
private:
    WeatherReader reader;
    std::future<WeatherReport> pending;
    uint64_t generation=0,requestedGeneration=0,nextFetch=0,clockTick=0;
    std::time_t clockUtc=0,lastMinute=-1;
    bool online=false,sample=false;
    char clockText[8]{},dateText[16]{};
    WeatherReport last;
    std::string detail;
};
}
