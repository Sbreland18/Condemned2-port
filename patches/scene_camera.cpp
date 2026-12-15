// The title's main scene camera, for the renderer's scene buffers (linear depth, normals,
// motion vectors: runtime/gpu/scene_buffers.h) and everything built on them (upscalers, frame
// generation, ray tracing). docs/phase4-modernization.md, milestone 6.
//
// sub_8213F3C8(r3, r4 mode, r5 object transform, r6, r7 render context) sets the engine's
// per-object shader parameters before an object is drawn. The parameters are global records
// (name, flags, value pointer, ..., value), found from their names in .rdata through the
// .data tables that point at them: k_mObjectToWorld at 0x829261F8 (value +28), k_mObjectToClip
// 0x82926140 (value +28), k_mObjectToClip_Previous 0x8292619C. Each is set by copying 64 bytes
// to record +28 (sub_8255D270, memcpy) and marking it changed (sub_82125600):
//   mode 0  mObjectToWorld = sub_82126988(r5); mObjectToClip = sub_8212BE98(context+520, r5);
//           vObjectSpaceEyePos = sub_8213FCD0(r6, context+324) (the eye in object space)
//             mr r5,r29 / addi r4,r31,520 / addi r3,r1,96 / bl 0x8212be98 / ...
//   mode 1  mObjectToWorld = identity, mObjectToClip = context+520, eye context+324
//             addi r4,r31,520 / addi r30,r11,24896 / li r5,64 / addi r3,r30,28 / bl 0x8255d270
//   mode 2  mObjectToWorld = identity, mObjectToClip = context+456 (view space)
// So context+520 is the camera's world-to-clip matrix, context+456 its view-to-clip
// (projection) and context+324 the eye. Read at run time in Rock Bottom, 1728 x 720: the
// player's view (render context 0x4010F200) has view-to-clip
//   0.5951 0 0 0 | 0 1.4281 0 0 | 0 0 1 -2.2 | 0 0 1 0
// (row-major acting on column vectors, as Condemned's: near plane 2.2, no far plane, depth
// = 1 - 2.2 / view z); the first-person arms are drawn first with their own camera (context
// 0x4010E970, near plane 0.01, the same rotation, the eye away from the level).
//
// Several cameras draw in a frame (the arms, the player's view, shadow views). The scene
// camera of a frame is the world-to-clip matrix that the most objects (modes 0 and 1) were
// drawn with; each change of the leader is handed to the renderer for the frame being built
// (Video::SetSceneCamera), which reads it at that frame's swap.
#include "kernel_video.h"
#include "log.h"

#include <ppc_recomp_shared.h>

#include <cstdlib>
#include <cstring>
#include <mutex>
#include <unordered_map>

extern "C" void __imp__sub_8213F3C8(PPCContext& ctx, uint8_t* base);

namespace
{
    constexpr uint32_t kWorldToClip = 520, kViewToClip = 456, kEye = 324;

    struct FrameCameras
    {
        uint64_t frame = 0;
        std::unordered_map<uint64_t, uint32_t> draws; // world-to-clip hash -> objects drawn
        uint64_t leader = 0;
        uint32_t leader_draws = 0;
        uint32_t leader_context = 0;
        Video::SceneCamera leader_camera;
    };
    std::mutex g_mutex;
    FrameCameras g_frame;

    float ReadFloat(const uint8_t* base, uint32_t address)
    {
        uint32_t v;
        memcpy(&v, base + address, 4);
        v = __builtin_bswap32(v);
        float f;
        memcpy(&f, &v, 4);
        return f;
    }

    uint64_t Hash(const uint8_t* bytes, size_t size)
    {
        uint64_t h = 0xCBF29CE484222325ull; // FNV-1a 64
        for (size_t i = 0; i < size; ++i)
            h = (h ^ bytes[i]) * 0x100000001B3ull;
        return h;
    }

