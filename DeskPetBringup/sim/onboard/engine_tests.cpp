#include <iostream>
#include <functional>
#include "board_sim/api.h"
#include "board_sim/models.h"
using namespace BoardSim;
int main(){int passed=0,failed=0;auto check=[&](const char* n,bool ok){std::cout<<(ok?"PASS ":"FAIL ")<<n<<"\n";if(ok)++passed;else ++failed;};
auto r=power(0);check("PMU preserves adjacent register fields",r.ok&&r.voltageReg==0xC5&&r.enableReg==0x85&&r.writes==2);
for(int f=1;f<=3;++f){r=power(f);check("PMU rejects injected failure",!r.ok);check("PMU stops further writes",r.writes==(f==3?1:0));}
auto t=touch(120,200,true,0);check("Touch valid",t.ready&&t.valid&&t.x==120&&t.y==200);
t=touch(239,279,true,0);check("Touch bottom-right",t.valid&&t.x==239&&t.y==279);
t=touch(240,10,true,0);check("Touch x outside",!t.valid);
t=touch(10,280,true,0);check("Touch y outside",!t.valid);
t=touch(10,10,false,0);check("Touch released",!t.pressed&&!t.valid);
t=touch(10,10,true,1);check("Touch missing virtual timeout",!t.ready&&t.waited==3000);
t=touch(10,10,true,2);check("Touch short read",!t.valid);
for(int m=0;m<3;++m){auto d=display(m);check("Display buffer branch",d.initialized&&d.full==(m==0)&&d.capacity==uint32_t(240*(m==0?280:24)));check("Display flush and pause",d.pixels==12&&d.acks==2&&d.paused);check("Display failed allocation released",m!=2||d.frees==1);}
for(int i=0;i<100;++i){auto d=display(i%3);if(!d.initialized){check("Repeated displays",false);break;}}check("Repeated displays complete",display(0).full);
auto p=pwm(50,true);check("PWM setup order",p.order);check("PWM separate timer pairs",p.buzzerChannel/2!=p.backlightChannel/2);check("PWM percent conversion",p.duty==127&&p.buzzerDuty==128);
Clock c;check("Clock initial waiting",!c.valid);check("Clock invalid leap day rejected",!c.set(2026,2,29,0,0,0,0));check("Clock invalid month rejected",!c.set(2026,13,1,0,0,0,0));
c.set(2028,2,28,23,59,59,0);c.advance(1);check("Clock leap rollover",c.day==29&&c.month==2&&c.hour==0);
c.set(2026,12,31,23,59,59,0);c.advance(1);check("Clock year rollover",c.year==2027&&c.month==1&&c.day==1);
c.set(2026,12,13,12,0,0,0xFFFFFF00u);c.tick(0x2E8);check("Clock millis wrap",c.second==1);
c.tick(0x4DC);check("Clock fractional ms",c.second==1&&c.remainder==500);c.tick(0x6D0);check("Clock accumulates fractional ms",c.second==2&&c.remainder==0);
Pomodoro po;check("Pomo invalid duration",!po.start(0,0));po.start(5,0);po.tick(1000);check("Pomo elapsed time",po.remaining==4000);po.pause(1000);po.tick(5000);check("Pomo pause",po.remaining==4000&&po.state==Pomodoro::Paused);po.resume(6000);check("Pomo resume completion",po.tick(10000)&&po.state==Pomodoro::Done);check("Pomo completion only once",!po.tick(11000));po.start(1,0xFFFFFF00u);check("Pomo millis wrap",po.tick(0x2E8));po.reset();check("Pomo reset",po.state==Pomodoro::Idle&&po.remaining==0);
std::cout<<"RESULT "<<passed<<" passed, "<<failed<<" failed; same isolated driver adapter as board_sim\n";return failed?1:0;}
