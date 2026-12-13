#pragma once
#include <ArduinoJson.h>
#include <cmath>
#include <cstdio>
#include <cstring>
#include "ui.hpp"

namespace Weather {
// Plain queue payload. Pointers in Environment always point into UI-owned storage.
struct Observation {
    catmate::Sky sky = catmate::Sky::Unknown;
    char summary[32]{}, detail[64]{};
};

inline bool parse(const char* body, Observation& out) {
    StaticJsonDocument<1024> doc;
    if (!body || deserializeJson(doc, body)) return false;
    JsonObjectConst current = doc["current"].as<JsonObjectConst>();
    if (!current["temperature_2m"].is<float>() || !current["weather_code"].is<int>()) return false;
    const float temp = current["temperature_2m"];
    const int code = current["weather_code"];
    const char* stamp = current["time"];
    if (!std::isfinite(temp) || temp < -80 || temp > 65 || !stamp || strlen(stamp) != 16 ||
        stamp[4]!='-' || stamp[7]!='-' || stamp[10]!='T' || stamp[13]!=':') return false;
    using catmate::Sky;
    const char* text;
    switch (code) {
        case 0: case 1: out.sky=Sky::Sunny; text="晴"; break;
        case 2: case 3: out.sky=Sky::Cloudy; text="多云"; break;
        case 45: case 48: out.sky=Sky::Fog; text="雾"; break;
        case 71: case 73: case 75: case 77: case 85: case 86:
            out.sky=Sky::Snow; text="雪"; break;
        case 95: case 96: case 99: out.sky=Sky::Storm; text="雷雨"; break;
        case 51: case 53: case 55: case 56: case 57: case 61: case 63: case 65:
        case 66: case 67: case 80: case 81: case 82:
            out.sky=Sky::Rain; text="雨"; break;
        default: return false;
    }
    snprintf(out.summary, sizeof(out.summary), "%s %ld°", text, std::lround(temp));
    snprintf(out.detail, sizeof(out.detail), "武汉 · Open-Meteo %.5s %.5s", stamp+5, stamp+11);
    return true;
}

bool request();
bool receive(Observation& out);
}
