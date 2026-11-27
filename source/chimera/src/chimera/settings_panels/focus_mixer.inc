// SPDX-License-Identifier: GPL-3.0-only
#include "focus_mixer.hpp"
#include "../halo_data/game_engine.hpp"
#include "../signature/hook.hpp"
#include <algorithm>
#include <cstdint>
#include <cstring>
#include <vector>

namespace Chimera::SettingsPanels::FocusMixer {
namespace {
    struct SoundClass {
        unsigned index;
        const char *name;
    };

    // Stock campaign dialogue also uses device_door and ambient_machinery.
    // Keep those classes out of this explicit allowlist.
    constexpr SoundClass world_classes[] = {
        {0, "projectile_impact"}, {1, "projectile_detonation"}, {4, "weapon_fire"},
        {13, "object_impacts"}, {14, "particle_impacts"}, {15, "slow_particle_impacts"},
        {18, "unit_footsteps"}, {22, "vehicle_collision"}, {23, "vehicle_engine"},
        {27, "device_force_field"}, {28, "device_machinery"},
        {29, "device_nature"}, {30, "device_computers"}, {33, "ambient_nature"},
        {35, "ambient_computers"}
    };

    constexpr std::uint64_t world_mask() noexcept {
        std::uint64_t mask = 0;
        for(const auto &sound_class : world_classes) mask |= std::uint64_t{1} << sound_class.index;
        return mask;
    }

    alignas(4) [[gnu::used]] volatile LONG duck_active asm("_chimera_focus_duck_active") = 0;
    alignas(8) [[gnu::used]] constexpr auto duck_mask asm("_chimera_focus_duck_mask") = world_mask();
    [[gnu::used]] constexpr float duck_gain asm("_chimera_focus_duck_gain") = 0.72F;
    static_assert(sizeof(duck_active) == 4 && sizeof(duck_gain) == 4);

    // The verified CE getter returns the gain in ST(0) and leaves AX (the class)
    // untouched. The trampoline preserves integer registers and flags.
    [[gnu::naked]] void multiply_world_gain() noexcept {
        asm volatile(
            "cmp DWORD PTR [_chimera_focus_duck_active], 0\n\t"
            "je 1f\n\t"
            "movzx eax, ax\n\t"
            "cmp eax, 50\n\t"
            "ja 1f\n\t"
            "bt DWORD PTR [_chimera_focus_duck_mask], eax\n\t"
            "jnc 1f\n\t"
            "fmul DWORD PTR [_chimera_focus_duck_gain]\n"
            "1:\n\t"
            "ret\n");
    }

    // Exact 1.0.10 CE client signatures. The two calls read the class index
    // from a sound definition and multiply their result into the voice gain.
    constexpr SigByte first_call[] = {
        0x33,0xC0,0x66,0x8B,0x43,0x04,0xE8,0x4B,0xE9,0xFF,0xFF,
        0x66,0x83,0xBE,0x8C,0,0,0,0xFF,0xD9,0x43,0x58,0xD8,0x64,0x24,0x38
    };
    constexpr SigByte second_call[] = {
        0x89,0x44,0x24,0x1C,0x66,0x8B,0x45,0x04,0xE8,0x2E,0xD1,0xFF,0xFF,
        0xD9,0x45,0x58,0xD8,0x64,0x24,0x1C,0xD8,0x4C,0x24,0x18
    };
    constexpr SigByte gain_getter[] = {
        0x66,0x3D,0x2C,0,0x8B,0x15,0,0x14,0x6E,0,0x0F,0xBF,0xC8,0x8D,0x0C,0x49,
        0xD9,0x44,0x8A,0x04,0x74,0x57,0x66,0x3D,0x2E,0,0x74,0x51,0x66,0x3D,0x2F,0,
        0x74,0x4B,0x66,0x3D,0x20,0,0x75,0x15,0xD9,0x05,0x68,0x05,0x6C,0,0xD8,0x0D,
        0x64,0x05,0x6C,0,0xD8,0x0D,0x6C,0x05,0x6C,0,0xDE,0xC9,0xC3,0x66,0x3D,0x2D,
        0,0x74,0x1B,0x66,0x3D,0x13,0,0x74,0x15,0xD9,0x05,0x70,0x05,0x6C,0,0xD8,
        0x0D,0x64,0x05,0x6C,0,0xD8,0x0D,0x6C,0x05,0x6C,0,0xDE,0xC9,0xC3,0xD9,0x05,
        0x64,0x05,0x6C,0,0xD8,0x0D,0x6C,0x05,0x6C,0,0xDE,0xC9,0xC3,0xD8,0x0D,0x6C,
        0x05,0x6C,0,0xC3
    };
    constexpr SigByte class_setter_prologue[] = {
        0x53,0x55,0x66,0x8B,0x6C,0x24,0x14,0x56,0x57,0x33,0xF6,0xBF,
        0xA0,0xA2,0x63,0,0xBB,0x33,0,0,0,0x8B,0x07,0x80,0x38,0,0x74,0x62
    };

