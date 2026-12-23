#pragma once
#include <windows.h>
#include <cstring>

namespace RaymonArena
{
    // The bundled smCHAR::Main has a private-duel-only branch for effect
    // 0x2030 (Raymon). At close range it rolls rand()%100 < 3 every update
    // and relocates X/Z without resolving the terrain or resetting the target.
    // Leave spell AI, healing, Verkan and the shared concession path intact.
    inline bool DisableBlinkAt(unsigned char* branch)
    {
        const unsigned char expected[] = {
            0x81,0xfa,0x30,0x20,0,0, 0x0f,0x85,0x0c,0x01,0,0,
            0xe8,0x7a,0xc2,0x19,0, 0x99,0xb9,0x64,0,0,0, 0xf7,0xf9,
            0x83,0xfa,3, 0x0f,0x8d,0xf6,0,0,0
        };
        constexpr size_t chance = 27;
        if (std::memcmp(branch, expected, chance) ||
            std::memcmp(branch + chance + 1, expected + chance + 1, sizeof expected - chance - 1))
            return false;
        if (!branch[chance]) return true;
        if (branch[chance] != expected[chance]) return false;

        DWORD protection, unused;
        auto setting = branch + chance;
        if (!VirtualProtect(setting, 1, PAGE_EXECUTE_READWRITE, &protection)) return false;
        *setting = 0;
        BOOL restored = VirtualProtect(setting, 1, protection, &unused);
        return FlushInstructionCache(GetCurrentProcess(), setting, 1) && restored;
    }

    inline bool Prepare()
    {
        // Set this once on first Morion entry. On an incompatible host let
        // TrialFlow refund the attempt instead of sending the player in.
        static const bool ready = [] {
            auto base = reinterpret_cast<unsigned char*>(GetModuleHandleA(nullptr));
            auto dos = reinterpret_cast<IMAGE_DOS_HEADER*>(base);
            auto nt = reinterpret_cast<IMAGE_NT_HEADERS*>(base + dos->e_lfanew);
            if (nt->OptionalHeader.SizeOfImage < 0x2bf98 + 34) return false;
            return DisableBlinkAt(base + 0x2bf98);
        }();
        return ready;
    }
}
