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


// Fracture's input action maps: the bindings' trigger flags
// (m_isNewOnOnly +132, m_isNewOffOnly +133, m_isOnOnly +134, m_isOffOnly +135)
// all load as false on our runtime, so every bound action goes to its handler
// every frame: Start/Stop pairs (sprint, fire, aim/zoom...) both run each frame.
// sub_827677C8 is the map's per-frame lookup (r3 = the map, bindings vector at
// +32..+36, 168 bytes each, action name std::string at +36).
#if GAME_FR
#include <mutex>
#include <set>
#include <string>

static std::string GuestString(uint32_t s)   // MSVC std::string: buffer/pointer +4, size +20, capacity +24
{
    uint32_t size = fr::Ld32(s + 20), cap = fr::Ld32(s + 24);
    if (size > 256)
        return {};
    uint32_t p = cap >= 16 ? fr::Ld32(s + 4) : s + 4;
    std::string out(size, '\0');
    for (uint32_t i = 0; i < size; i++)
        out[i] = char(fr::Ld8(p + i));
    return out;
}

extern "C" void __imp__sub_827677C8(PPCContext& ctx, uint8_t* base);
PPC_FUNC(sub_827677C8)
{
    static const bool logNames = std::getenv("FR_LOG_BINDINGS") != nullptr;
    if (logNames)
    {
        static std::mutex lock;
        static std::set<std::string> seen;
        uint32_t map = ctx.r3.u32, b = fr::Ld32(map + 32), e = fr::Ld32(map + 36);
        if (b && e > b && (e - b) % 168 == 0 && (e - b) / 168 < 512)
            for (uint32_t x = b; x < e; x += 168)
            {
                std::string key = GuestString(x + 8) + " | " + GuestString(x + 36);
                std::lock_guard l(lock);
                if (seen.insert(key).second)
                    fr::Log("Binding: %s | map %s | flags %02X%02X%02X%02X", key.c_str(), GuestString(map + 4).c_str(),
                            fr::Ld8(x + 132), fr::Ld8(x + 133), fr::Ld8(x + 134), fr::Ld8(x + 135));
            }
    }
    // Give bindings whose flags all loaded false the trigger their action names
    // mean: Start.../one-shot actions on press, Stop... on release, the scoreboard
    // while held; the movement and look axes stay unflagged (they read the value
    // each frame). FR_KEEP_BINDING_FLAGS=1 leaves them as loaded.
    static const bool keep = std::getenv("FR_KEEP_BINDING_FLAGS") != nullptr;
    if (!keep)
    {
        uint32_t map = ctx.r3.u32, b = fr::Ld32(map + 32), e = fr::Ld32(map + 36);
        if (b && e > b && (e - b) % 168 == 0 && (e - b) / 168 < 512)
            for (uint32_t x = b; x < e; x += 168)
            {
                if (fr::Ld32(x + 132) != 0)
                    continue;   // set already (by us, or by the data)
                std::string a = GuestString(x + 36);
                auto starts = [&](const char* p) { return a.rfind(p, 0) == 0; };
                int flag = -1;
                // Crouch: the game tells hold from toggle mode itself, from the
                // button's raw state (on while held, off on release) - left as it
                // is, like the sticks. FR_CROUCH_FLAG=132/133/134 to try another.
                static const int crouchFlag = [] {
                    const char* v = std::getenv("FR_CROUCH_FLAG");
                    return v ? std::atoi(v) : -1;
                }();
                if (a == "Crouch")
                    flag = crouchFlag;
                // useButton (X): "Hold X to carry ..." needs the button's raw
                // state too (on press only, the hold bar dropped at once).
                else if (a == "useButton")
                    continue;
                else if (starts("Stop") || a == "InputStopUsing")
                    flag = 133;   // m_isNewOffOnly: on release
                else if (a == "ShowScoreboard")
                    flag = 134;   // m_isOnOnly: while held
                else if (starts("Start"))
                {
                    // Start* (fire, aim, sprint, grenade, use): every frame while
                    // the button is held, so holding works; Stop* ends it on
                    // release. FR_START_FLAG=132 (press only) / 0 (raw) to compare.
                    static const int startFlag = [] {
                        const char* v = std::getenv("FR_START_FLAG");
                        return v ? std::atoi(v) : 134;
                    }();
                    flag = startFlag;
                }
                else if (starts("Switch") || starts("Cycle") || starts("Show") || a == "Jump" ||
                         a == "Melee" || a == "Stomp")
                    flag = 132;   // m_isNewOnOnly: on press
                if (flag < 132 || flag > 135)
                    continue;
                fr::St8(x + flag, 1);
                static int logged = 0;
                if (logged++ < 64)
                    fr::Log("Binding %s: %s", a.c_str(),
                            flag == 132 ? "on press" : flag == 133 ? "on release" : flag == 134 ? "while held" : "while released");
            }
    }
    __imp__sub_827677C8(ctx, base);
}
#endif

