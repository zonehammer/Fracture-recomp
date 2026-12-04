// Fracture: the pause menu that opened by itself as a new game's intro began and
// stayed over the first level.
//
// PauseMenuComponent::ShowPauseMenu (sub_82E33E78) is an input action's handler:
// it posts PauseMenuMessage(show), which pauses the game (PauseGameMessage,
// ImposePauseMenuShowing). On our runtime the action table fires it once, by
// itself, when the intro movie of a new game starts (found headless: no button,
// no notification, controller connected; with XN_SYS_UI, startup notifications,
// sign-in state, the other controller ports and video mode each ruled out), and
// then every frame of play: the game's action map ("Default") hands every bound
// action to its handler each frame, and other handlers act on the action's value
// while this one doesn't. (The bindings' m_isNewOnOnly-style trigger flags all
// load as false here.) So the handler runs only on the frame the pause action
// goes from up to down - the game's own binding (Start, or its keyboard key).
// FR_ALLOW_AUTO_PAUSE=1 lets every call through (diagnostics).
#include "game.h"

#if GAME_FR
#include <ppc_context.h>

#include <atomic>
#include <cstdint>
#include <cstdlib>
#include <cstring>

#include "kernel/kernel.h"
#include "log.h"
#include "os.h"

// Arguments: r3 = the component, r4 = weak_ptr<IActionData> (px, pn). px + 12
// holds the action data object + 8; that object keeps the action's value at
// +12 and the previous frame's at +16 (1.0 / 0.0 for a button).
static bool PauseActionNewlyPressed(PPCContext& ctx)
{
    uint32_t wp = ctx.r4.u32;
    if (!wp)
        return false;
    uint32_t px = fr::Ld32(wp);
    if (!px)
        return false;
    uint32_t inner = fr::Ld32(px + 12);
    if (!inner)
        return false;
    uint32_t data = inner - 8;
    auto f = [](uint32_t a) { uint32_t v = fr::Ld32(a); float x; std::memcpy(&x, &v, 4); return x; };
    return f(data + 12) >= 0.5f && f(data + 16) < 0.5f;
}

extern "C" void __imp__sub_82E33E78(PPCContext& ctx, uint8_t* base);
PPC_FUNC(sub_82E33E78)
{
    static const bool allowAll = std::getenv("FR_ALLOW_AUTO_PAUSE") != nullptr;
    if (allowAll || PauseActionNewlyPressed(ctx))
    {
        static int opened = 0;
        if (opened++ < 100)
            fr::Log("Pause menu: opened (%s)", allowAll ? "FR_ALLOW_AUTO_PAUSE" : "pause pressed");
        __imp__sub_82E33E78(ctx, base);
        return;
    }
    // Called every frame in play with the button up: ignored. Counted, so the
    // log shows play running (calls) or paused (none).
    static uint64_t windowStart = 0, calls = 0;
    static int reports = 0;
    uint64_t now = fr::os::MonotonicNs();
    if (!windowStart)
        windowStart = now;
    calls++;
    if (now - windowStart >= 10000000000ull)
    {
        if (reports++ < 60)
            fr::Log("Pause menu: %llu calls without a press in the last 10 s, ignored", (unsigned long long)calls);
        calls = 0;
        windowStart = now;
    }
}
#endif

