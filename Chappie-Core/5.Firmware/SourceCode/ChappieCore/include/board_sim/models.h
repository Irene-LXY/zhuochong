#pragma once
#include <stdint.h>
namespace BoardSim {
inline bool leap(int y){return y%4==0 && (y%100!=0 || y%400==0);}
inline int monthDays(int y,int m){static const int d[]={31,28,31,30,31,30,31,31,30,31,30,31};return m<1||m>12?0:d[m-1]+(m==2 && leap(y));}
struct Clock {
    bool valid=false;int year=0,month=0,day=0,hour=0,minute=0,second=0;uint32_t last=0,remainder=0;
    bool set(int y,int m,int d,int h,int n,int s,uint32_t now){
        if(y<2000 || y>2099 || m<1 || m>12 || d<1 || d>monthDays(y,m) || h<0 || h>23 || n<0 || n>59 || s<0 || s>59)return false;
        year=y;month=m;day=d;hour=h;minute=n;second=s;last=now;remainder=0;valid=true;return true;
    }
    bool advance(uint32_t seconds){
        if(!valid)return false;
        uint32_t total=uint32_t(hour)*3600+minute*60+second+seconds;
        uint32_t days=total/86400;total%=86400;hour=total/3600;minute=total/60%60;second=total%60;
        while(days--){if(++day>monthDays(year,month)){day=1;if(++month>12){month=1;++year;}}}
        return true;
    }
    void tick(uint32_t now){if(!valid)return;uint32_t delta=now-last;last=now;uint64_t all=uint64_t(remainder)+delta;remainder=all%1000;advance(uint32_t(all/1000));}
    void reset(){*this=Clock{};}
};
struct Pomodoro {
    enum State {Idle,Running,Paused,Done};State state=Idle;uint32_t remaining=0,last=0;bool beep=false;
    bool start(int seconds,uint32_t now){if(seconds<1 || seconds>3600)return false;remaining=uint32_t(seconds)*1000;last=now;state=Running;beep=false;return true;}
    bool tick(uint32_t now){if(state!=Running)return false;uint32_t delta=now-last;last=now;if(delta>=remaining){remaining=0;state=Done;return true;}remaining-=delta;return false;}
    bool pause(uint32_t now){tick(now);if(state!=Running)return false;state=Paused;return true;}
    bool resume(uint32_t now){if(state!=Paused)return false;state=Running;last=now;return true;}
    void reset(){*this=Pomodoro{};}
    const char* name()const{switch(state){case Running:return "running";case Paused:return "paused";case Done:return "done";default:return "idle";}}
};
}
