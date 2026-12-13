// Photo Mode's free camera (runtime/kernel/photo_mode.h; docs/phase5-rt.md "Photo Mode").
//
// Condemned 2 sets a camera with sub_8212BAB0(r4 camera, r5 eye + rotation, r6 tangents,
// r7, r8 viewport, r9 type, f1 near, f2 far), which copies its inputs into the camera and
// then builds its matrices in sub_8212B010(r3 camera):
//     8212BAC0  addi r10,r4,20 ... 8212BB10 stfs f12,24(r10)   camera+20: 7 floats from r5
//     8212BB28  stfs f12,48(r4) / 8212BB30 stfs f12,52(r4)     camera+48/52: tangents (r6)
//     8212BB34  lwz r10,0(r8) ... stw r10,12(r31)              camera+4..+16: viewport
//     8212BB60  stfs f0,64(r4)                                 camera+64: near plane
//     8212BB3C  addi r11,r4,32 ... 8212BBB4 stfs f0,12(r11)    camera+32: rotation, normalised
//     8212BBB8  bl 0x8212b010
// and sub_8212B010 builds, for type 0 (perspective: 8212B154 lfs f0,64(r31) / 8212B16C
// fdivs f0,f30,f0, i.e. 1 / tangent):
//     8212B224  addi r4,r31,20 / addi r3,r1,80 / addi r30,r31,72 / bl 0x8212bbd0
//               world to view (3 x 4) at +72 from the eye (+20) and rotation quaternion (+32)
//     8212B24C  addi r29,r31,120 ... memcpy     view to clip at +120
//     8212B270  addi r30,r31,184 ... memcpy     world to clip at +184
//     8212B294  addi r3,r31,248 ... memcpy      +248, then +312: further matrices
// The render context copies these (sub_82140D70: context+324 = camera+20 for 7 floats,
// context+456 = camera+120, context+520 = camera+184), which patches/scene_camera.cpp reads.
//
// The main view is a perspective camera as wide as the render target with its near plane
// beyond 1 (the first-person arms' camera has a near plane of 0.01). While Photo Mode is on,
// its eye, rotation and tangents are replaced for the build by the free camera's, then put
// back, so only the matrices (what the renderer uses) carry the free view. The arms' camera is
// turned away for its build while Photo Mode hides the weapon; the HUD (the draws after the
// scene's resolve that read no resolved texture, element_masks.h) is skipped on the GPU thread.
#include "photo_mode.h"
#include "log.h"
#include "port_config.h"

#include <ppc_recomp_shared.h>

#include <atomic>
#include <cmath>

extern "C" void __imp__sub_8212B010(PPCContext& ctx, uint8_t* base);

namespace
{
    constexpr uint32_t kType = 0, kLeft = 4, kRight = 12, kEye = 20, kRotation = 32;
    constexpr uint32_t kTanX = 48, kTanY = 52, kNear = 64, kWorldToClip = 184;

    float Load(uint8_t* base, uint32_t address)
    {
        PPCRegister r{};
        r.u32 = PPC_LOAD_U32(address);
        return r.f32;
    }
    void Store(uint8_t* base, uint32_t address, float value)
    {
        PPCRegister r{};
        r.f32 = value;
        PPC_STORE_U32(address, r.u32);
    }

    int g_checks = 0;
    float g_first_forward[3] = {};
    std::atomic<bool> g_logged{false};
}

