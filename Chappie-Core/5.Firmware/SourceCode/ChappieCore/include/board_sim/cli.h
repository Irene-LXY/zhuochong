#pragma once
#include <Arduino.h>
void boardSimBegin();
void boardSimTick(uint32_t now);
bool boardSimCommand(const String& command);
