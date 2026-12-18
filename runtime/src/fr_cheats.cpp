// Fracture: the game's own cheats (god_mode, infinite_ammo, extra_damage,
// special_skin; launcher Cheats, F1 > Cheats).
//
// Fracture's CheatMgr keeps one byte per cheat at +32 (kCheatInvulnerable 0,
// kCheatInfiniteAmmo 1, kCheatExtraDamage 2, kCheatSpecialSkin 3, the order
// sub_82DBB358 registers them in), and the game asks it through a virtual
// IsCheatOn(cheat) (sub_82DBAB18, vtable 0x835D5EFC). A cheat ticked here
// answers "on" there, without entering its code first; the rest still come
// from the game's own byte.
#include "game.h"

#if GAME_FR
#include "log.h"
#include "options.h"

#include <atomic>
#include <cstdint>

#include <ppc_context.h>

extern "C" void __imp__sub_82DBAB18(PPCContext& ctx, uint8_t* base);

namespace
{
    bool Forced(uint32_t cheat)
    {
        switch (cheat)
        {
        case 0: return fr::options::GodMode();
        case 1: return fr::options::InfiniteAmmo();
        case 2: return fr::options::ExtraDamage();
        case 3: return fr::options::SpecialSkin();
        default: return false;
        }
    }
    std::atomic<uint32_t> s_logged{ 0 };
}

// CheatMgr::IsCheatOn(this, cheat): this+32+cheat != 0.
PPC_FUNC(sub_82DBAB18)
{
    uint32_t cheat = ctx.r4.u32;
    if (Forced(cheat))
    {
        if (cheat < 4 && !(s_logged.fetch_or(1u << cheat) & (1u << cheat)))
            fr::Log("Cheats: cheat %u on (the game asked, ticked in the launcher / F1)", cheat);
        ctx.r3.u64 = 1;
        return;
    }
    __imp__sub_82DBAB18(ctx, base);
}
#endif
