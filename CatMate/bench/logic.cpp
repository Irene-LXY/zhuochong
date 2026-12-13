// Same command runner on the Mac and on the S3. Only commands advance UI time.
#include "ui.hpp"
#include "lvgl.h"
#include <algorithm>
#include <cstdio>
#include <cstdlib>
#include <string>
#include <vector>
#ifdef ARDUINO
#include <Arduino.h>
#include <Wire.h>
#endif

namespace {
using namespace catmate;
using Words = std::vector<std::string>;
constexpr int width = 240, height = 280;
lv_color_t pixels[width * 24];
lv_point_t point{};
bool down = false;
uint64_t simulatedMs = 0;
Environment env;
Preferences saved;
unsigned beeps = 0;
std::string weather, battery;

void advance(unsigned ms) {
    while (ms) {
        const unsigned step = std::min(ms, 10u);
        simulatedMs += step;
        lv_tick_inc(step);
        tick();
        lv_timer_handler();
        ms -= step;
#ifdef ARDUINO
        if (simulatedMs % 100 == 0) delay(1);
#endif
    }
    tick();  // Apply the last input event before reading labels.
}

void resetScenario() {
    down = false;
    point = {};
    simulatedMs = 0;
    env = {};
    saved = {};
    beeps = 0;
    Ports ports{
        []() -> uint64_t { return simulatedMs; },
        [](const Preferences& p) { saved = p; },
        [](unsigned, unsigned) { ++beeps; },
        []() { return env; },
        []() { env.network = "待配网"; },
        []() { env.weatherStatus = WeatherStatus::Loading; },
        [](int) -> uint32_t { return 0; },
        [](int, uint32_t) {}
    };
    mount(ports, saved, true);
    advance(60);  // Let LVGL sample the released pointer and lay out the home screen.
}

void setupUI() {
    lv_init();
    static lv_disp_draw_buf_t buffer;
    lv_disp_draw_buf_init(&buffer, pixels, nullptr, width * 24);
    static lv_disp_drv_t display;
    lv_disp_drv_init(&display);
    display.hor_res = width;
    display.ver_res = height;
    display.draw_buf = &buffer;
    display.flush_cb = [](lv_disp_drv_t* d, const lv_area_t*, lv_color_t*) { lv_disp_flush_ready(d); };
    lv_disp_drv_register(&display);
    static lv_indev_drv_t input;
    lv_indev_drv_init(&input);
    input.type = LV_INDEV_TYPE_POINTER;
    input.read_cb = [](lv_indev_drv_t*, lv_indev_data_t* data) {
        data->point = point;
        data->state = down ? LV_INDEV_STATE_PRESSED : LV_INDEV_STATE_RELEASED;
    };
    lv_indev_drv_register(&input);
    resetScenario();
}

// Observe the actual LVGL object tree rather than predicting the next state.
void collectLabels(lv_obj_t* obj, std::string& out) {
    if (lv_obj_has_flag(obj, LV_OBJ_FLAG_HIDDEN)) return;
    if (lv_obj_check_type(obj, &lv_label_class)) {
        out += "|";
        out += lv_label_get_text(obj);
    }
    for (unsigned i = 0; i < lv_obj_get_child_cnt(obj); ++i)
        collectLabels(lv_obj_get_child(obj, i), out);
}

std::string snapshot() {
    std::string out = "OK logic ms=" + std::to_string(simulatedMs) +
                      " completed=" + std::to_string(saved.completed) +
                      " beeps=" + std::to_string(beeps) + " ";
    collectLabels(lv_scr_act(), out);
    std::replace(out.begin(), out.end(), '\n', ' ');
    return out;
}

bool number(const std::string& word, int low, int high, int& result, int base = 10) {
    char* end = nullptr;
    const long n = std::strtol(word.c_str(), &end, base);
    if (end == word.c_str() || *end || n < low || n > high) return false;
    result = static_cast<int>(n);
    return true;
}

bool coordinate(const Words& words, size_t i, lv_point_t& pos) {
    int x, y;
    if (!number(words[i], 0, width - 1, x) || !number(words[i + 1], 0, height - 1, y)) return false;
    pos = {static_cast<lv_coord_t>(x), static_cast<lv_coord_t>(y)};
    return true;
}

std::string probe(const std::string& address) {
    int addr;
    if (!number(address, 0x08, 0x77, addr, 16)) return "ERR address 0x08..0x77";
#ifdef ARDUINO
    static bool started = false;
    if (!started) {
        started = Wire.begin(11, 12, 100000);
        if (!started) return "ERR i2c init";
        Wire.setTimeOut(20);
    }
    Wire.beginTransmission(static_cast<uint8_t>(addr));
    const unsigned result = Wire.endTransmission(); // Address only, no register payload.
    if (result) return "ERR i2c " + address + " Wire=" + std::to_string(result);
    return "OK i2c " + address + " ACK";
#else
    return "ERR probe requires ESP32";
#endif
}

std::string execute(const std::string& line) {
    Words words;
    size_t start = line.find_first_not_of(" \t");
    while (start != std::string::npos) {
        const auto end = line.find_first_of(" \t", start);
        words.push_back(line.substr(start, end - start));
        start = line.find_first_not_of(" \t", end);
    }
    if (words.empty()) return "ERR empty command";
    const auto& cmd = words.front();
    const auto count = words.size();
    if (cmd == "hello" && count == 1) return "CATMATE LOGIC 1";
    int value;
    if (cmd == "reset" && count == 1) {
        resetScenario();
    } else if (cmd == "status" && count == 1) {
        return snapshot();
    } else if (cmd == "wait" && count == 2 && number(words[1], 0, 15000, value)) {
        advance(value);
    } else if ((cmd == "tap" && count == 3) || (cmd == "swipe" && count == 5)) {
        lv_point_t first{}, last{};
        if (!coordinate(words, 1, first) || (count == 5 && !coordinate(words, 3, last)))
            return "ERR coordinate";
        point = first;
        down = true;
        advance(60);
        if (count == 5) {
            point = last;
            advance(60);
        }
        down = false;
        advance(60);
    } else if (cmd == "wifi" && count == 2 && (words[1] == "on" || words[1] == "off")) {
        env.network = words[1] == "on" ? "已连接" : "离线";
    } else if (cmd == "sync" && count == 1) {
        env.clockSynced = true;
        env.date = "2026-12-12";
        env.clock = "10:00";
    } else if (cmd == "weather" && count == 3 && (words[1] == "rain" || words[1] == "sunny")
               && number(words[2], -60, 60, value)) {
        const bool rain = words[1] == "rain";
        env.sky = rain ? Sky::Rain : Sky::Sunny;
        weather = (rain ? "小雨 " : "晴 ") + std::to_string(value) + "°";
        env.weather = weather.c_str();
        env.weatherStatus = WeatherStatus::Sample;
    } else if (cmd == "weather" && count == 2 && words[1] == "error") {
        env.sky = Sky::Unknown;
        env.weather = "暂无天气";
        env.weatherStatus = WeatherStatus::Error;
    } else if (cmd == "battery" && count == 2 && number(words[1], 0, 100, value)) {
        battery = "电量 " + std::to_string(value) + "%";
        env.battery = battery.c_str();
    } else if (cmd == "probe" && count == 2) {
        return probe(words[1]);
    } else {
        return "ERR command or arguments";
    }
    tick();
    return snapshot();
}

void acceptByte(int c) {
    static std::string line;
    static bool invalid = false;
    if (c == '\r' || c == '\n') {
        if (!invalid && line.empty()) return;
        const auto answer = invalid ? std::string("ERR invalid line") : execute(line);
        line.clear();
        invalid = false;
#ifdef ARDUINO
        Serial.println(answer.c_str());
#else
        std::puts(answer.c_str());
        std::fflush(stdout);
#endif
    } else if (line.size() >= 80 || (c < 32 && c != '\t') || c > 126) {
        invalid = true;
    } else {
        line += static_cast<char>(c);
    }
}
} // namespace

#ifdef ARDUINO
void setup() {
    Serial.begin(115200);
    setupUI();
}
void loop() {
    while (Serial.available()) acceptByte(Serial.read());
    delay(1);
}
#else
int main() {
    setupUI();
    int c;
    while ((c = std::getchar()) != EOF) acceptByte(c);
}
#endif