// ---- Screen fade diagnostics (FR_TRACE_FADE=1, on for now) ----
// After death the game respawns the player but its screen fade stays black.
// The "Screen fade" component (constructor sub_8235C010): fadeColor +196,
// fadeDuration +212, elapsed +216, fadeOut +220, bUseGameTime +221. Start:
// sub_8235BF58 (this = the component). Per-frame update: sub_8235C0F0, on the
// component's second base (this = component + 68: duration +144, elapsed +148,
// alpha out +140, fadeOut +152, bUseGameTime +153). Logged: every start, and
// each fading component's progress about once a second, with the game's two
// frame clocks (0x8353E410 game time, 0x8353E420 real time).
#if GAME_FR
#include <chrono>
#include <cstdio>
#include <map>
namespace
{
    float LdF(uint32_t a)
    {
        uint32_t v = fr::Ld32(a);
        float f;
        std::memcpy(&f, &v, 4);
        return f;
    }
    double LdD(uint32_t a)
    {
        uint64_t v = (uint64_t(fr::Ld32(a)) << 32) | fr::Ld32(a + 4);
        double d;
        std::memcpy(&d, &v, 8);
        return d;
    }
    bool TraceFade()
    {
        static const bool on = [] {
            const char* v = std::getenv("FR_TRACE_FADE");
            return v && std::atoi(v) != 0;
        }();
        return on;
    }
    double Now()
    {
        using namespace std::chrono;
        return duration<double>(steady_clock::now().time_since_epoch()).count();
    }
    std::mutex s_fadeLock;
    std::map<uint32_t, double> s_fadeLogged;   // component -> last progress log
}

extern "C" void __imp__sub_8235BF58(PPCContext& ctx, uint8_t* base);
PPC_FUNC(sub_8235BF58)
{
    uint32_t c = ctx.r3.u32;
    if (TraceFade() && c)
    {
        // The guest call chain: back chain at 0(sp), each caller's LR saved at
        // -8 of the frame above it.
        char chain[256] = {};
        {
            size_t n = 0;
            uint32_t sp = ctx.r1.u32;
            for (int i = 0; i < 12 && sp && n + 10 < sizeof(chain); i++)
            {
                uint32_t up = fr::Ld32(sp);
                if (up <= sp || up - sp > 0x10000)
                    break;
                uint32_t lr = fr::Ld32(up - 8);
                if (lr < 0x82000000 || lr >= 0x84000000)
                    break;
                n += std::snprintf(chain + n, sizeof(chain) - n, " %08X", lr);
                sp = up;
            }
        }
        fr::Log("Fade: start chain:%s", chain);
        fr::Log("Fade: start %08X - %s, duration %.2f s, %s time, colour %.2f %.2f %.2f %.2f, from lr %08X", c,
                fr::Ld8(c + 220) ? "fade OUT (to colour)" : "fade IN (from colour)", LdF(c + 212),
                fr::Ld8(c + 221) ? "game" : "real", LdF(c + 196), LdF(c + 200), LdF(c + 204), LdF(c + 208),
                uint32_t(ctx.lr));
        std::lock_guard lock(s_fadeLock);
        s_fadeLogged[c] = 0;
    }
    __imp__sub_8235BF58(ctx, base);
}