PPC_FUNC(sub_8212B010)
{
    const uint32_t camera = ctx.r3.u32;
    if (!Port::Photo::Active() || camera == 0 || PPC_LOAD_U32(camera + kType) != 0)
    {
        __imp__sub_8212B010(ctx, base);
        return;
    }
    const int32_t width = int32_t(PPC_LOAD_U32(camera + kRight)) - int32_t(PPC_LOAD_U32(camera + kLeft));
    const bool full = width == int32_t(Port::Config::Get().render_width);
    const bool main = full && Load(base, camera + kNear) > 1.0f;
    if (full && !main && Port::Photo::HideWeapon())
    {
        // The first-person arms' camera (near plane 0.01): turned half a turn about its up axis
        // for the build (q * (0, 1, 0, 0)), so the arms in front of it fall behind its near
        // plane and are not drawn; put back after.
        float saved[4];
        for (int i = 0; i < 4; i++)
            saved[i] = Load(base, camera + kRotation + 4 * i);
        const float x = saved[0], y = saved[1], z = saved[2], w = saved[3];
        const float turned[4] = {-z, w, x, -y};
        for (int i = 0; i < 4; i++)
            Store(base, camera + kRotation + 4 * i, turned[i]);
        __imp__sub_8212B010(ctx, base);
        for (int i = 0; i < 4; i++)
            Store(base, camera + kRotation + 4 * i, saved[i]);
        static std::atomic<bool> s_arms_logged{false};
        if (!s_arms_logged.exchange(true))
            LOG_PATCH(INFO, "Photo Mode: first-person arms hidden (their camera %08X, near %.2f, turned away)", camera,
                      Load(base, camera + kNear));
        return;
    }
    float eye[3], q[4], saved_eye[3], saved_q[4];
    for (int i = 0; i < 3; i++)
        eye[i] = saved_eye[i] = Load(base, camera + kEye + 4 * i);
    for (int i = 0; i < 4; i++)
        q[i] = saved_q[i] = Load(base, camera + kRotation + 4 * i);
    float fov_scale = 1;
    if (!Port::Photo::ResolveCamera(main, eye, q, &fov_scale))
    {
        __imp__sub_8212B010(ctx, base);
        return;
    }
    if (!g_logged.exchange(true))
        LOG_PATCH(INFO, "Photo Mode: the free camera builds the main view (sub_8212B010, camera %08X, %d wide, near %.2f)",
                  camera, width, Load(base, camera + kNear));
    const float tan_x = Load(base, camera + kTanX), tan_y = Load(base, camera + kTanY);
    for (int i = 0; i < 3; i++)
        Store(base, camera + kEye + 4 * i, eye[i]);
    for (int i = 0; i < 4; i++)
        Store(base, camera + kRotation + 4 * i, q[i]);
    Store(base, camera + kTanX, tan_x * fov_scale);
    Store(base, camera + kTanY, tan_y * fov_scale);
    __imp__sub_8212B010(ctx, base);
    for (int i = 0; i < 3; i++)
        Store(base, camera + kEye + 4 * i, saved_eye[i]);
    for (int i = 0; i < 4; i++)
        Store(base, camera + kRotation + 4 * i, saved_q[i]);
    Store(base, camera + kTanX, tan_x);
    Store(base, camera + kTanY, tan_y);

    if (main && g_checks < 2)
    {
        // The rotation's forward column against the world-to-clip matrix's w row (view depth).
        const float x = q[0], y = q[1], z = q[2], w = q[3];
        const float forward[3] = {2 * (x * z + w * y), 2 * (y * z - w * x), 1 - 2 * (x * x + y * y)};
        float row[3], length = 0;
        for (int i = 0; i < 3; i++)
        {
            row[i] = Load(base, camera + kWorldToClip + 48 + 4 * i);
            length += row[i] * row[i];
        }
        length = std::sqrt(length);
        const float agree = length > 0 ? (row[0] * forward[0] + row[1] * forward[1] + row[2] * forward[2]) / length : 0.0f;
        const float turned = g_first_forward[0] * forward[0] + g_first_forward[1] * forward[1] + g_first_forward[2] * forward[2];
        if (g_checks == 0 || turned < 0.94f) // about 20 degrees
        {
            LOG_PATCH(INFO, "Photo Mode: view %d built along the free camera's forward axis (%.3f, %.3f, %.3f): agreement %.5f",
                      g_checks + 1, forward[0], forward[1], forward[2], agree);
            if (g_checks == 0)
                for (int i = 0; i < 3; i++)
                    g_first_forward[i] = forward[i];
            g_checks++;
        }
    }
}