    // Once, the first frame whose scene camera drew at least 20 objects (the first camera of a
    // frame is the first-person arms' own, near plane 0.01, eye far from the level).
    void LogOnce(uint64_t frame, uint32_t draws, uint32_t context, const Video::SceneCamera& camera)
    {
        static bool logged = false;
        if (logged || draws < 20)
            return;
        logged = true;
        const float* p = camera.view_to_clip;
        const float* m = camera.world_to_clip;
        LOG_PATCH(INFO, "Scene camera: frame %llu, %u objects (context %08X), eye (%.2f, %.2f, %.2f), near plane %.3f",
                  static_cast<unsigned long long>(frame), draws, context, camera.eye[0], camera.eye[1], camera.eye[2], -p[11]);
        LOG_PATCH(INFO, "Scene camera: view-to-clip %.4f %.4f %.4f %.4f | %.4f %.4f %.4f %.4f | %.4f %.4f %.4f %.4f | %.4f %.4f %.4f %.4f",
                  p[0], p[1], p[2], p[3], p[4], p[5], p[6], p[7], p[8], p[9], p[10], p[11], p[12], p[13], p[14], p[15]);
        LOG_PATCH(INFO, "Scene camera: world-to-clip %.4f %.4f %.4f %.2f | %.4f %.4f %.4f %.2f | %.4f %.4f %.4f %.2f | %.4f %.4f %.4f %.2f",
                  m[0], m[1], m[2], m[3], m[4], m[5], m[6], m[7], m[8], m[9], m[10], m[11], m[12], m[13], m[14], m[15]);
    }

    void NoteDraw(const uint8_t* base, uint32_t context)
    {
        const uint64_t hash = Hash(base + context + kWorldToClip, 64);
        const uint64_t frame = Video::SwapsIssued() + 1;
        std::lock_guard lock(g_mutex);
        if (g_frame.frame != frame)
        {
            if (g_frame.leader != 0)
            {
                LogOnce(g_frame.frame, g_frame.leader_draws, g_frame.leader_context, g_frame.leader_camera);
                // Debug (CONDEMNED2_EYE_LOG=1): the scene camera's eye every 30 frames, to measure
                // how fast the player moves (e.g. walking against sprinting).
                static const bool eye_log = [] {
#ifdef _WIN32
                    char* v = nullptr;
                    size_t n = 0;
                    const bool set = _dupenv_s(&v, &n, "CONDEMNED2_EYE_LOG") == 0 && v != nullptr && v[0] == '1';
                    std::free(v);
                    return set;
#else
                    const char* v = std::getenv("CONDEMNED2_EYE_LOG");
                    return v != nullptr && v[0] == '1';
#endif
                }();
                if (eye_log && g_frame.frame % 30 == 0)
                    LOG_PATCH(INFO, "Scene camera eye: frame %llu (%.2f, %.2f, %.2f)", static_cast<unsigned long long>(g_frame.frame),
                              g_frame.leader_camera.eye[0], g_frame.leader_camera.eye[1], g_frame.leader_camera.eye[2]);
            }
            g_frame.frame = frame;
            g_frame.draws.clear();
            g_frame.leader = 0;
            g_frame.leader_draws = 0;
        }
        const uint32_t draws = ++g_frame.draws[hash];
        if (draws <= g_frame.leader_draws)
            return;
        g_frame.leader_draws = draws;
        if (g_frame.leader == hash)
            return;
        g_frame.leader = hash;
        Video::SceneCamera camera;
        for (int i = 0; i < 16; ++i)
        {
            camera.world_to_clip[i] = ReadFloat(base, context + kWorldToClip + 4 * i);
            camera.view_to_clip[i] = ReadFloat(base, context + kViewToClip + 4 * i);
        }
        for (int i = 0; i < 3; ++i)
            camera.eye[i] = ReadFloat(base, context + kEye + 4 * i);
        Video::SetSceneCamera(frame, camera);
        g_frame.leader_context = context;
        g_frame.leader_camera = camera;
    }
}

PPC_FUNC(sub_8213F3C8)
{
    const uint32_t mode = ctx.r4.u32, context = ctx.r7.u32;
    if (mode <= 1 && context != 0)
        NoteDraw(base, context);
    __imp__sub_8213F3C8(ctx, base);
}