extern "C" void __imp__sub_8235C0F0(PPCContext& ctx, uint8_t* base);
PPC_FUNC(sub_8235C0F0)
{
    uint32_t s = ctx.r3.u32;
    // After death the game fades out (0.67 s), respawns the player, and never
    // starts the fade-in, so the screen stays black over a running game (fade
    // logs, 2026-12-04). A fade-out that has sat finished for this long is
    // turned into a fade-in from the same colour. FR_FADE_LIFT_SECONDS
    // (default 2; 0 = off).
    static const float lift = [] {
        const char* v = std::getenv("FR_FADE_LIFT_SECONDS");
        return v ? float(std::atof(v)) : 2.0f;
    }();
    if (s && lift > 0 && fr::Ld8(s + 152))
    {
        float elapsed = LdF(s + 148), duration = LdF(s + 144);
        if (elapsed > duration + lift)
        {
            fr::St8(s + 152, 0);   // fade in
            uint32_t zero = 0;
            std::memcpy(fr::HostPtr(s + 148), &zero, 4);   // elapsed = 0
            fr::Log("Fade: fade-out %08X had been black for %.1f s - fading back in (the game didn't)", s - 68,
                    elapsed - duration);
        }
    }
    __imp__sub_8235C0F0(ctx, base);
    if (!TraceFade() || !s)
        return;
    uint32_t c = s - 68;
    double now = Now();
    {
        std::lock_guard lock(s_fadeLock);
        double& last = s_fadeLogged[c];
        if (now - last < 1.0)
            return;
        last = now;
    }
    fr::Log("Fade: %08X %s elapsed %.2f / %.2f s, alpha %.2f, %s time (clocks: game dt %.4f, real dt %.4f)", c,
            fr::Ld8(s + 152) ? "out" : "in", LdF(s + 148), LdF(s + 144), LdF(s + 140), fr::Ld8(s + 153) ? "game" : "real",
            LdD(0x8353E410), LdD(0x8353E420));
}
#endif


// ---- Who freed it? (the crash after the tutorial) ----
// The heap detector logged no overlap, so the turret's memory was not handed
// out twice while live: the turret was freed BEFORE the AI code deletes it
// (use after free / double delete), and its page went to another heap. Every
// operator delete (sub_82A6D2E0, pointer r3) is remembered with its guest call
// chain; when the garbage turret is deleted, whoever freed it first is logged.
#if GAME_FR
#include <array>
namespace
{
    struct FreeRec { uint32_t ptr; double t; uint32_t chain[8]; };
    std::mutex s_freeLock;
    std::array<FreeRec, 1 << 16> s_frees{};
    size_t FreeSlot(uint32_t p) { return (p >> 3) * 2654435761u >> 16 & 0xFFFF; }
    void GuestChain(PPCContext& ctx, uint32_t* out, int n)
    {
        out[0] = uint32_t(ctx.lr);
        uint32_t sp = ctx.r1.u32;
        for (int i = 1; i < n && sp; i++)
        {
            uint32_t up = fr::Ld32(sp);
            if (up <= sp || up - sp > 0x10000)
                break;
            uint32_t lr = fr::Ld32(up - 8);
            if (lr < 0x82000000 || lr >= 0x84000000)
                break;
            out[i] = lr;
            sp = up;
        }
    }
    void LogFreeOf(uint32_t obj, const char* what)
    {
        std::lock_guard lock(s_freeLock);
        bool any = false;
        for (uint32_t p : { obj, obj - 8, obj + 8 })
        {
            const FreeRec& r = s_frees[FreeSlot(p)];
            if (r.ptr != p)
                continue;
            any = true;
            fr::Log("%s %08X: operator delete(%08X) %.2f s ago, chain %08X %08X %08X %08X %08X %08X %08X %08X", what,
                    obj, p, Now() - r.t, r.chain[0], r.chain[1], r.chain[2], r.chain[3], r.chain[4], r.chain[5],
                    r.chain[6], r.chain[7]);
        }
        if (!any)
            fr::Log("%s %08X: no earlier operator delete of it recorded", what, obj);
    }
}

extern "C" void __imp__sub_82A6D2E0(PPCContext& ctx, uint8_t* base);
PPC_FUNC(sub_82A6D2E0)
{
    if (uint32_t p = ctx.r3.u32)
    {
        FreeRec r{ p, Now(), {} };
        GuestChain(ctx, r.chain, 8);
        std::lock_guard lock(s_freeLock);
        s_frees[FreeSlot(p)] = r;
    }
    __imp__sub_82A6D2E0(ctx, base);
}
#endif

