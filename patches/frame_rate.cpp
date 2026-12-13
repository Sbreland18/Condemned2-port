// Unlocked frame rate (docs/phase4-modernization.md, milestone 1): graphics.ini
// UnlockFrameRate / FrameRateLimit.
//
// Condemned 2 has no frame limiter of its own (no MaxFPS in autoexec.cfg, no Sleep loop): it
// runs at the display's 60 Hz because every Present asks D3D to flip at the next vblank, and
// the GPU waits for the flip before it starts the next frame. The flip queue is in the
// title's D3D library:
// - sub_8265EC70(r3 = frontbuffer address | interval << 8 | tear threshold), called through
//   the pointer at [device+10900]+16 from the command-processor interrupt of each swap
//   (interrupt callback sub_826650C8, source 1). It computes the target vblank as the last
//   target (+16556) plus the interval and queues the flip (+16572/+16576, write index +16704)
//   unless the target is this vblank (+16548), in which case it flips at once:
//       rlwinm r28,r30,24,28,31   ; interval = (r3 >> 8) & 15
//       clrlwi r26,r30,24         ; percent of the frame past which a late flip tears
//       rlwinm r27,r30,0,0,19     ; frontbuffer
//       lwz r7,16556(r31) / lwz r10,16548(r31) / add r11,r7,r28 / cmplw cr6,r11,r10 / bgt ...
// - The vblank handler sub_8265EB70 (interrupt source 0) counts vblanks and releases queued
//   flips whose target has come; a flip without a frontbuffer clears [device+10900]+4, the
//   word the GPU's WAIT_REG_MEM waits on before the next frame.
// With UnlockFrameRate = on the hook clears the interval, so every flip is immediate and the
// game runs as fast as it draws; FrameRateLimit then paces the flips on the host clock (the
// GPU thread waits, as it waited for the vblank). The host swap chain's VSync is separate.
//
// Focus loss (graphics.ini PauseOnFocusLoss / BackgroundFrameRate, docs/phase4-modernization.md
// milestone 7): this hook runs on the command-processor thread for every swap, so it is also
// where the game is held. Paused, the thread waits here until the window is back; the title's
// main thread then waits on the GPU as it does for a late vblank, the audio driver stops asking
// for frames (kernel_audio.cpp), and the millisecond tick the engine timer counts
// (KeTimeStampBundle+16, Kernel::GuestMilliseconds) stands still, so the paused time never
// reaches the game. Not paused, an unfocused window's flips are paced at BackgroundFrameRate.
//
// Game clock check: sub_822D12E8 returns an object's frame time (the engine timer of r3+4,
// slowed by the game's time scales). The player's look update asks it once a frame from
// sub_8230AC70 (`bl 0x822d12e8` at 0x8230B070, return address 0x8230B074). Every 10 s of play
// the hook logs that clock against the host clock (game seconds per real second, frames, the
// shortest and longest frame), so a run at 60 fps and one uncapped can be compared.

#include "game_pause.h"
#include "log.h"
#include "port_config.h"

#include <ppc_recomp_shared.h>

#include <algorithm>
#include <atomic>
#include <chrono>
#include <thread>

extern "C" void __imp__sub_8265EC70(PPCContext& ctx, uint8_t* base);
extern "C" void __imp__sub_822D12E8(PPCContext& ctx, uint8_t* base);

namespace
{
    using Clock = std::chrono::steady_clock;

    // Sleep most of the remaining time, then spin the last part (Windows sleeps in ~1 ms steps).
    void WaitUntil(Clock::time_point deadline)
    {
        for (;;)
        {
            const auto now = Clock::now();
            if (now >= deadline)
                return;
            const auto left = deadline - now;
            if (left > std::chrono::microseconds(2000))
                std::this_thread::sleep_for(left - std::chrono::microseconds(1500));
            else
                std::this_thread::yield();
        }
    }
}

PPC_FUNC(sub_8265EC70)
{
    const Port::Config& config = Port::Config::Get();
    const uint32_t interval = (ctx.r3.u32 >> 8) & 15;
    static std::atomic<uint32_t> logged_interval{0xFFFFFFFF};
    if (logged_interval.exchange(interval) != interval)
        LOG_PATCH(INFO, "Frame rate: the game asks for presentation interval %u%s", interval,
                  config.unlock_fps ? " (unlocked: flipped at once)" : "");
    if (Kernel::GamePaused())
    {
        static std::atomic<uint32_t> holds{0};
        const auto held = Clock::now();
        Kernel::WaitWhileGamePaused();
        if (holds++ < 8)
            LOG_PATCH(INFO, "Focus pause: frames held %.1f s", std::chrono::duration<double>(Clock::now() - held).count());
    }
    if (config.unlock_fps)
        ctx.r3.u64 = ctx.r3.u32 & ~0xF00u;
    float limit = config.unlock_fps ? config.fps_limit : 0.0f;
    const bool background = !Port::WindowFocused() && config.background_fps > 0.0f;
    if (background)
        limit = limit > 0.0f ? std::min(limit, config.background_fps) : config.background_fps;
    static std::atomic<bool> was_background{false};
    if (was_background.exchange(background) != background)
        LOG_PATCH(INFO, "Frame rate: %s", background ? "window unfocused, capped at BackgroundFrameRate" : "window focused, background cap off");
    if (limit > 0.0f)
    {
        static Clock::time_point next{};
        const auto period = std::chrono::duration_cast<Clock::duration>(std::chrono::duration<double>(1.0 / limit));
        const auto now = Clock::now();
        if (next.time_since_epoch().count() == 0 || now - next > period)
            next = now; // first frame, or a stall (loading): no catching up
        WaitUntil(next);
        next += period;
    }
    __imp__sub_8265EC70(ctx, base);
}

// Frame time (see the header): the player's look update's frame time against the host clock.
PPC_FUNC(sub_822D12E8)
{
    const uint32_t return_address = uint32_t(ctx.lr);
    __imp__sub_822D12E8(ctx, base);
    if (return_address != 0x8230B074)
        return;
    static Clock::time_point start{};
    static double game_seconds = 0, shortest = 1e9, longest = 0;
    static uint32_t frames = 0;
    const double dt = ctx.f1.f64;
    const auto now = Clock::now();
    if (frames == 0)
        start = now;
    frames++;
    game_seconds += dt;
    shortest = std::min(shortest, dt);
    longest = std::max(longest, dt);
    const double real_seconds = std::chrono::duration<double>(now - start).count();
    if (real_seconds >= 10.0)
    {
        LOG_PATCH(INFO, "Frame rate: game clock %.3f s in %.3f s (x%.4f), %u frames (%.1f fps), frame time %.2f-%.2f ms",
                  game_seconds, real_seconds, game_seconds / real_seconds, frames, frames / real_seconds, shortest * 1000.0,
                  longest * 1000.0);
        frames = 0;
        game_seconds = 0;
        shortest = 1e9;
        longest = 0;
    }
}
