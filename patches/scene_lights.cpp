// The title's lights, for ray tracing (runtime/rt/, docs/phase5-rt.md "Lights").
//
// Like Condemned's, Condemned 2's engine draws each lit object once per light. For each light type a
// pass function hands the object drawer a callback and the light's parameter block; the drawer calls
// the callback for every object as callback(r3 mode, r4 object, r5, r6 object transform, r8 block)
// (Condemned had the block in r7). The callbacks set the engine's global shader-parameter records,
// found by their names (record = name pointer - 4; value at +28):
//   k_vObjectSpaceLightPos 0x82926C38 (name 0x82092E0C), k_fInvLightRadius 0x82926C88,
//   k_vObjectLightColor 0x82926CA8, k_vObjectSpaceFillLightPos 0x82926CFC,
//   k_vObjectFillLightColor 0x82926D94, k_vSpotProjector_ClipNear 0x82926DE0,
//   k_mSpotProjector_LightTransform 0x82926E2C, k_mCubeProjector_LightTransform 0x82926EA8,
//   k_mDirectional_ObjectToTex 0x82926F74, k_vDirectional_Dir 0x82926FD0,
//   k_fDirectional_FarPlane 0x82926FF8.
//
//   callback      pass function            block (from the callback's code)
//   sub_8214A5C0  sub_8214A6A0  point      +16 position, +28 inverse radius, +4 colour
//     8214A620  addi r4,r31,16 / 8214A60C lis r11,-32110 / addi r3,r11,27704 (light pos, mode 1:
//     world geometry, copied unchanged) ... 8214A618 lfs f0,28(r31) (inv radius) ...
//     8214A67C addi r4,r31,4 / bl 0x82145410 (colour r, g, b into vObjectLightColor)
//   sub_8214B3D8  sub_8214B5C8  cube       as point, + 3 x 4 light transform at +32
//     8214B46C addi r11,r31,32 / li r9,12 / mtctr r9 (12 words copied) ... 8214B530 addi r3,r11,28328
//   sub_8214D818  sub_8214AD58, sub_8214D990  spot  as point, + 4 x 4 light transform at +32
//     8214D834 addi r4,r31,32 / addi r3,r1,96 / li r5,64 / bl memcpy
//   sub_8214BEC8  sub_8214C188  directional  +4 direction, +16 far plane, +68 colour
//     8214BF3C lfs f13,4(r31) ... 8214BFF8 lfs f0,16(r31) ... 8214C164 addi r4,r31,68 / bl 0x82145410
//   sub_8214CBC0  sub_8214CCC0  directional projector  +4 3 x 4 object-to-texture, +52 colour
//     8214CBD8 addi r11,r31,4 / li r10,12 ... 8214CCA8 addi r4,r31,52 / bl 0x82145410
//   sub_8214D280  sub_8214D480  three fill lights  +4 + 12i colour, +40 + 12i position,
//                               +76 + 4i inverse radius (i = 0..2)
//     8214D2BC addi r26,r25,76 / 8214D380 addi r29,r25,40 / 8214D408 addi r4,r29,-36 (colour)
//
// Each light is recorded once per frame for the renderer (Video::AddSceneLight), the directional
// projector as its three texture rows (NoteDirectionalProjector).
#include "kernel_video.h"
#include "log.h"
#include <ppc_recomp_shared.h>
#include <atomic>
#include <cmath>
#include <cstring>
#include <mutex>
#include <unordered_set>

extern "C" void __imp__sub_8214A5C0(PPCContext& ctx, uint8_t* base);
extern "C" void __imp__sub_8214B3D8(PPCContext& ctx, uint8_t* base);
extern "C" void __imp__sub_8214D818(PPCContext& ctx, uint8_t* base);
extern "C" void __imp__sub_8214BEC8(PPCContext& ctx, uint8_t* base);
extern "C" void __imp__sub_8214CBC0(PPCContext& ctx, uint8_t* base);
extern "C" void __imp__sub_8214D280(PPCContext& ctx, uint8_t* base);

namespace
{
    using Type = Video::SceneLight::Type;