// ---- Crash at the end of the tutorial ----
// A turret's destructor (sub_82B3DC68, "PacTurret#97") passes its field +212 to
// sub_82219C68, the refcounted-buffer release (count at +0, decrement, free at
// zero). There that field holds 0x73003F10 - the same value every run, in the
// system heap's range but above anything ever allocated there - so the read
// faults (fracture.log, 2026-12-04, twice). A real buffer can't be there: such a
// pointer is skipped (one buffer's count left as it was) instead of crashing.
#if GAME_FR
#include "memory.h"
extern "C" void __imp__sub_82219C68(PPCContext& ctx, uint8_t* base);
PPC_FUNC(sub_82219C68)
{
    uint32_t p = ctx.r3.u32;
    // Off unless FR_TURRET_WORKAROUND=1: the real cause (occlusion results written
    // over game memory) is fixed in the renderer; this only hid it.
    static const bool on = [] { const char* v = std::getenv("FR_TURRET_WORKAROUND"); return v && *v == '1'; }();
    if (on && p >= 0x70000000u && p < 0x7F000000u && p >= fr::g_mem.system.High())
    {
        static std::atomic<int> s_logged{ 0 };
        if (s_logged.fetch_add(1) < 8)
            fr::Log("Release of a buffer at 0x%08X skipped: nothing was ever allocated there (from lr 0x%08X)", p,
                    uint32_t(ctx.lr));
        ctx.r3.u64 = 1;   // "still referenced"
        return;
    }
    __imp__sub_82219C68(ctx, base);
}
#endif

// The same turret's other fields are junk too (the next one read: 0x01000000,
// fracture.log 23:28): the whole object is garbage by the time the AI code
// deletes it (sub_8306A0CC -> deleting destructor sub_82B3DE10). Such an
// object - its +212 buffer pointer in the system heap's range above anything
// ever allocated - isn't destroyed or freed at all (it's left as it is).
#if GAME_FR
extern "C" void __imp__sub_82B3DE10(PPCContext& ctx, uint8_t* base);
PPC_FUNC(sub_82B3DE10)
{
    uint32_t obj = ctx.r3.u32;
    uint32_t buffer = obj ? fr::Ld32(obj + 212) : 0;
    static const bool on = [] { const char* v = std::getenv("FR_TURRET_WORKAROUND"); return v && *v == '1'; }();
    if (buffer >= 0x70000000u && !on)
    {
        fr::Log("Turret object at 0x%08X is garbage (field +212 = 0x%08X) - memory was overwritten before this", obj, buffer);
        uint32_t chain[8] = {};
        GuestChain(ctx, chain, 8);
        fr::Log("Turret object at 0x%08X deleted now from chain %08X %08X %08X %08X %08X %08X %08X %08X", obj, chain[0],
                chain[1], chain[2], chain[3], chain[4], chain[5], chain[6], chain[7]);
        LogFreeOf(obj, "Turret object at");
    }
    if (on && buffer >= 0x70000000u && buffer < 0x7F000000u && buffer >= fr::g_mem.system.High())
    {
        static std::atomic<int> s_logged{ 0 };
        if (s_logged.fetch_add(1) < 8)
            fr::Log("Turret object at 0x%08X not destroyed: it's garbage (field +212 = 0x%08X, from lr 0x%08X)", obj,
                    buffer, uint32_t(ctx.lr));
        return;   // r3 (the object) unchanged, as the destructor returns it
    }
    __imp__sub_82B3DE10(ctx, base);
}
#endif

