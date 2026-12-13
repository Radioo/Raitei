#include "game.h"

#include "sdvx/ess_hooks.h"

#if defined(_M_X64)
#include "ccj/ccj_hooks.h"
#include "iidx/iidx_hooks.h"
#endif

#include <array>

namespace raitei {

namespace {

constexpr std::array games{
#if defined(_M_X64)
    Game{"SOUND VOLTEX", L"ess.dll", &install_nabla_hooks},
    Game{"beatmania IIDX", L"bm2dx.dll", &install_iidx_hooks},
    Game{"CHASE CHASE JOKERS", L"kamunity.dll", &install_ccj_hooks, L"game/chaseproject.exe"},
#elif defined(_M_IX86)
    Game{"SOUND VOLTEX BOOTH", L"ess.dll", &install_booth_hooks},
#endif
};

}

std::span<const Game> supported_games() {
    return games;
}

}
