#include <Arduino.h>
#include "board_sim/cli.h"
int main(){boardSimBegin();std::string line;while(std::getline(std::cin,line)){if(line.rfind("@tick ",0)==0){hostNow+=uint32_t(strtoul(line.c_str()+6,nullptr,10));boardSimTick(hostNow);}else boardSimCommand(String(line));std::cout.flush();}return 0;}
