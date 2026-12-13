#pragma once
#include <stdint.h>
#include <stddef.h>
#include <stdlib.h>
#define HEX 16
#ifndef OUTPUT
#define OUTPUT 1
#endif
#ifndef SPI3_HOST
#define SPI3_HOST 3
#endif
#ifndef SPI_DMA_CH_AUTO
#define SPI_DMA_CH_AUTO 0
#endif
#define TFT_BLACK 0
namespace SimMock {
inline uint32_t now=0,requestedBytes=0;
inline bool psram=true;
inline int allocations=0,failAllocation=0,frees=0;
alignas(16) inline uint8_t tokens[2][16]{};
inline bool live[2]{};
struct PwmCall { int op,channel,value; }; // 0 setup, 1 duty, 2 attach
inline PwmCall calls[16]{};
inline int callCount=0;
inline void record(int op,int channel,int value){if(callCount<16)calls[callCount++]={op,channel,value};}
inline void reset(){now=0;requestedBytes=0;psram=true;allocations=0;failAllocation=0;frees=0;live[0]=live[1]=false;callCount=0;}
inline void advance(uint32_t ms){now+=ms;}
// Tokens are opaque mock handles. They NEVER hold actual full-screen pixels.
inline void* allocate(size_t n){requestedBytes+=n;++allocations;if(!psram || allocations==failAllocation || allocations>2)return nullptr;live[allocations-1]=true;return tokens[allocations-1];}
inline void release(void* p){for(int i=0;i<2;++i)if(p==tokens[i] && live[i]){live[i]=false;++frees;}}
inline double setup(uint8_t c,double freq,uint8_t bits){record(0,c,int(freq));return freq;}
inline void attach(uint8_t pin,uint8_t c){record(2,c,pin);}
inline void duty(uint8_t c,uint32_t value){record(1,c,int(value));}
inline void noopPin(int,int){}
}
#if defined(DESKPET_SIM_NATIVE) && !defined(DESKPET_SIM_CLI_HOST)
struct SimSerial { template<class... T>void printf(const char*,T...){} template<class... T>void println(T...){} template<class... T>void print(T...){} };
inline SimSerial Serial;
#endif
#define millis() (SimMock::now)
#define delay(ms) SimMock::advance(ms)
#define psramFound() (SimMock::psram)
#define ps_malloc(n) SimMock::allocate(n)
#define free(p) SimMock::release(p)
#define ledcSetup(c,f,b) SimMock::setup(c,f,b)
#define ledcWrite(c,d) SimMock::duty(c,d)
#define ledcAttachPin(p,c) SimMock::attach(p,c)
#define pinMode(p,m) SimMock::noopPin(p,m)
#define digitalWrite(p,v) SimMock::noopPin(p,v)
