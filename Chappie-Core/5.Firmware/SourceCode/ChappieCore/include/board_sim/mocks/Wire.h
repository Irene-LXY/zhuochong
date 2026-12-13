#pragma once
#ifdef DESKPET_SIM_DRIVER_TU
#include "Arduino.h"
class TwoWire {
public:
    uint8_t regs[256]{},address=0,reg=0,tx[8]{},rx[8]{};
    int txCount=0,rxCount=0,rxPos=0,nack=0,shortRead=-1,writes=0;
    bool present=false,ignoreWrites=false;
    void setTimeOut(uint16_t){}
    void beginTransmission(uint8_t a){address=a;txCount=0;}
    size_t write(uint8_t b){if(txCount<8)tx[txCount++]=b;return 1;}
    uint8_t endTransmission(bool=true){
        if(nack || !present)return 2;
        if(txCount)reg=tx[0];
        if(txCount>1){++writes;if(!ignoreWrites)for(int i=1;i<txCount;++i)regs[uint8_t(reg+i-1)]=tx[i];}
        return 0;
    }
    size_t requestFrom(uint8_t,size_t n){
        rxPos=0;rxCount=0;if(!present || nack)return 0;
        size_t count=shortRead<0?n:(n<size_t(shortRead)?n:size_t(shortRead));
        for(size_t i=0;i<count && i<8;++i)rx[rxCount++]=regs[uint8_t(reg+i)];
        return rxCount;
    }
    int available(){return rxCount-rxPos;}
    int read(){return available()?rx[rxPos++]:-1;}
};
inline TwoWire Wire;
#else
#include_next <Wire.h>
#endif
