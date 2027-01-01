// Every timer on the hub window. They number themselves here: two with the same number once sent each other's ticks the wrong way.
#pragma once
#include <windows.h>

enum HubTimer : UINT_PTR { kPriorityTimer = 1, kSavingTimer, kPilotTimer, kPulse, kPulseSoon, kLive, kSqueezeTimer, kUpdateTimer, kStateTimer };   // kLive: five readings a second while somebody looks at them. kSqueezeTimer: the user's own. kPulse: every ten seconds
