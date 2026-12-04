// Field of view (fov option, horizontal degrees at 16:9; the game's own is 90).
//
// sub_82C7E590 is the game's "set camera": it copies the view (r4) and projection
// (r5) matrices into the camera/render state and derives the inverse and
// view-projection from them (found with Ctrl+F7, projscan.txt). When the FOV
// isn't the default, it gets a copy of the projection with the x and y scale
// multiplied by tan(45 deg) / tan(fov / 2), so everything derived from it (culling
// included) agrees. Scaling keeps the game's own changes (zoom while aiming)
// relative to the new FOV. Only wide perspective projections are touched: the
// square 90-degree ones are shadow and reflection cameras.
//
// Widescreen (Hor+): on a screen wider than 16:9 the frame is shown stretched, so
// the x scale is also divided by how much wider it is - the vertical view stays
// and the sides open up.
#include "game.h"
#include "gpu/renderer.h"
#include "options.h"
#include "photo.h"
#include "ppc_context.h"

#include <cmath>
#include <cstring>

namespace
{
    float LoadF(uint8_t* base, uint32_t a)
    {
        uint32_t u = PPC_LOAD_U32(a);
        float f;
        std::memcpy(&f, &u, 4);
        return f;
    }

    void StoreF(uint8_t* base, uint32_t a, float f)
    {
        uint32_t u;
        std::memcpy(&u, &f, 4);
        PPC_STORE_U32(a, u);
    }

    bool WidePerspective(uint8_t* base, uint32_t m)
    {
        static constexpr int kZero[] = { 1, 2, 3, 4, 6, 7, 12, 13, 15 };
        for (int z : kZero)
            if (LoadF(base, m + z * 4) != 0.0f)
                return false;
        float x = LoadF(base, m), y = LoadF(base, m + 20);
        float w1 = LoadF(base, m + 44), w2 = LoadF(base, m + 56);
        return x > 0.0f && y > 0.0f && y / x > 1.2f && (std::fabs(w1) == 1.0f || std::fabs(w2) == 1.0f);
    }
}

#if GAME_WET
extern "C" void __imp__sub_82C7E590(PPCContext& ctx, uint8_t* base);
PPC_FUNC(sub_82C7E590)
{
    bool photo = fr::photo::Active();
    double fov = photo ? fr::photo::Fov() : fr::options::Fov();
    float wide = fr::renderer::DisplayAspect() / (16.0f / 9.0f);
    uint32_t proj = ctx.r5.u32;
    if ((fov == 90 && wide < 1.001f && !photo) || !proj || !WidePerspective(base, proj))
    {
        __imp__sub_82C7E590(ctx, base);
        return;
    }
    // Photo mode: the free camera's view instead of the game's (photo.cpp).
    uint32_t viewCopy = (ctx.r1.u32 - 1536) & ~15u;
    if (photo && ctx.r4.u32 && fr::photo::OverrideView(base, ctx.r4.u32, proj, viewCopy))
        ctx.r4.u64 = viewCopy;
    // The matrices are only read by the copy at the start, so scratch copies well
    // below the stack pointer are safe.
    uint32_t copy = (ctx.r1.u32 - 1024) & ~15u;
    for (uint32_t i = 0; i < 64; i += 4)
        PPC_STORE_U32(copy + i, PPC_LOAD_U32(proj + i));
    float scale = float(1.0 / std::tan(fov * 3.14159265358979 / 360.0));
    StoreF(base, copy, LoadF(base, copy) * scale / wide);
    StoreF(base, copy + 20, LoadF(base, copy + 20) * scale);
    ctx.r5.u64 = copy;
    __imp__sub_82C7E590(ctx, base);
}
#endif

#if GAME_FR
// Fracture: sub_82ADD6A0 builds the game camera's projection (r3 the camera:
// near plane +120, FOV +128 through tan(), aspect +132; r4 the matrix), found
// with Ctrl+F7 (projscan.txt: the 52.5-degree camera's matrices come from it).
// The x and y scales it writes are multiplied by tan(52.5 / 2) / tan(fov / 2),
// so the game's own zoom (aiming) stays relative to the chosen FOV. Only the
// 16:9 game camera is touched, not square shadow / cube-map cameras.
extern "C" void __imp__sub_82ADD6A0(PPCContext& ctx, uint8_t* base);
PPC_FUNC(sub_82ADD6A0)
{
    uint32_t out = ctx.r4.u32;
    __imp__sub_82ADD6A0(ctx, base);
    int fov = fr::options::CameraFov();
    if (fov == 52 || !out)
        return;
    float x = LoadF(base, out), y = LoadF(base, out + 20);
    if (!(x > 0.0f && y > 0.0f) || y / x < 1.2f || y / x > 2.6f)
        return;
    constexpr double kDegToHalfRad = 3.14159265358979 / 360.0;
    float scale = float(std::tan(52.5 * kDegToHalfRad) / std::tan(fov * kDegToHalfRad));
    StoreF(base, out, x * scale);
    StoreF(base, out + 20, y * scale);
}
#endif
