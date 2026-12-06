#include "network_flow.h"
#include <iostream>
#include <sstream>
#include <string>
#include <cstdlib>

static int checks=0;
void check(bool ok,const char* name) {
    if(!ok){std::cerr<<"FAIL "<<name<<'\n';std::exit(1);}
    ++checks;std::cout<<"PASS "<<name<<'\n';
}
int tests() {
    using S=NetworkFlow::State;
    NetworkFlow f;
    check(f.begin(false,0)==NetworkFlow::StartAP && f.apActive,"first boot opens AP");
    check(f.submit(10),"candidate accepted");
    check(!f.submit(20),"duplicate connection rejected");
    check(f.tick(20009,false)==0 && f.state==S::ConnectingCandidate,"connection remains nonblocking before deadline");
    check(f.tick(20010,false)==NetworkFlow::CandidateFailed && !f.hasSaved && f.apActive,"timeout does not persist bad credentials and retains AP");
    f.begin(true,0);
    check(f.state==S::ConnectingSaved && !f.apActive,"saved config connects without AP");
    f.tick(1,true);
    check(f.state==S::Connected,"DHCP success establishes router connection");
    f.provision(2);f.submit(3);f.tick(20003,false);
    check(f.hasSaved && f.state==S::Provisioning,"reconfigure timeout preserves old config");
    f.submit(21000);
    check(f.tick(21001,true)==NetworkFlow::SaveCandidate && f.state==S::Saving,"save requested only after IP obtained");
    f.saved(false,21002);
    check(f.state==S::Provisioning && f.hasSaved && f.apActive,"NVS error does not claim success or delete old config");
    f.submit(22000);f.tick(22001,true);f.saved(true,22002);
    check(f.state==S::Connected && f.apActive,"successful save keeps AP for result delivery");
    check(f.tick(27001,true)==0 && f.apActive,"AP grace interval");
    check(f.tick(27002,true)==NetworkFlow::CloseAP && !f.apActive,"close AP after grace interval");
    f.tick(28000,false);
    check(f.state==S::Offline,"lost Wi-Fi enters offline");
    check(f.tick(32999,false)==0,"retry does not busy-loop");
    check(f.tick(33000,false)==NetworkFlow::ConnectSaved,"retry uses saved config");
    f.tick(53000,false);
    check(f.tick(62999,false)==0 && f.tick(63000,false)==NetworkFlow::ConnectSaved,"retry backoff doubles");
    f.tick(63001,true);
    check(f.state==S::Connected && f.retryDelay==5000,"recovery resets backoff");
    f.begin(false,0xfffffff0u);f.submit(0xfffffff0u);
    check(f.tick(uint32_t(0xfffffff0u+20000u),false)==NetworkFlow::CandidateFailed,"timeout handles millis wraparound");
    f.begin(true,0);f.tick(1,true);f.tick(9999,true);
    check(f.state==S::Connected,"weather failure is not a Wi-Fi failure (separate service)");
    uint32_t now=0; f.begin(true,now);
    for(int i=0;i<12;++i){now+=20000;f.tick(now,false);now+=f.retryDelay;f.tick(now,false);}
    check(f.retryDelay==60000,"retry backoff capped at 60 seconds");
    f.begin(false,0);f.submit(1);f.tick(2,true);f.saved(false,3);
    check(!f.hasSaved && f.apActive,"first save failure remains unconfigured");
    std::cout<<"RESULT "<<checks<<" checks passed; shared C++ logic, not chip emulation\n";
    return 0;
}
int main(int argc,char** argv) {
    if(argc>1 && std::string(argv[1])=="--test")return tests();
    NetworkFlow f;std::string line;
    while(std::getline(std::cin,line)) {
        std::istringstream in(line);std::string cmd;uint32_t now=0;int value=0;uint8_t action=0;bool accepted=true;
        in>>cmd>>now>>value;
        if(cmd=="boot") action=f.begin(value!=0,now);
        else if(cmd=="tick") action=f.tick(now,value!=0);
        else if(cmd=="submit") accepted=f.submit(now);
        else if(cmd=="save") f.saved(value!=0,now);
        else if(cmd=="provision") action=f.provision(now);
        std::cout<<"{\"state\":\""<<f.name()<<"\",\"ap\":"<<(f.apActive?"true":"false")
                 <<",\"saved\":"<<(f.hasSaved?"true":"false")<<",\"action\":"<<int(action)
                 <<",\"accepted\":"<<(accepted?"true":"false")<<"}"<<std::endl;
    }
}
