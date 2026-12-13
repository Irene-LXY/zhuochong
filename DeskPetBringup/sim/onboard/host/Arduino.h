#pragma once
#include <stdint.h>
#include <stddef.h>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <cmath>
#include <string>
#include <iostream>
using std::isfinite;
#define strtok_r strtok_s
inline uint32_t hostNow=0;
inline uint32_t millis(){return hostNow;}
class String {
    std::string value;
public:
    String()=default;String(const char* v):value(v?v:""){}String(std::string v):value(v){}
    size_t length()const{return value.size();}const char* c_str()const{return value.c_str();}
    bool startsWith(const char* s)const{return value.rfind(s,0)==0;}String substring(size_t p)const{return String(value.substr(p));}
    void toCharArray(char* out,size_t n)const{if(n){std::strncpy(out,value.c_str(),n-1);out[n-1]=0;}}
    bool operator==(const char* s)const{return value==s;}bool operator!=(const char* s)const{return value!=s;}
};
struct HostSerial {
    void print(int value,int base){if(base==16)std::cout<<std::hex<<value<<std::dec;else std::cout<<value;}
    void println(int v,int b){print(v,b);std::cout<<"\n";}
    void print(const char* s){std::cout<<s;}void println(const char* s){std::cout<<s<<"\n";}void println(){std::cout<<"\n";}
    template<class... T>void printf(const char* format,T... args){char out[1024];snprintf(out,sizeof(out),format,args...);std::cout<<out;}
    size_t write(uint8_t c){std::cout<<char(c);return 1;}size_t write(const uint8_t* p,size_t n){std::cout.write((const char*)p,n);return n;}
};
inline HostSerial Serial;
