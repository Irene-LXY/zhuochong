#include <Arduino.h>
#include <Preferences.h>
#include <Wire.h>
#include <ctime>
#include "app.h"
#include "weather.h"
#include "ChappieCore/PanelPower.h"
#include "ChappieCore/lv_porting/lv_port_disp.h"
#include "ChappieCore/lv_porting/lv_port_indev.h"

namespace CatMateBoard {
namespace {
using State = NetworkFlow::State;
using catmate::WeatherStatus;

bool mounted = false, provision = false;
catmate::Environment snapshot;
uint64_t nowMs() { return esp_timer_get_time() / 1000; }

// Never store raw C++ bool/padding or overwrite the provisioning namespace.
Preferences store;
bool writable = false;
struct Settings {
    uint32_t version, completed;
    uint8_t work, rest, longRest, rounds, sound, volume;
    uint8_t reserved[2];
};
catmate::Preferences load() {
    Settings data{};
    if (!writable || store.getBytesLength("settings") != sizeof(data) ||
        store.getBytes("settings", &data, sizeof(data)) != sizeof(data) ||
        data.version != 1 || data.sound > 1) return {};
    catmate::Preferences p{data.work, data.rest, data.longRest, data.rounds,
                           data.sound != 0, data.completed, data.volume};
    return p.valid() ? p : catmate::Preferences{};
}
void save(const catmate::Preferences& p) {
    if (!p.valid() || !writable) return;
    const Settings data{1, p.completed, uint8_t(p.work), uint8_t(p.shortBreak),
                        uint8_t(p.longBreak), uint8_t(p.rounds), uint8_t(p.sound),
                        uint8_t(p.volume), {}};
    if (store.putBytes("settings", &data, sizeof(data)) != sizeof(data))
        Serial.println("[CatMate] NVS settings save failed");
}
uint32_t readMarks(int month) {
    char key[16];
    snprintf(key, sizeof(key), "m%d", month);
    return writable ? store.getUInt(key, 0) : 0;
}
void saveMarks(int month, uint32_t days) {
    char key[16];
    snprintf(key, sizeof(key), "m%d", month);
    if (writable && store.putUInt(key, days) != sizeof(days))
        Serial.println("[CatMate] NVS calendar save failed");
}

class Buzzer : private GPIO_PORT {
    static constexpr uint8_t channel = 0; // Backlight uses channel 7 on a separate timer.
    uint64_t stopAt = 0;
public:
    void begin() { _GPIO_PWM_init(Board::BUZZER, channel, 4000); }
    void play(unsigned ms, unsigned volume) {
        _GPIO_PWM_setDuty(channel, uint8_t(volume * 128 / 100));
        stopAt = nowMs() + ms;
    }
    void poll() {
        if (stopAt && nowMs() >= stopAt) {
            _GPIO_PWM_setDuty(channel, 0);
            stopAt = 0;
        }
    }
} buzzer;

const char* networkLabel(State s) {
    switch (s) {
        case State::Provisioning: return "待配网";
        case State::ConnectingSaved: case State::ConnectingCandidate: return "连接中";
        case State::Saving: return "保存中";
        case State::Connected: return "已连接";
        default: return "离线";
    }
}
void updateClock() {
    static char clock[8], date[16];
    static time_t lastMinute = 0;
    const time_t utc = time(nullptr);
    if (utc < 1704067200 || utc / 60 == lastMinute) return; // Wait for a plausible system clock.
    const time_t beijing = utc + 8 * 3600;
    tm local{};
    if (!gmtime_r(&beijing, &local)) return;
    lastMinute = utc / 60;
    strftime(clock, sizeof(clock), "%H:%M", &local);
    strftime(date, sizeof(date), "%Y-%m-%d", &local);
    snapshot.clock = clock;
    snapshot.date = date;
    snapshot.clockSynced = true;
}

Weather::Observation cached;
bool online = false, busy = false, discard = false, refresh = false;
uint64_t nextFetch = 0;
void unavailable() {
    snapshot.weatherStatus = cached.summary[0] ? WeatherStatus::Cached : WeatherStatus::Error;
}
void updateServices(State state) {
    snapshot.network = networkLabel(state);
    if (online != (state == State::Connected)) {
        online = state == State::Connected;
        if (online) {
            configTime(0, 0, "ntp.aliyun.com", "pool.ntp.org");
            nextFetch = 0;
        } else {
            discard = busy;
            snapshot.weatherStatus = cached.summary[0] ? WeatherStatus::Cached : WeatherStatus::Missing;
        }
    }
    updateClock();
    Weather::Observation response;
    if (busy && Weather::receive(response)) {
        busy = false;
        if (!discard) {
            if (response.summary[0]) {
                cached = response;
                snapshot.weather = cached.summary;
                snapshot.weatherDetail = cached.detail;
                snapshot.sky = cached.sky;
                snapshot.weatherStatus = WeatherStatus::Fresh;
                nextFetch = nowMs() + 30 * 60 * 1000;
            } else unavailable();
        }
        discard = false;
    }
    if (online && snapshot.clockSynced) {
        if (!busy && (refresh || nowMs() >= nextFetch)) {
            nextFetch = nowMs() + 60 * 1000;
            busy = Weather::request();
            if (busy) snapshot.weatherStatus = WeatherStatus::Loading;
            else unavailable();
        }
    } else if (refresh) unavailable();
    refresh = false;
}
} // namespace

bool begin() {
    if (mounted) return true;
    pinMode(Board::LCD_BACKLIGHT, OUTPUT);
    digitalWrite(Board::LCD_BACKLIGHT, 0);
    buzzer.begin();
    if (!Wire.begin(Board::I2cSda, Board::I2cScl, 100000)) return false;
    Wire.setTimeOut(20);
    if (!PanelPower{}.enable(Wire)) {
        Serial.println("[CatMate] AXP173 LDO2 setup failed; LCD and touch skipped");
        return false;
    }
    delay(20); // Initial settling margin, to be checked on the course PCB.
    lv_init();
    lv_port_disp_init(); // LGFX owns the one shared display/touch reset.
    if (!lv_disp_get_default()) return false;
    lv_port_indev_init();
    writable = store.begin("catmate", false);
    if (!writable) Serial.println("[CatMate] running without persistent UI settings");
    catmate::Ports ports{
        nowMs, save,
        [](unsigned ms, unsigned volume) { buzzer.play(ms, volume); },
        [] { return snapshot; },
        [] { provision = true; },
        [] { refresh = true; },
        readMarks, saveMarks
    };
    catmate::mount(ports, load());
    mounted = true;
    return true;
}

bool poll(State state) {
    if (!mounted) return false;
    buzzer.poll();
    updateServices(state);
    catmate::tick();
    lv_timer_handler(); // lv_conf.h uses millis(); no second lv_tick_inc().
    const bool requested = provision;
    provision = false;
    return requested;
}
} // namespace CatMateBoard
