#pragma once

#include "core/signaling.h"
#include "core/tunnel.h"

#include <windows.h>

namespace raitei {

#if defined(_M_X64)
bool install_nabla_hooks(HMODULE ess, Tunnel& tunnel, SignalingClient& signaling);
#elif defined(_M_IX86)
bool install_booth_hooks(HMODULE ess, Tunnel& tunnel, SignalingClient& signaling);
#endif

}
