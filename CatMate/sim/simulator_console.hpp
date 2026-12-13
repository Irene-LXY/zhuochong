#pragma once
#include <atomic>
#include <cstdio>
#include <iostream>
#include <string>
#include <thread>
#include "ui.hpp"

namespace catmate::simulator {
// Only the simulator's UI thread writes the snapshot consumed by LVGL.
inline std::atomic<bool> wifiDonePending{false};

inline void readCommands(std::istream& input) {
    std::string line;
    while(std::getline(input,line)) {
        if(!line.empty() && line.back()=='\r') line.pop_back();
        if(line=="wifidone") wifiDonePending.store(true);
    }
}
inline void startConsole() {
    std::puts("CatMate simulator: type wifidone and press Enter to simulate Wi-Fi setup.");
    std::fflush(stdout);
    std::thread([]{readCommands(std::cin);}).detach();
}
inline bool takeWifiDone() {return wifiDonePending.exchange(false);}
}
