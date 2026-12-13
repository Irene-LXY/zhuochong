#pragma once
#include "network_flow.h"

namespace CatMateBoard {
bool begin();
// Runs on the same Arduino task as the Wi-Fi state machine. True requests reconfiguration.
bool poll(NetworkFlow::State state);
}