    std::uintptr_t call_target(const std::byte *call) noexcept {
        std::int32_t displacement;
        std::memcpy(&displacement, call + 1, sizeof(displacement));
        return reinterpret_cast<std::uintptr_t>(call + 5) + displacement;
    }

    bool read_native(std::uintptr_t address, void *out, SIZE_T length) noexcept {
        SIZE_T read = 0;
        return ReadProcessMemory(GetCurrentProcess(), reinterpret_cast<const void *>(address),
                                 out, length, &read) && read == length;
    }

    struct ExecutableCode {
        std::uintptr_t address = 0;
        std::vector<std::uint8_t> bytes;

        bool read() {
            const auto base = reinterpret_cast<std::uintptr_t>(GetModuleHandleW(nullptr));
            IMAGE_DOS_HEADER dos{};
            IMAGE_NT_HEADERS32 nt{};
            if(!base || !read_native(base, &dos, sizeof(dos)) || dos.e_magic != IMAGE_DOS_SIGNATURE ||
               dos.e_lfanew < static_cast<LONG>(sizeof(dos)) || dos.e_lfanew > 0x10000 ||
               !read_native(base + dos.e_lfanew, &nt, sizeof(nt)) || nt.Signature != IMAGE_NT_SIGNATURE ||
               nt.FileHeader.Machine != IMAGE_FILE_MACHINE_I386 ||
               nt.OptionalHeader.Magic != IMAGE_NT_OPTIONAL_HDR32_MAGIC) return false;
            const auto &header = nt.OptionalHeader;
            if(!header.BaseOfCode || !header.SizeOfCode || header.SizeOfCode > 8 * 1024 * 1024 ||
               header.BaseOfCode > header.SizeOfImage ||
               header.SizeOfCode > header.SizeOfImage - header.BaseOfCode) return false;
            address = base + header.BaseOfCode;
            bytes.resize(header.SizeOfCode);
            return read_native(address, bytes.data(), bytes.size());
        }

        template<std::size_t N> std::byte *find_unique(const SigByte (&pattern)[N]) const noexcept {
            const auto end = bytes.cend();
            const auto hit = std::search(bytes.cbegin(), end, pattern, pattern + N);
            if(hit == end || std::search(hit + 1, end, pattern, pattern + N) != end) return nullptr;
            return reinterpret_cast<std::byte *>(address + (hit - bytes.cbegin()));
        }
    };

    bool matches_world_classes(const std::byte *setter) noexcept {
        std::uint32_t table;
        std::memcpy(&table, setter + 12, sizeof(table));
        for(const auto &sound_class : world_classes) {
            std::uint32_t name;
            char buffer[32];
            const auto length = std::strlen(sound_class.name) + 1;
            if(!read_native(table + sound_class.index * sizeof(std::uint32_t), &name, sizeof(name)) ||
               !read_native(name, buffer, length) || std::memcmp(buffer, sound_class.name, length)) return false;
        }
        return true;
    }

    bool install() {
        if(game_engine() != GAME_ENGINE_CUSTOM_EDITION) return false;
        ExecutableCode code;
        if(!code.read()) return false;
        const auto hit1 = code.find_unique(first_call);
        const auto hit2 = code.find_unique(second_call);
        const auto getter = code.find_unique(gain_getter);
        const auto setter = code.find_unique(class_setter_prologue);
        if(!hit1 || !hit2 || !getter || !setter || !matches_world_classes(setter)) return false;

        auto *call1 = hit1 + 6;
        auto *call2 = hit2 + 8;
        const auto original = reinterpret_cast<std::uintptr_t>(getter);
        if(call_target(call1) != original || call_target(call2) != original) return false;

        static Hook first_hook, second_hook;
        const auto callback = reinterpret_cast<const void *>(multiply_world_gain);
        try {
            write_jmp_call(call1, first_hook, nullptr, callback);
            write_jmp_call(call2, second_hook, nullptr, callback);
            if(FlushInstructionCache(GetCurrentProcess(), nullptr, 0)) return true;
        }
        catch(...) {}
        second_hook.rollback();
        first_hook.rollback();
        FlushInstructionCache(GetCurrentProcess(), nullptr, 0);
        return false;
    }
}

bool set_active(bool active) noexcept {
    if(!active) {
        InterlockedExchange(&duck_active, 0);
        return true;
    }
    // The default path does not even resolve mixer signatures.
    static const bool ready = []() noexcept {
        try { return install(); }
        catch(...) { return false; }
    }();
    if(ready) InterlockedExchange(&duck_active, 1);
    return ready;
}
}
