#pragma once
#include "Arduino.h"
#include <map>
#include <deque>
#include <algorithm>
class TwoWire {
public:
    std::map<uint8_t,std::vector<uint8_t>> devices;
    std::vector<uint8_t> tx;
    std::deque<uint8_t> rx;
    uint8_t address=0, reg=0;
    int nack=0, shortRead=-1, ackAfter=0, probes=0;
    uint16_t timeout=0;
    bool stop=true;
    bool begin(int,int,int){return true;}
    void setTimeOut(uint16_t ms){timeout=ms;}
    void beginTransmission(uint8_t a){address=a;tx.clear();}
    size_t write(uint8_t b){tx.push_back(b);return 1;}
    uint8_t endTransmission(bool s=true){
        stop=s;++probes;
        if(nack || probes<=ackAfter || !devices.count(address))return 2;
        if(!tx.empty())reg=tx[0];
        for(size_t i=1;i<tx.size();++i)devices[address][uint8_t(reg+i-1)]=tx[i];
        return 0;
    }
    size_t requestFrom(uint8_t a,size_t n){
        rx.clear();if(!devices.count(a))return 0;
        size_t count=shortRead<0?n:std::min(n,size_t(shortRead));
        for(size_t i=0;i<count;++i)rx.push_back(devices[a][uint8_t(reg+i)]);
        return count;
    }
    int available(){return int(rx.size());}
    int read(){if(rx.empty())return -1;int b=rx.front();rx.pop_front();return b;}
    void add(uint8_t a){devices[a]=std::vector<uint8_t>(256,0);}
};
inline TwoWire Wire;
