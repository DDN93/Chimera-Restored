// SPDX-License-Identifier: GPL-3.0-only
#include "../payload.hpp"
#include <algorithm>
#include <atomic>
#include <chrono>
#include <cstring>
#include <filesystem>
#include <fstream>
#include <functional>
#include <iostream>
#include <stdexcept>
#include <thread>
#include <vector>
#include <zlib.h>
#include <zstd.h>

namespace fs = std::filesystem;
using Bytes = std::vector<unsigned char>;
using namespace ChimeraFallback;
void p16(Bytes &b, std::size_t p, unsigned n) {
    b.at(p) = n & 255;
    b.at(p + 1) = n >> 8;
}
void p32(Bytes &b, std::size_t p, unsigned n) {
    for (int i = 0; i < 4; ++i)
        b.at(p + i) = (n >> (i * 8)) & 255;
}
void append16(Bytes &b, unsigned n) {
    auto p = b.size();
    b.resize(p + 2);
    p16(b, p, n);
}
void append32(Bytes &b, unsigned n) {
    auto p = b.size();
    b.resize(p + 4);
    p32(b, p, n);
}
void write(const fs::path &p, const Bytes &b) {
    std::ofstream f(p, std::ios::binary);
    f.write(reinterpret_cast<const char *>(b.data()), b.size());
    if (!f)
        throw std::runtime_error("fixture write");
}
Bytes read(const fs::path &p) {
    std::ifstream f(p, std::ios::binary);
    return Bytes(std::istreambuf_iterator<char>(f), {});
}
void require(bool condition, const char *message) {
    if (!condition)
        throw std::runtime_error(message);
}
Bytes map_fixture() {
    Bytes b(0x2000, 0);
    for (std::size_t i = 0x1800; i < b.size(); ++i)
        b[i] = static_cast<unsigned char>((i * 131 + (i >> 8) * 97) % 251);
    p32(b, 0, 0x68656164);
    p32(b, 4, 0x261);
    p32(b, 8, b.size());
    p32(b, 0x10, 0x800);
    p32(b, 0x14, 0x1000);
    std::memcpy(b.data() + 0x20, "Test_Map", 8);
    p16(b, 0x60, 1);
    p32(b, 0x7fc, 0x666f6f74);
    p32(b, 0x800, 0x40440040);
    p32(b, 0x804, 0);
    p32(b, 0x80c, 1);
    p32(b, 0x814, 0x1900);
    p32(b, 0x820, 0x100);
    p32(b, 0x824, 0x74616773);
    p32(b, 0x840, 0x73636e72);
    p32(b, 0x854, 0x40440100);
    p32(b, 0x858, 0);
    p32(b, 0x900 + 0x5a4, 1);
    p32(b, 0x900 + 0x5a8, 0x40440700);
    p32(b, 0xf00, 0x1800);
    p32(b, 0xf04, 0x100);
    return b;
}
Bytes deflated(const Bytes &b) {
    z_stream z{};
    if (deflateInit2(&z, Z_DEFAULT_COMPRESSION, Z_DEFLATED, -MAX_WBITS, 8, Z_DEFAULT_STRATEGY) !=
        Z_OK)
        throw std::runtime_error("deflate init");
    Bytes result(compressBound(b.size()));
    z.next_in = const_cast<unsigned char *>(b.data());
    z.avail_in = b.size();
    z.next_out = result.data();
    z.avail_out = result.size();
    require(deflate(&z, Z_FINISH) == Z_STREAM_END, "deflate end");
    result.resize(z.total_out);
    deflateEnd(&z);
    return result;
}
struct ZipMember {
    std::string name;
    Bytes data;
    unsigned method = 0, flags = 0, attributes = 0100644U << 16;
};
Bytes zip_fixture(const std::vector<ZipMember> &members) {
    Bytes b, directory;
    for (const auto &m : members) {
        auto data = m.method == 8 ? deflated(m.data) : m.data;
        auto crc = crc32(0, m.data.data(), m.data.size());
        auto offset = b.size();
        append32(b, 0x04034b50);
        append16(b, 20);
        append16(b, m.flags);
        append16(b, m.method);
        append32(b, 0);
        append32(b, (m.flags & 8) ? 0 : crc);
        append32(b, (m.flags & 8) ? 0 : data.size());
        append32(b, (m.flags & 8) ? 0 : m.data.size());
        append16(b, m.name.size());
        append16(b, 0);
        b.insert(b.end(), m.name.begin(), m.name.end());
        b.insert(b.end(), data.begin(), data.end());
        if (m.flags & 8) {
            append32(b, 0x08074b50);
            append32(b, crc);
            append32(b, data.size());
            append32(b, m.data.size());
        }
        append32(directory, 0x02014b50);
        append16(directory, 0x314);
        append16(directory, 20);
        append16(directory, m.flags);
        append16(directory, m.method);
        append32(directory, 0);
        append32(directory, crc);
        append32(directory, data.size());
        append32(directory, m.data.size());
        append16(directory, m.name.size());
        append16(directory, 0);
        append16(directory, 0);
        append16(directory, 0);
        append16(directory, 0);
        append32(directory, m.attributes);
        append32(directory, offset);
        directory.insert(directory.end(), m.name.begin(), m.name.end());
    }
    auto offset = b.size();
    b.insert(b.end(), directory.begin(), directory.end());
    append32(b, 0x06054b50);
    append16(b, 0);
    append16(b, 0);
    append16(b, members.size());
    append16(b, members.size());
    append32(b, directory.size());
    append32(b, offset);
    append16(b, 0);
    return b;
}
int main() {
    auto dir = fs::temp_directory_path() /
               ("cmf-payload-tests-" +
                std::to_string(std::chrono::steady_clock::now().time_since_epoch().count()));
    fs::create_directory(dir);
    struct Cleanup {
        fs::path p;
        ~Cleanup() {
            std::error_code e;
            fs::remove_all(p, e);
        }
    } cleanup{dir};
    int passed = 0, failed = 0, serial = 0;
    auto test = [&](const char *name, const std::function<void()> &fn) {
        try {
            fn();
            ++passed;
            std::cout << "PASS " << name << '\n';
        } catch (const std::exception &e) {
            ++failed;
            std::cout << "FAIL " << name << ": " << e.what() << '\n';
        }
    };
    auto accepts = [&](const Bytes &payload) {
        auto input = dir / (std::to_string(++serial) + ".input"),
             output = dir / (std::to_string(serial) + ".output");
        write(input, payload);
        prepare_payload(input, output, "test_map");
        require(fs::exists(output), "missing output");
        return output;
    };
    auto rejects = [&](const Bytes &payload) {
        auto input = dir / (std::to_string(++serial) + ".input"),
             output = dir / (std::to_string(serial) + ".output");
        write(input, payload);
        bool rejected = false;
        try {
            prepare_payload(input, output, "test_map");
        } catch (const std::exception &) {
            rejected = true;
        }
        require(rejected, "invalid payload accepted");
        require(!fs::exists(output), "invalid output survived");
    };
    auto map = map_fixture();
    test("ASCII canonical map name",
         [&] { require(normalize_map_name("Test_Map") == "test_map", "case"); });
    test("path traversal and reserved names", [&] {
        for (auto name : {"../map", "map/other", "map\\other", "C:map", "CON", "nul.map", "LPT1",
                          "com9.foo", "CON .name", "COM1 .bin", "conin$", "conout$", "clock$",
                          "com0", "map.", "map ", "", "01234567890123456789012345678901"}) {
            bool no = false;
            try {
                normalize_map_name(name);
            } catch (...) {
                no = true;
            }
            require(no, name);
        }
    });
    test("raw CE map accepted exact internal name", [&] {
        auto out = accepts(map);
        require(read(out) == map, "changed bytes");
    });
    test("campaign is accepted only for an explicit manual request", [&] {
        auto campaign = map;
        campaign[0x60] = 0;
        rejects(campaign);
        auto input = dir / (std::to_string(++serial) + ".campaign.in");
        auto output = dir / (std::to_string(serial) + ".campaign.out");
        write(input, campaign);
        prepare_payload(input, output, "test_map", "halom", {}, {}, ScenarioPolicy::campaign_or_multiplayer);
        require(read(output) == campaign, "manual campaign import changed bytes");
        campaign[0x60] = 2;
        write(input, campaign);
        bool rejected = false;
        try {
            validate_map(input, "test_map", "halom", {}, {}, ScenarioPolicy::campaign_or_multiplayer);
        } catch (const std::exception &) {
            rejected = true;
        }
        require(rejected, "manual import admitted a UI map");
    });
    test("zero legacy file size accepted", [&] {
        auto b = map;
        p32(b, 8, 0);
        accepts(b);
    });
    test("wrong internal map name rejected", [&] {
        auto b = map;
        b[0x20] = 'x';
        rejects(b);
    });
    test("unterminated internal name rejected", [&] {
        auto b = map;
        std::fill(b.begin() + 0x20, b.begin() + 0x40, 'a');
        rejects(b);
    });
    test("wrong game engine rejected", [&] {
        auto b = map;
        p32(b, 4, 7);
        rejects(b);
    });
    test("singleplayer map rejected", [&] {
        auto b = map;
        p16(b, 0x60, 0);
        rejects(b);
    });
    test("corrupt map magic rejected", [&] {
        auto b = map;
        b[0] = 0;
        rejects(b);
    });
    test("truncated map rejected", [&] {
        auto b = map;
        b.resize(0x1000);
        rejects(b);
    });
    test("tag extent overflow rejected", [&] {
        auto b = map;
        p32(b, 0x10, 0xfffffff0);
        rejects(b);
    });
    test("tag array pointer below base rejected", [&] {
        auto b = map;
        p32(b, 0x800, 0);
        rejects(b);
    });
    test("tag count multiplication bounded", [&] {
        auto b = map;
        p32(b, 0x80c, 0xffffffff);
        rejects(b);
    });
    test("scenario index out of bounds rejected", [&] {
        auto b = map;
        p32(b, 0x804, 4);
        rejects(b);
    });
    test("scenario pointer out of bounds rejected", [&] {
        auto b = map;
        p32(b, 0x854, 0x40440fff);
        rejects(b);
    });
    test("BSP file extent out of bounds rejected", [&] {
        auto b = map;
        p32(b, 0xf04, 0xffffffff);
        rejects(b);
    });
    test("model file extent out of bounds rejected", [&] {
        auto b = map;
        p32(b, 0x820, 0xffffffff);
        rejects(b);
    });
    test("stored ZIP nested case match only selected map", [&] {
        auto b = zip_fixture({{"README.txt", Bytes{'a'}},
                              {"maps/TEST_MAP.MAP", map},
                              {"tools/setup.exe", Bytes{'M', 'Z'}}});
        auto out = accepts(b);
        require(read(out) == map, "selected bytes");
        require(!fs::exists(dir / "tools"), "arbitrary extraction");
    });
    test("DEFLATE ZIP exact output and CRC", [&] {
        require(read(accepts(zip_fixture({{"test_map.map", map, 8}}))) == map, "inflate bytes");
    });
    test("ZIP data descriptor supported and checked", [&] {
        require(read(accepts(zip_fixture({{"test_map.map", map, 8, 8}}))) == map,
                "descriptor bytes");
    });
    test("ZIP traversal in ignored member rejected",
         [&] { rejects(zip_fixture({{"test_map.map", map}, {"../outside.txt", Bytes{'x'}}})); });
    test("ZIP Windows traversal rejected",
         [&] { rejects(zip_fixture({{"..\\test_map.map", map}})); });
    test("ZIP absolute path rejected", [&] { rejects(zip_fixture({{"/test_map.map", map}})); });
    test("ZIP drive path rejected", [&] { rejects(zip_fixture({{"C:/test_map.map", map}})); });
    test("ZIP symlink rejected",
         [&] { rejects(zip_fixture({{"test_map.map", map, 0, 0, 0120777U << 16}})); });
    test("ZIP encryption rejected", [&] { rejects(zip_fixture({{"test_map.map", map, 0, 1}})); });
    test("ZIP duplicate exact map rejected",
         [&] { rejects(zip_fixture({{"test_map.map", map}, {"other/TEST_MAP.map", map}})); });
    test("ZIP no exact filename rejected",
         [&] { rejects(zip_fixture({{"test_map_v2.map", map}})); });
    test("ZIP CRC corrupted payload rejected", [&] {
        auto b = zip_fixture({{"test_map.map", map}});
        b[30 + 12 + 400] ^= 1;
        rejects(b);
    });
    test("ZIP local filename mismatch rejected", [&] {
        auto b = zip_fixture({{"test_map.map", map}});
        b[30] = 'x';
        rejects(b);
    });
    test("ZIP end truncation rejected", [&] {
        auto b = zip_fixture({{"test_map.map", map}});
        b.resize(b.size() - 1);
        rejects(b);
    });
    test("ZIP64 sentinel rejected", [&] {
        auto b = zip_fixture({{"test_map.map", map}});
        p32(b, b.size() - 6, 0xffffffff);
        rejects(b);
    });
    test("ZIP multi disk rejected", [&] {
        auto b = zip_fixture({{"test_map.map", map}});
        p16(b, b.size() - 18, 1);
        rejects(b);
    });
    test("ZIP expansion ratio bounded", [&] {
        Bytes bomb(1024 * 1024, 0);
        rejects(zip_fixture({{"test_map.map", bomb, 8}}));
    });
    test("unknown payload rejected", [&] { rejects(Bytes{'<', 'h', 't', 'm', 'l', '>'}); });
    auto compressed = map;
    compressed.resize(0x800 + ZSTD_compressBound(map.size() - 0x800));
    auto zsize = ZSTD_compress(compressed.data() + 0x800, compressed.size() - 0x800,
                               map.data() + 0x800, map.size() - 0x800, 3);
    require(!ZSTD_isError(zsize), "zstd fixture");
    compressed.resize(0x800 + zsize);
    p32(compressed, 4, 0x861a0261);
    test("complete compressed Chimera map accepted",
         [&] { require(read(accepts(compressed)) == compressed, "compressed preservation"); });
    test("compressed map truncation rejected", [&] {
        auto b = compressed;
        b.pop_back();
        rejects(b);
    });
    test("compressed map claimed size mismatch rejected", [&] {
        auto b = compressed;
        p32(b, 8, 0x2100);
        rejects(b);
    });
    test("compressed map trailing bytes rejected", [&] {
        auto b = compressed;
        b.push_back(0);
        rejects(b);
    });
    auto large = map;
    large.resize(512 * 1024);
    p32(large, 8, large.size());
    unsigned state = 0x749182ab;
    Bytes pattern(8192);
    for (auto &v : pattern) {
        state ^= state << 13;
        state ^= state >> 17;
        state ^= state << 5;
        v = state & 255;
    }
    for (std::size_t i = map.size(); i < large.size(); ++i)
        large[i] = pattern[i % pattern.size()];
    auto streamed = large;
    streamed.resize(0x800 + ZSTD_compressBound(large.size() - 0x800));
    auto stream_size = ZSTD_compress(streamed.data() + 0x800, streamed.size() - 0x800,
                                     large.data() + 0x800, large.size() - 0x800, 3);
    require(!ZSTD_isError(stream_size), "large zstd fixture");
    streamed.resize(0x800 + stream_size);
    p32(streamed, 4, 0x861a0261);
    test("compressed map streams buffered output beyond 64 KiB",
         [&] { require(read(accepts(streamed)) == streamed, "streamed compressed preservation"); });
    test("canceled zstd validation closes and removes sidecar", [&] {
        auto input = dir / "zstd-cancel.input", out = dir / "zstd-cancel.output";
        write(input, streamed);
        int calls = 0;
        bool stopped = false;
        try {
            prepare_payload(input, out, "test_map", "halom", {}, [&] { return ++calls >= 10; });
        } catch (...) {
            stopped = true;
        }
        require(stopped && !fs::exists(out), "zstd cancel cleanup");
    });
    test("cancellation removes incomplete output", [&] {
        auto input = dir / "cancel.input", out = dir / "cancel.output";
        write(input, zip_fixture({{"test_map.map", map, 8}}));
        int calls = 0;
        bool stopped = false;
        try {
            prepare_payload(input, out, "test_map", "halom", {}, [&] { return ++calls >= 4; });
        } catch (...) {
            stopped = true;
        }
        require(stopped && !fs::exists(out), "cancel cleanup");
    });
    test("existing staging file never overwritten or deleted", [&] {
        auto input = dir / "existing.input", out = dir / "existing.output";
        write(input, map);
        write(out, Bytes{'k'});
        bool no = false;
        try {
            prepare_payload(input, out, "test_map");
        } catch (...) {
            no = true;
        }
        require(no && read(out) == Bytes{'k'}, "clobbered stage");
    });
    test("atomic install from owned stage directory", [&] {
        auto stage = dir / "owned-stage";
        fs::create_directory(stage);
        auto tmp = stage / "verified.map", dest = dir / "installed.map";
        write(tmp, map);
        install_no_replace(tmp, dest);
        require(read(dest) == map && !fs::exists(tmp), "atomic move");
    });
    test("existing installed map not overwritten", [&] {
        auto tmp = dir / "replacement.tmp", dest = dir / "existing.map";
        write(tmp, map);
        write(dest, Bytes{'k'});
        bool no = false;
        try {
            install_no_replace(tmp, dest);
        } catch (...) {
            no = true;
        }
        require(no && read(dest) == Bytes{'k'} && fs::exists(tmp), "clobbered installed map");
    });
    test("concurrent installers choose one complete map", [&] {
        auto a = dir / "race-a", b = dir / "race-b", dest = dir / "race.map";
        write(a, map);
        auto other = map;
        other.back() = 42;
        write(b, other);
        std::atomic<int> ok{0};
        auto run = [&](const fs::path &p) {
            try {
                install_no_replace(p, dest);
                ++ok;
            } catch (...) {
            }
        };
        std::thread t1(run, a), t2(run, b);
        t1.join();
        t2.join();
        auto result = read(dest);
        require(ok == 1 && (result == map || result == other), "race replacement or partial");
    });
    test("validation sidecars cleaned", [&] {
        for (const auto &e : fs::directory_iterator(dir))
            require(e.path().filename().string().find(".validate-") == std::string::npos,
                    "validation sidecar survived");
    });
    std::cout << "RESULT " << passed << " passed, " << failed << " failed\n";
    return failed ? 1 : 0;
}
