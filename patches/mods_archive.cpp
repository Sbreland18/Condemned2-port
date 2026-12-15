// /mods/ loose-file override for files inside the game's archives (CLAUDE.md §7.3).
//
// The file manager opens a game file by walking its search list (sub_821B3CF0, r3 = manager,
// r4 = path, r5 = one archive or 0). Each entry is {type, object}: type 0 is an archive
// (sub_82200790: sub_82200498 finds the path in the archive's sorted table, sub_821FFA78 opens
// the stream), type 1 a loose directory (sub_821FF3C0: "%s%s" of the directory and the path,
// opened by sub_82214378). The first entry that opens the file wins:
//
//   0x821B3D40  lwz r11,0(r31)        ; entry type
//   0x821B3D44  cmplwi cr6,r11,1
//   0x821B3D48  blt cr6,0x821b3d60    ; 0: archive
//   0x821B3D4C  bne cr6,0x821b3d74    ; >1: skipped
//   0x821B3D50  mr r4,r30
//   0x821B3D54  lwz r3,4(r31)         ; 1: loose directory, {char* dir}
//   0x821B3D58  bl 0x821ff3c0
//   ...
//   0x821B3D60  mr r4,r30
//   0x821B3D64  lwz r3,4(r31)
//   0x821B3D68  bl 0x82200790         ; archive lookup and open
//
// The hook asks first: when <mods>\<path> is a file, it opens "game:\<path>" through the
// loose-directory opener (sub_821FF3C0 with a directory of "game:", plus a separator when the
// path has none), and the VFS serves
// game:\ paths from the mods directory when the file is there (vfs.cpp). So a mod file wins over
// every archive and goes through the game's own loose-file stream.

#include "log.h"
#include "menu_patches.h"
#include "vfs.h"

#include <ppc_recomp_shared.h>

#include <cstring>
#include <mutex>
#include <set>
#include <string>

extern "C" void __imp__sub_821B3CF0(PPCContext& ctx, uint8_t* base);
extern "C" void __imp__sub_821FF3C0(PPCContext& ctx, uint8_t* base);

namespace
{
    std::mutex g_mutex;
    std::set<std::string> g_reported;

    std::string ReadGuestString(uint8_t* base, uint32_t address, size_t max_length)
    {
        std::string text;
        for (size_t i = 0; i < max_length; ++i)
        {
            const char c = char(PPC_LOAD_U8(address + uint32_t(i)));
            if (c == 0)
                break;
            text += c;
        }
        return text;
    }

    // The game's string table (sub_82179010 picks database_string\<language>\Yeti.strdb from
    // XGetLanguage; the paths are at 0x8206C78C..0x8206C814): its language folder, for the
    // labels the port adds (MenuPatches::SetStringLanguage).
    void NoteStringTable(const std::string& path)
    {
        static const char kPrefix[] = "database_string\\";
        static const char kName[] = "yeti.strdb";
        std::string lower;
        for (char c : path)
            lower += char(c >= 'A' && c <= 'Z' ? c + 32 : c);
        const size_t at = lower.find(kPrefix);
        if (at == std::string::npos || lower.size() < sizeof(kName) - 1 ||
            lower.compare(lower.size() - (sizeof(kName) - 1), sizeof(kName) - 1, kName) != 0)
            return;
        const size_t start = at + sizeof(kPrefix) - 1, end = lower.size() - (sizeof(kName) - 1);
        std::string folder = end > start ? path.substr(start, end - start) : std::string();
        while (!folder.empty() && (folder.back() == '\\' || folder.back() == '/'))
            folder.pop_back();
        MenuPatches::SetStringLanguage(folder.c_str());
    }
}

// r3 = file manager, r4 = path, r5 = archive to search (0: all). Returns the stream or 0.
PPC_FUNC(sub_821B3CF0)
{
    const uint32_t path_address = ctx.r4.u32;
    if (path_address != 0 && !Vfs::ModsDirectory().empty())
    {
        const std::string raw = ReadGuestString(base, path_address, 260);
        std::string path = raw;
        while (!path.empty() && (path.front() == '\\' || path.front() == '/'))
            path.erase(path.begin());
        if (!path.empty() && path.find(':') == std::string::npos && Vfs::HasModFile(path))
        {
            // A frame below the caller's stack: the directory string and the one-word entry
            // object sub_821FF3C0 reads it from ({char* dir}).
            PPCContext open = ctx;
            const uint32_t frame = (ctx.r1.u32 - 128) & ~15u;
            const uint32_t text = frame + 32;
            const char* prefix = (raw.front() == '\\' || raw.front() == '/') ? "game:" : "game:\\";
            for (size_t i = 0; i <= strlen(prefix); ++i)
                PPC_STORE_U8(text + uint32_t(i), uint8_t(prefix[i]));
            PPC_STORE_U32(frame + 16, text);
            open.r1.u64 = frame;
            open.r3.u64 = frame + 16;
            open.r4.u64 = path_address;
            __imp__sub_821FF3C0(open, base);
            if (open.r3.u32 != 0)
            {
                std::lock_guard lock(g_mutex);
                if (g_reported.insert(path).second)
                    LOG_PATCH(INFO, "Mods: %s served from the mods folder instead of the archives", path.c_str());
                ctx.r3.u64 = open.r3.u32;
                return;
            }
            LOG_PATCH(WARN, "Mods: %s is in the mods folder but did not open; using the archives", path.c_str());
        }
    }
    __imp__sub_821B3CF0(ctx, base);
    if (path_address != 0 && ctx.r3.u32 != 0)
        NoteStringTable(ReadGuestString(base, path_address, 260));
}
