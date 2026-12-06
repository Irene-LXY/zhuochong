#pragma once
#include <stdint.h>
#include <stddef.h>
#include <stdlib.h>
#include <stdexcept>
#include <vector>
#include <string>
#define HEX 16
#define OUTPUT 1
#define SPI3_HOST 3
#define SPI_DMA_CH_AUTO 0
#define TFT_BLACK 0
namespace Mock {
inline uint32_t now=0, delayBudget=10000;
inline bool psram=true;
inline int allocations=0, failAllocation=0, frees=0;
struct PwmCall {std::string op; int first; int second;};
inline std::vector<PwmCall> pwm;
inline std::vector<void*> allocated;
}
inline uint32_t millis(){return Mock::now;}
inline void delay(uint32_t ms){Mock::now+=ms;if(ms>Mock::delayBudget)throw std::runtime_error("unbounded delay");Mock::delayBudget-=ms;}
struct MockSerial {
    template<class... Args> void printf(const char*,Args...){}
    template<class... Args> void print(Args...){}
    template<class... Args> void println(Args...){}
};
inline MockSerial Serial;
inline bool psramFound(){return Mock::psram;}
inline void* ps_malloc(size_t n){++Mock::allocations;if(!Mock::psram || Mock::allocations==Mock::failAllocation)return nullptr;void* p=malloc(n);Mock::allocated.push_back(p);return p;}
inline void tracked_free(void* p){if(p){for(void*& allocated:Mock::allocated)if(allocated==p){++Mock::frees;allocated=nullptr;break;}free(p);}}
struct MockESP {unsigned getFreePsram(){return 2000000;}};
inline MockESP ESP;
inline void pinMode(int,int){}
inline void digitalWrite(int,int){}
inline double ledcSetup(uint8_t c,double freq,uint8_t bits){Mock::pwm.push_back({"setup",c,bits});return freq;}
inline void ledcAttachPin(uint8_t p,uint8_t c){Mock::pwm.push_back({"attach",p,c});}
inline void ledcWrite(uint8_t c,uint32_t duty){Mock::pwm.push_back({"duty",c,int(duty)});}
#define free(ptr) tracked_free(ptr)
