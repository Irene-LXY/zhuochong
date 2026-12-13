#include "../src/pomodoro.hpp"
#include <cassert>
#include <cstdio>
using namespace catmate;
int main() {
    Pomodoro p(true);
    uint64_t t=UINT64_C(4294967290);
    p.toggle(t); p.toggle(t+1200);
    assert(p.remaining(t+7000)==8800 && p.paused);
    p.toggle(t+7000); t+=15800;
    assert(p.update(t) && !p.update(t) && p.prefs.completed==1);
    assert(p.phase==Phase::ShortBreak);
    p.skip(t); p.skip(t); assert(p.prefs.completed==1 && p.phase==Phase::ShortBreak);
    for(int i=2;i<=4;i++) {
        p.skip(t);t+=10000;assert(p.update(t));
        assert(p.prefs.completed==static_cast<unsigned>(i));
    }
    assert(p.phase==Phase::LongBreak);
    t+=8000;assert(!p.update(t) && p.phase==Phase::Focus && p.inCycle==0);
    p.reset();assert(p.phase==Phase::Idle && p.prefs.completed==4);
    Pomodoro normal;normal.toggle(200);normal.prefs.work=1;
    assert(normal.remaining(200)==1500000);
    normal.reset();normal.toggle(500);assert(normal.remaining(500)==60000);
    puts("PASS: pause/resume, skip, reset, four rounds, long break, 64-bit time and settings");
}