    std::mutex g_mutex;
    uint64_t g_frame = 0;
    std::unordered_set<uint64_t> g_seen; // this frame's lights (type and block contents)
    uint32_t g_counts[6] = {};           // this frame's, by kind, for the log
    uint32_t g_logged = 0;
    std::atomic<bool> g_projector_logged{false};

    const char* const kKinds[6] = {"point", "spot", "cube", "directional", "fill", "directional projector"};

    float ReadFloat(const uint8_t* base, uint32_t address)
    {
        uint32_t v;
        memcpy(&v, base + address, 4);
        v = __builtin_bswap32(v);
        float f;
        memcpy(&f, &v, 4);
        return f;
    }

    uint64_t Hash(uint64_t h, const uint8_t* bytes, size_t size)
    {
        for (size_t i = 0; i < size; ++i)
            h = (h ^ bytes[i]) * 0x100000001B3ull; // FNV-1a 64
        return h;
    }

    // True the first time this frame a block (of `kind`, `size` bytes) is seen.
    bool FirstThisFrame(const uint8_t* base, uint32_t block, uint32_t size, int kind, uint64_t& frame)
    {
        const uint64_t key = Hash(0xCBF29CE484222325ull ^ uint64_t(kind), base + block, size);
        frame = Video::SwapsIssued() + 1;
        std::lock_guard lock(g_mutex);
        if (g_frame != frame)
        {
            // One summary line per frame for the first frames with lights, then every 600th.
            const uint32_t total = g_counts[0] + g_counts[1] + g_counts[2] + g_counts[3] + g_counts[4] + g_counts[5];
            if (total > 0 && (g_logged < 5 || g_frame % 600 == 0))
            {
                g_logged++;
                LOG_PATCH(INFO, "Scene lights, frame %llu: %u point, %u spot, %u cube, %u directional, %u fill, %u directional projector",
                          static_cast<unsigned long long>(g_frame), g_counts[0], g_counts[1], g_counts[2], g_counts[3], g_counts[4],
                          g_counts[5]);
            }
            g_frame = frame;
            g_seen.clear();
            memset(g_counts, 0, sizeof(g_counts));
        }
        if (!g_seen.insert(key).second)
            return false;
        g_counts[kind]++;
        return true;
    }

    // Point, spot and cube blocks: +4 colour, +16 position, +28 inverse radius, +32 transform.
    void NotePositional(const uint8_t* base, uint32_t block, Type type, int kind, int transform_floats)
    {
        if (block == 0)
            return;
        uint64_t frame;
        if (!FirstThisFrame(base, block, 32 + 4 * transform_floats, kind, frame))
            return;
        Video::SceneLight light;
        light.type = type;
        for (int i = 0; i < 3; ++i)
        {
            light.position[i] = ReadFloat(base, block + 16 + 4 * i);
            light.colour[i] = ReadFloat(base, block + 4 + 4 * i);
        }
        light.inv_radius = ReadFloat(base, block + 28);
        for (int i = 0; i < transform_floats; ++i)
            light.transform[i] = ReadFloat(base, block + 32 + 4 * i);
        if (transform_floats == 12)
            light.transform[15] = 1.0f; // a 3 x 4 transform: the bottom row is (0, 0, 0, 1)
        Video::AddSceneLight(frame, light);
    }

    void NoteDirectional(const uint8_t* base, uint32_t block)
    {
        if (block == 0)
            return;
        uint64_t frame;
        if (!FirstThisFrame(base, block, 80, 3, frame))
            return;
        Video::SceneLight light;
        light.type = Type::Directional;
        for (int i = 0; i < 3; ++i)
        {
            light.direction[i] = ReadFloat(base, block + 4 + 4 * i);
            light.colour[i] = ReadFloat(base, block + 68 + 4 * i);
        }
        Video::AddSceneLight(frame, light);
    }