// ---- Heap overlap detector (the crash after the tutorial) ----
// The turret object's last field gets a small-block header of ANOTHER heap
// (tag 's', heap 0x3F; the turret is in heap 0x3B): two heaps hand out
// overlapping memory. Every pool block given out (sub_82A6B0D8: pool r3, size
// r4 -> block r3) and returned (sub_82A6B200: pool, block, size) is tracked;
// a block handed out over one still in use is logged with both owners.
// FR_HEAP_CHECK=0 turns it off.
#if GAME_FR
#include <map>
#include <thread>
namespace
{
    struct LiveBlock { uint32_t end, pool, lr; double t; uint32_t thread; };
    std::mutex s_heapLock;
    std::map<uint32_t, LiveBlock> s_live;
    std::atomic<int> s_overlaps{ 0 };
    bool HeapCheck()
    {
        static const bool on = [] { const char* v = std::getenv("FR_HEAP_CHECK"); return !v || *v != '0'; }();
        return on;
    }
    // FR_HEAP_GUARD=0: report double frees / pages released in use, but let them happen.
    bool HeapGuard()
    {
        static const bool on = [] { const char* v = std::getenv("FR_HEAP_GUARD"); return !v || *v != '0'; }();
        return on && HeapCheck();
    }
    uint32_t ThreadTag() { return uint32_t(std::hash<std::thread::id>{}(std::this_thread::get_id()) & 0xFFFF); }
}

extern "C" void __imp__sub_82A6B0D8(PPCContext& ctx, uint8_t* base);
PPC_FUNC(sub_82A6B0D8)
{
    uint32_t pool = ctx.r3.u32, size = ctx.r4.u32, lr = uint32_t(ctx.lr);
    __imp__sub_82A6B0D8(ctx, base);
    uint32_t block = ctx.r3.u32;
    if (!HeapCheck() || !block || !size)
        return;
    double now = Now();
    std::lock_guard lock(s_heapLock);
    auto next = s_live.lower_bound(block);
    auto report = [&](uint32_t start, const LiveBlock& b) {
        if (s_overlaps.fetch_add(1) < 24)
            fr::Log("HEAP OVERLAP: block %08X-%08X (pool %08X, lr %08X, thread %04X) given out over live block "
                    "%08X-%08X (pool %08X, lr %08X, thread %04X, %.2f s earlier)",
                    block, block + size, pool, lr, ThreadTag(), start, b.end, b.pool, b.lr, b.thread, now - b.t);
    };
    if (next != s_live.end() && next->first < block + size)
        report(next->first, next->second);
    if (next != s_live.begin())
    {
        auto prev = std::prev(next);
        if (prev->second.end > block)
            report(prev->first, prev->second);
    }
    s_live[block] = { block + size, pool, lr, now, ThreadTag() };
}

extern "C" void __imp__sub_82A6B200(PPCContext& ctx, uint8_t* base);
PPC_FUNC(sub_82A6B200)
{
    bool wasLive = true;
    if (HeapCheck() && ctx.r4.u32)
    {
        std::lock_guard lock(s_heapLock);
        wasLive = s_live.erase(ctx.r4.u32) != 0;
    }
    if (uint32_t p = ctx.r4.u32)
    {
        FreeRec r{ p, Now(), {} };
        GuestChain(ctx, r.chain, 8);
        if (!wasLive)
        {
            // Freed twice (or never handed out by this pool): the second free
            // makes the page look emptier than it is, so it's given back - and
            // to another heap - while a block in it is still in use.
            static std::atomic<int> s_n{ 0 };
            if (s_n.fetch_add(1) < 24)
            {
                fr::Log("HEAP DOUBLE FREE: block %08X (pool %08X, size %u) is not in use - %s; chain %08X %08X %08X %08X "
                        "%08X %08X %08X %08X", p, ctx.r3.u32, ctx.r5.u32, HeapGuard() ? "free skipped" : "freed anyway",
                        r.chain[0], r.chain[1], r.chain[2], r.chain[3], r.chain[4], r.chain[5], r.chain[6], r.chain[7]);
                LogFreeOf(p, "  previous free of block");
            }
        }
        std::lock_guard lock(s_freeLock);
        s_frees[FreeSlot(p)] = r;
    }
    if (!wasLive && HeapGuard())
        return;
    __imp__sub_82A6B200(ctx, base);
}
#endif

