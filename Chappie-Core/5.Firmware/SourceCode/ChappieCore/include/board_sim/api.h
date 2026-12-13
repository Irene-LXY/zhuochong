#pragma once
#include <stdint.h>
namespace BoardSim {
struct PowerResult { bool ok=false; uint8_t voltageReg=0,enableReg=0; int writes=0; };
struct TouchResult { bool ready=false,pressed=false,valid=false; int x=-1,y=-1; uint32_t waited=0; };
struct DisplayResult { bool initialized=false,full=false; uint32_t capacity=0,requestedBytes=0; int frees=0,pixels=0,acks=0; bool paused=false; };
struct PwmResult { bool order=false; int backlightChannel=7,buzzerChannel=0,duty=0,buzzerDuty=0; };
// Faults: 0 normal, 1 absent/NACK, 2 short read, 3 write/readback mismatch.
PowerResult power(int fault);
TouchResult touch(int x,int y,bool pressed,int fault);
// Display modes: 0 full fake PSRAM, 1 missing, 2 second allocation fails.
DisplayResult display(int mode);
PwmResult pwm(int brightness,bool beep);
}