    // +4 the 3 x 4 world-to-texture rows (u, v, w; mode 1, world geometry, copies them
    // unchanged), +52 colour. Rock Bottom's (mode 1): u = x / 12000 + 1.07, v = -z / 17000 + 0.74,
    // w = -y / 8000 + 0.71, colour (0.18, 0.22, 0.24): moonlight from above over the flooded
    // street. Recorded as rows 0, 1 and 3 of the transform (as a spot projector's u, v, w).
    void NoteDirectionalProjector(const uint8_t* base, uint32_t block, uint32_t mode)
    {
        if (block == 0)
            return;
        uint64_t frame;
        (void)mode; // the rows are the world's for every mode (modes 0 and 2 multiply them by the object's)
        if (!FirstThisFrame(base, block, 64, 5, frame))
            return;
        Video::SceneLight light;
        light.type = Type::DirectionalProjector;
        const int rows[3] = {0, 1, 3};
        double length2 = 0.0;
        for (int r = 0; r < 3; ++r)
            for (int i = 0; i < 4; ++i)
                light.transform[rows[r] * 4 + i] = ReadFloat(base, block + 4 + 16 * r + 4 * i);
        for (int i = 0; i < 3; ++i)
        {
            light.colour[i] = ReadFloat(base, block + 52 + 4 * i);
            length2 += double(light.transform[12 + i]) * light.transform[12 + i];
        }
        if (length2 > 0.0)
            for (int i = 0; i < 3; ++i)
                light.direction[i] = float(light.transform[12 + i] / std::sqrt(length2));
        Video::AddSceneLight(frame, light);
    }

    void NoteFill(const uint8_t* base, uint32_t block)
    {
        if (block == 0)
            return;
        uint64_t frame;
        if (!FirstThisFrame(base, block, 88, 4, frame))
            return;
        for (uint32_t i = 0; i < 3; ++i)
        {
            Video::SceneLight light;
            light.type = Type::Point;
            for (uint32_t c = 0; c < 3; ++c)
            {
                light.colour[c] = ReadFloat(base, block + 4 + 12 * i + 4 * c);
                light.position[c] = ReadFloat(base, block + 40 + 12 * i + 4 * c);
            }
            light.inv_radius = ReadFloat(base, block + 76 + 4 * i);
            if (light.inv_radius > 0.0f && (light.colour[0] > 0.0f || light.colour[1] > 0.0f || light.colour[2] > 0.0f))
                Video::AddSceneLight(frame, light);
        }
    }
}

PPC_FUNC(sub_8214A5C0)
{
    NotePositional(base, ctx.r8.u32, Type::Point, 0, 0);
    __imp__sub_8214A5C0(ctx, base);
}

PPC_FUNC(sub_8214D818)
{
    NotePositional(base, ctx.r8.u32, Type::SpotProjector, 1, 16);
    __imp__sub_8214D818(ctx, base);
}

PPC_FUNC(sub_8214B3D8)
{
    NotePositional(base, ctx.r8.u32, Type::CubeProjector, 2, 12);
    __imp__sub_8214B3D8(ctx, base);
}

PPC_FUNC(sub_8214BEC8)
{
    NoteDirectional(base, ctx.r8.u32);
    __imp__sub_8214BEC8(ctx, base);
}

PPC_FUNC(sub_8214CBC0)
{
    if (ctx.r8.u32 != 0)
    {
        NoteDirectionalProjector(base, ctx.r8.u32, ctx.r3.u32);
        if (!g_projector_logged.exchange(true))
        {
            float m[12], colour[3];
            for (int i = 0; i < 12; ++i)
                m[i] = ReadFloat(base, ctx.r8.u32 + 4 + 4 * i);
            for (int i = 0; i < 3; ++i)
                colour[i] = ReadFloat(base, ctx.r8.u32 + 52 + 4 * i);
            LOG_PATCH(INFO, "Scene lights: a directional projector light (sub_8214CBC0, mode %u) is in use: "
                      "[%g %g %g %g | %g %g %g %g | %g %g %g %g], colour (%g, %g, %g)", ctx.r3.u32, m[0], m[1], m[2], m[3],
                      m[4], m[5], m[6], m[7], m[8], m[9], m[10], m[11], colour[0], colour[1], colour[2]);
        }
    }
    __imp__sub_8214CBC0(ctx, base);
}

PPC_FUNC(sub_8214D280)
{
    NoteFill(base, ctx.r8.u32);
    __imp__sub_8214D280(ctx, base);
}