// A pool page given back (sub_82A6ADE0: pool r3, 64 KB page r4): its blocks go too.
#if GAME_FR
extern "C" void __imp__sub_82A6ADE0(PPCContext& ctx, uint8_t* base);
PPC_FUNC(sub_82A6ADE0)
{
    if (HeapCheck() && ctx.r4.u32)
    {
        uint32_t page = ctx.r4.u32 & 0xFFFF0000u;
        std::lock_guard lock(s_heapLock);
        auto first = s_live.lower_bound(page), last = s_live.lower_bound(page + 0x10000);
        if (first != last)
        {
            // A page given back with blocks in it still in use: they'd end up
            // under another heap's blocks (the crash after the tutorial).
            static std::atomic<int> s_n{ 0 };
            if (s_n.fetch_add(1) < 24)
                fr::Log("HEAP PAGE RELEASED WHILE IN USE: page %08X (pool %08X) still has block %08X (lr %08X, %.2f s old)%s",
                        page, ctx.r3.u32, first->first, first->second.lr, Now() - first->second.t,
                        HeapGuard() ? " - kept" : "");
            if (HeapGuard())
                return;
        }
        s_live.erase(first, last);
    }
    __imp__sub_82A6ADE0(ctx, base);
}
#endif

// ---- Reticle diagnostics ----
// ModelReticleComponent (type 0x83600A78): sub_82F309C8 activates it - finds
// the reticle model's materials by name (names at +132, found materials at
// +144..+148) and subscribes sub_82F30880, which recolours them by what's
// under the reticle (enemy +64, ally +80, neutral +96, nothing +112; RGBA
// floats). Logs whether the materials are found and the colours (alpha 0 =
// invisible), and how often the recolour runs.
#if GAME_FR
extern "C" void __imp__sub_82F309C8(PPCContext& ctx, uint8_t* base);
PPC_FUNC(sub_82F309C8)
{
    uint32_t c = ctx.r3.u32;
    __imp__sub_82F309C8(ctx, base);
    static std::atomic<int> s_n{ 0 };
    if (c && s_n.fetch_add(1) < 64)
    {
        uint32_t names = (fr::Ld32(c + 136) - fr::Ld32(c + 132)) / 28;
        uint32_t found = (fr::Ld32(c + 148) - fr::Ld32(c + 144)) / 4;
        fr::Log("Reticle: component %08X activated - %u material names, %u materials found on the model "
                "(enemy %.2f %.2f %.2f a%.2f, ally a%.2f, neutral a%.2f, nothing %.2f %.2f %.2f a%.2f)",
                c, names, found, LdF(c + 64), LdF(c + 68), LdF(c + 72), LdF(c + 76), LdF(c + 92), LdF(c + 108),
                LdF(c + 112), LdF(c + 116), LdF(c + 120), LdF(c + 124));
    }
}

extern "C" void __imp__sub_82F30880(PPCContext& ctx, uint8_t* base);
PPC_FUNC(sub_82F30880)
{
    uint32_t c = ctx.r3.u32, arg = ctx.r4.u32;
    static std::atomic<int> s_n{ 0 };
    static std::atomic<uint32_t> s_lastArg{ 0 };
    if (s_lastArg.exchange(arg) != arg && s_n.fetch_add(1) < 200)
        fr::Log("Reticle: recolour component %08X (target %08X, %u materials)", c, arg,
                (fr::Ld32(c + 148) - fr::Ld32(c + 144)) / 4);
    __imp__sub_82F30880(ctx, base);
}
#endif

// ---- Who writes the turret's +212? ----
// The constructor (sub_82B3D9B8) sets +212 to 0; at the crash it holds a heap
// block header (0x73000A10) though no pool hands out memory over it. Every
// turret's +212 is write-watched from construction: each write is logged with
// the writer's guest call stack. FR_WATCH_TURRETS=0 turns it off.
#if GAME_FR
#include "watch.h"
extern "C" void __imp__sub_82B3D9B8(PPCContext& ctx, uint8_t* base);
PPC_FUNC(sub_82B3D9B8)
{
    uint32_t obj = ctx.r3.u32;
    __imp__sub_82B3D9B8(ctx, base);
    static const bool on = [] { const char* v = std::getenv("FR_WATCH_TURRETS"); return !v || *v != '0'; }();
    static std::atomic<int> s_n{ 0 };
    if (on && obj && s_n.fetch_add(1) < 96)
        fr::watch::Start(obj + 212, 4);
}
#endif
