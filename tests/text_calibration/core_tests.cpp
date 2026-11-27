// SPDX-License-Identifier: GPL-3.0-only
#include "core.hpp"
#include <cmath>
#include <filesystem>
#include <fstream>
#include <iostream>
#include <limits>
#include <stdexcept>
#include <string>

using namespace Chimera::TextCalibration;
static unsigned checks = 0;
static void check(bool condition, const char *name) {
    ++checks;
    if(!condition) throw std::runtime_error(name);
}
static bool near(double a, double b) { return std::abs(a-b) < 0.000001; }
static std::string bytes(const std::filesystem::path &path) {
    std::ifstream file(path, std::ios::binary);
    return {std::istreambuf_iterator<char>(file), std::istreambuf_iterator<char>()};
}

int main(int argc, char **argv) {
    auto dir = argc > 1 ? std::filesystem::path(argv[1]) : std::filesystem::temp_directory_path() / "chimera-text-core-tests";
    try {
        std::filesystem::create_directories(dir);
        // SYNTHETIC geometry fixtures: these do not constitute Halo screenshots
        // or runtime tests. The metrics mimic measured virtual-pixel metrics.
        Adjustment none;
        Metrics aceptar{72, 12, 3, 2};
        auto result = layout({100, 400, 200, 430}, aceptar, Alignment::center, true, none, 0, 4);
        check(result.automatic_applied, "bounded centered menu eligible");
        check(near(result.text.left, 114) && near(result.text.top, 407.5), "ACEPTAR synthetic centered per rectangle");
        check(near(result.baseline, 419.5), "baseline uses actual ascent");
        check(near(result.text.bottom, 422.5), "descent included in text box");
        check(result.fit, "automatic line fits container");
        result = layout({210, 400, 330, 434}, aceptar, Alignment::center, true, none);
        check(near(result.text.left, 234) && near(result.text.top, 409.5), "second element gets different individual geometry");
        auto legacy = layout({100, 400, 200, 430}, aceptar, Alignment::center, false, none, 1, 4);
        check(!legacy.automatic_applied && near(legacy.text.left, 115) && near(legacy.text.top, 404), "disabled auto preserves legacy offsets");
        result = layout({100, 400, 200, 430}, aceptar, Alignment::left, true, none, 2, 4);
        check(!result.automatic_applied && near(result.text.left, 102) && near(result.text.top, 404), "left aligned label is not centered automatically");
        result = layout({100, 400, 200, 430}, aceptar, Alignment::right, true, none, 2, 4);
        check(!result.automatic_applied && near(result.text.left, 130), "right label alignment preserved");
        result = layout({0, 0, 640, 1024}, aceptar, Alignment::center, true, none, 1, 4);
        check(!result.automatic_applied && near(result.text.top, 4), "clipping rectangle not assumed button");
        result = layout({0, 0, 100, 60}, aceptar, Alignment::center, true, none);
        check(!result.automatic_applied, "four line high ambiguous rectangle excluded");
        result = layout({0, 0, 100, 12}, aceptar, Alignment::center, true, none);
        check(!result.automatic_applied && !result.fit, "too short container excluded");
        result = layout({0, 0, 60, 30}, aceptar, Alignment::center, true, none);
        check(result.automatic_applied && !result.fit, "long centered text is eligible but requires renderer fitting");
        Adjustment manual;
        manual.manual = true; manual.dx = 3; manual.dy = -2;
        result = layout({100, 400, 200, 430}, aceptar, Alignment::center, true, manual, 0, 4);
        check(near(result.text.left, 117) && near(result.text.top, 405.5), "manual adjustments applied last over auto");
        result = layout({100, 400, 200, 430}, aceptar, Alignment::center, false, manual, 0, 4);
        check(near(result.text.left, 117) && near(result.text.top, 402), "manual adjustment over original offsets");
        result = layout({0, 0, -1, 20}, aceptar, Alignment::center, true, none);
        check(!result.automatic_applied && !result.fit, "inverted rectangle rejected");
        auto badmetrics = aceptar; badmetrics.ascent = std::numeric_limits<double>::quiet_NaN();
        result = layout({0, 0, 100, 30}, badmetrics, Alignment::center, true, none);
        check(!result.fit && std::isfinite(result.baseline), "NaN metric fails closed");
        manual.dx = std::numeric_limits<double>::infinity();
        result = layout({0, 0, 100, 30}, aceptar, Alignment::center, true, manual);
        check(!result.fit && std::isfinite(result.text.left), "invalid manual offset fails closed");

        check(plain_single_line(L"ACEPTAR"), "Spanish button eligible text");
        check(plain_single_line(L"IMPOSTAZIONI"), "Italian menu text accepted");
        check(plain_single_line(L"SETTINGS"), "English menu text accepted");
        check(plain_single_line(L"Espa\u00f1ol"), "non-ASCII text accepted");
        check(!plain_single_line(L"a|nb") && !plain_single_line(L"|cACEPTAR"), "Halo formatting excluded");
        check(!plain_single_line(L"&ACEPTAR") && !plain_single_line(L"A&&B"), "D3DX accelerator markup excluded");
        check(!plain_single_line(L"a\nb") && !plain_single_line(L"a\tb"), "multiline and tabbed text excluded");
        check(!plain_single_line(L""), "empty text excluded");
        check(!plain_single_line(std::wstring(1025, L'a')), "long text bound enforced");
        check(!plain_single_line(std::wstring{L'a', 0, L'b'}), "embedded NUL excluded");
        check(!plain_single_line(L"a\u2028b"), "Unicode line separators excluded");

        check(aspect_bucket(640, 480) == "4:3" && aspect_bucket(1600, 1200) == "4:3", "4:3 formats");
        check(aspect_bucket(1920, 1080) == "16:9" && aspect_bucket(1366, 768) == "16:9", "16:9 formats");
        check(aspect_bucket(2560, 1080) == "21:9" && aspect_bucket(3440, 1440) == "21:9", "21:9 formats");
        check(aspect_bucket(1920, 1200) == "8:5", "other aspect ratio separated");
        check(aspect_bucket(0, 0) == "unknown", "zero resolution safe");
        for(auto wh : {std::pair<unsigned,unsigned>{640,480}, {1920,1080}, {3440,1440}}) {
            auto x = (static_cast<double>(wh.first) / wh.second * 480 - 640) / 2;
            auto a = layout({100+x, 400, 200+x, 430}, aceptar, Alignment::center, true, none);
            check(near(a.text.left-x, 114) && near(a.text.top, 407.5), "widescreen virtual-coordinate translation invariant");
        }
        check(language_for_ui_crc(0x28BA7172) == "es", "stock Spanish ui CRC");
        check(language_for_ui_crc(0xEA85B182) == "it", "stock Italian ui CRC");
        check(language_for_ui_crc(0x73EE7229) == "en", "stock English ui CRC");
        check(language_for_ui_crc(0x12345678) == "unknown", "custom ui remains unknown");

        Rect bounds{100,400,200,430};
        auto key = stable_key("es/ui/16:9", L"ACEPTAR", bounds, "Interstate-Bold/14/400", 1);
        check(key.size() == 16, "bounded deterministic profile key");
        check(key == "ae5b951bb6bba982", "profile key matches independently computed FNV UTF16 fixture");
        check(key == stable_key("es/ui/16:9", L"ACEPTAR", bounds, "Interstate-Bold/14/400", 1), "stable key repeatability");
        check(key != stable_key("it/ui/16:9", L"ACEPTAR", bounds, "Interstate-Bold/14/400", 1), "language isolates profile");
        check(key != stable_key("es/ui/4:3", L"ACEPTAR", bounds, "Interstate-Bold/14/400", 1), "aspect isolates profile");
        check(key != stable_key("es/ui/16:9", L"ACEPTAR", bounds, "Arial/14/400", 1), "font isolates profile");
        check(key != stable_key("es/ui/16:9", L"ACEPTAR", bounds, "Interstate-Bold/14/400", 2), "source isolates profile");
        check(key != stable_key("es/ui/16:9", L"CANCELAR", bounds, "Interstate-Bold/14/400", 1), "text isolates profile");
        check(key != stable_key("es/ui/16:9", L"ACEPTAR", {100,400,201,430}, "Interstate-Bold/14/400", 1), "rectangle isolates profile");
        check(stable_key("a", L"b", {0,0,1,1}, "c", 1) == stable_key("a", L"b", {-0.0,0,1,1}, "c", 1), "signed zero canonicalized");
        std::wstring surrogate_pair{static_cast<wchar_t>(0xD83D), static_cast<wchar_t>(0xDE00)};
        check(stable_key("a", L"\U0001F600", bounds, "c", 1) == stable_key("a", surrogate_pair, bounds, "c", 1), "UTF16 cross-platform canonical identity");

        ProfileStore store;
        std::string error;
        auto config = serialize_profiles(store, error);
        check(error.empty() && !config.empty(), "default INI serializes");
        ProfileStore parsed;
        check(parse_profiles(config, parsed, error), "default INI parses");
        check(parsed.settings.enabled && parsed.settings.automatic && parsed.settings.language == "auto", "safe defaults survive roundtrip");
        if(argc > 2) {
            ProfileStore distributed;
            check(distributed.load(std::filesystem::path(argv[2]), error), "distributed default config is valid");
            check(distributed.settings.enabled && distributed.settings.automatic && distributed.settings.language == "auto" && distributed.profiles.empty(), "distributed config matches documented defaults");
        }
        manual = {}; manual.manual = true; manual.dx = 3.25; manual.dy = -2.5; manual.size_scale = 0.75; manual.family = "Tahoma"; manual.weight = 700;
        store.profiles[key] = manual;
        store.settings.language = "es";
        config = serialize_profiles(store, error);
        check(parse_profiles(config, parsed, error) && parsed.profiles.size() == 1, "manual INI roundtrip");
        check(near(parsed.profiles.at(key).dx, 3.25) && parsed.profiles.at(key).family == "Tahoma" && parsed.profiles.at(key).manual, "manual fields preserved");
        auto saved = parsed;
        auto working = saved;
        working.profiles[key].dy = 99;
        working = saved;
        check(near(working.profiles[key].dy, -2.5), "working snapshot supports cancel");
        working.profiles.erase(key);
        check(working.profiles.empty() && saved.profiles.size() == 1, "element reset modifies working copy only");
        const std::string prefix = "[settings]\nversion=1\n[profile." + key + "]\n";
        const std::string invalid[] = {
            "[settings]\nversion=999\n", "[settings]\nenabled=1\n", "[settings]\nversion=1\nenabled=yes\n",
            "[settings]\nversion=1\nunknown=1\n", "[settings]\nversion=1\nlanguage=guess\n",
            "[settings]\nversion=1\nversion=1\n", "[settings]\nversion=1\n[settings]\n",
            "[settings]\nversion=1\nfont_families=Arial;Arial\n", "[settings]\nversion=1\nfont_families=\n",
            prefix + "dx=nan\n", prefix + "dy=inf\n", prefix + "dx=257\n", prefix + "dx=1garbage\n",
            prefix + "size_scale=0.1\n", prefix + "weight=99\n", prefix + "weight=700.2\n",
            prefix + "family=Arial[evil]\n", prefix + "manual=no\n", prefix + "dy=1\ndy=2\n",
            "[profile.../bad]\ndx=1\n", std::string(1024*1024+1, 'x'), "[settings]\nversion=1\n" + std::string(4097, 'x')
        };
        for(const auto &input : invalid) {
            auto before = serialize_profiles(parsed, error);
            check(!parse_profiles(input, parsed, error) && !error.empty(), "malformed INI rejected");
            std::string other;
            check(before == serialize_profiles(parsed, other), "rejected INI is transactional");
        }
        check(!parse_profiles(std::string("[settings]\nversion=1\n\0", 22), parsed, error), "embedded NUL rejected in file");
        auto invalid_store = store; invalid_store.profiles[key].dy = std::numeric_limits<double>::quiet_NaN();
        check(serialize_profiles(invalid_store, error).empty() && !error.empty(), "invalid in-memory values not persisted");
        invalid_store = store; invalid_store.profiles["../escape"] = manual;
        check(serialize_profiles(invalid_store, error).empty(), "invalid profile IDs not serialized");
        invalid_store = store;
        for(unsigned i=0; i!=2049; ++i) invalid_store.profiles[stable_key(std::to_string(i), L"x", bounds, "font", 1)] = manual;
        check(serialize_profiles(invalid_store, error).empty(), "profile count bounded");

        auto file = dir / "profile.ini";
        std::filesystem::remove(file);
        check(parsed.load(file, error), "missing profile keeps defaults safely");
        check(store.save(file, error), "atomic first save");
        check(parsed.load(file, error), "saved file loads");
        check(bytes(file) == serialize_profiles(store, error), "disk bytes exact");
        auto old = bytes(file);
        check(!invalid_store.save(file, error) && bytes(file) == old, "invalid save preserves previous file");
        store.profiles[key].dx = 8;
        check(store.save(file, error) && bytes(file) != old, "atomic replacement");
        auto folder_target = dir / "directory-target";
        std::filesystem::create_directories(folder_target);
        check(!store.save(folder_target, error) && std::filesystem::is_directory(folder_target), "failed replace preserves destination");
        bool leftovers = false;
        for(const auto &entry : std::filesystem::directory_iterator(dir)) if(entry.path().filename().string().find(".tmp.") != std::string::npos) leftovers = true;
        check(!leftovers, "failed temporary files removed");
        { std::ofstream bad(file, std::ios::trunc); bad << "[settings]\nversion=999\n"; }
        old = serialize_profiles(parsed, error);
        check(!parsed.load(file, error), "bad disk profile rejected");
        check(old == serialize_profiles(parsed, error), "bad disk profile leaves loaded state intact");
        // Bounded deterministic parser mutations, under ASan/UBSan in host runner.
        unsigned accepted_mutations = 0;
        std::uint32_t random = 0xC7C12345;
        for(unsigned i=0; i!=3000; ++i) {
            auto mutated = config;
            random = random * 1664525 + 1013904223;
            mutated[random % mutated.size()] = static_cast<char>(random >> 24);
            ProfileStore target;
            if(parse_profiles(mutated, target, error)) {
                ++accepted_mutations;
                auto roundtrip = serialize_profiles(target, error);
                check(!roundtrip.empty() && parse_profiles(roundtrip, target, error), "accepted fuzz mutation safely roundtrips");
            }
        }
        std::cout << "PASS " << checks << " assertions; 3000 parser mutations (" << accepted_mutations << " accepted safely).\n"
                  << "HOST CORE TESTS ONLY: no Halo, D3DX rendering, or Windows DLL-load execution.\n";
        std::filesystem::remove(file);
        std::filesystem::remove(folder_target);
        return 0;
    }
    catch(const std::exception &error) {
        std::cerr << "FAIL after " << checks << " assertions: " << error.what() << '\n';
        return 1;
    }
}
