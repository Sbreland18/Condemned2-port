// Direct (1:1) mouse aim: the mouse turns the player's view by a fixed angle per count, with no
// dead zone and no acceleration.
//
// How Condemned 2 turns the view (found from the right stick's reads at run time, then read in
// the disassembly):
//
// * sub_82310158 (player update) asks sub_8230F048 for this frame's look delta and, unless
//   sub_82305CD8 says the view is locked, hands it to the camera (sub_8233E9A8 -> sub_8233E6B0,
//   which turns the orientation quaternion at camera +312 and applies the pitch limits):
//       0x82310168  addi r3,r1,88 ; mr r4,r29 ; bl 0x8230f048    delta = {pitch, yaw}
//       0x82310178  bl 0x82305cd8 ; clrlwi ; cmplwi ; bne         view locked: skip the turn
//       0x8231019C  lwz r3,208(r29) ; ... ; bl 0x8233e9a8          turn the camera
// * sub_8230F048 adds three sources, then scales the sum by the game's own state (zoom, injury
//   and the like: cvars at 0x82935C40/58, 0x82935AB8, 0x82935B38 and sub_82304248/82306BF0/
//   82309418) and zeroes an axis the game locks (player +3296..+3299):
//       0x8230F060  addi r3,r1,80 ; mr r30,r4 ; bl 0x82307620   PC mouse path (commands 12, 11)
//       0x8230F070  addi r3,r1,88 ; bl 0x8230ac70                gamepad right stick (23, 22)
//       0x8230F07C  addi r3,r1,96 ; bl 0x8230aa40                other turns (player flags +316)
//       0x8230F084  lfs f13,88(r1) ; lfs f0,80(r1) ; fadds f0,f13,f0 ; ...   sum into {+0, +4}
// * sub_8230AC70 (right stick): command values from the bind manager (sub_8234C4E0, which
//   asks CLTInput vtable +84 = sub_821B6310), a response curve (pow, sub_82561880), the turn
//   rates and the frame time (sub_822D12E8), then aim assist; output {+0 pitch, +4 yaw}, an
//   angle for this frame:
//       0x8230AC88  li r4,23 ; mr r31,r3 ; lwz r3,260(r30) ; bl 0x8234c4e0   yaw axis
//       0x8230AC98  li r4,22 ; lwz r3,260(r30) ; fmr f29,f1 ; bl 0x8234c4e0   pitch axis
//   (a scripted right-stick push read 0.99996 through the first call, lr 0x8230AC98).
//   The engine's PC mouse path (sub_82307620) reads commands 12 and 11 (Yaw and Pitch in the
//   first Condemned) only when the player's bytes +371 and +552 are clear; in Rock Bottom it
//   never read them (run-time probe of sub_821B6310), and nothing binds them on the console.
//
// The hook adds the mouse motion since the previous frame to the right stick's output, after its
// dead zone, curve, frame-time scaling and aim assist, so each count turns the view by a fixed
// angle. The rest of sub_8230F048 still applies: the game's own slowdowns (zoom, injury) and
// axis locks, and the camera's pitch limits and view locks (cutscenes, sync actions) act on the
// mouse as on the stick. Motion made while the look update is not running (menus, pause,
// loading, cutscenes) is dropped instead of being applied when it resumes. While the view is
// locked (sub_82305CD8, the test sub_82310158 makes) or the look update has stopped, the host
// input sends the mouse to the right stick instead (Kernel::DirectLookLive), so prompts that
// read the stick (knobs, the TV antenna) still follow the mouse. MouseAim = stick or
// a run without an input provider changes nothing.

#include "input_provider.h"
#include "log.h"

#include <ppc_recomp_shared.h>

#include <bit>
#include <chrono>

extern "C" void __imp__sub_8230AC70(PPCContext& ctx, uint8_t* base);
extern "C" void __imp__sub_82305CD8(PPCContext& ctx, uint8_t* base);

namespace
{
    constexpr double kRadiansPerDegree = 3.14159265358979323846 / 180.0;
    // Longer than this between look updates: the game was not turning the view (menus, pause,
    // loading), so the motion gathered meanwhile is dropped.
    constexpr double kStaleSeconds = 0.25;

    std::chrono::steady_clock::time_point g_last_update;
    bool g_logged = false;

    void AddFloat(uint8_t* base, uint32_t address, double add)
    {
        float value = std::bit_cast<float>(PPC_LOAD_U32(address));
        value = float(value + add);
        PPC_STORE_U32(address, std::bit_cast<uint32_t>(value));
    }
}

// Right-stick look: r3 = output {pitch, yaw} (floats), r4 = player.
PPC_FUNC(sub_8230AC70)
{
    const uint32_t out = ctx.r3.u32, player = ctx.r4.u32;
    __imp__sub_8230AC70(ctx, base);

    // Is the view locked this frame (the test sub_82310158 makes after this look update)? A
    // read-only check: flags at player +252 -> +49, sub_823BEC90, the camera mode (+208 -> +604)
    // and the player's sync action (sub_822E27D0). While locked, a prompt may read the right
    // stick (knobs, antennas), so the host input sends the mouse to the stick instead.
    PPCContext check = ctx;
    check.r3.u64 = player;
    __imp__sub_82305CD8(check, base);
    const bool camera_free = (check.r3.u32 & 0xFF) == 0;
    Kernel::NoteDirectLook(camera_free);

    float yaw_degrees = 0, pitch_degrees = 0;
    if (!Kernel::TakeLookDelta(yaw_degrees, pitch_degrees))
        return;
    const auto now = std::chrono::steady_clock::now();
    const bool stale = std::chrono::duration<double>(now - g_last_update).count() > kStaleSeconds;
    g_last_update = now;
    if (stale || (yaw_degrees == 0 && pitch_degrees == 0))
        return;
    if (!g_logged)
    {
        g_logged = true;
        LOG_PATCH(INFO, "Mouse aim: first direct turn (yaw %.3f, pitch %.3f degrees) through sub_8230AC70", yaw_degrees,
                  pitch_degrees);
    }
    AddFloat(base, out + 0, pitch_degrees * kRadiansPerDegree);
    AddFloat(base, out + 4, yaw_degrees * kRadiansPerDegree);
}
