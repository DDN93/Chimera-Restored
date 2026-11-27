// SPDX-License-Identifier: GPL-3.0-only
#include "core.hpp"
#include <algorithm>
#include <atomic>
#include <cerrno>
#include <cmath>
#include <cstring>
#include <fstream>
#include <iomanip>
#include <limits>
#include <locale>
#include <numeric>
#include <set>
#include <sstream>
#include <system_error>
#ifdef _WIN32
#ifndef WIN32_LEAN_AND_MEAN
#define WIN32_LEAN_AND_MEAN
#endif
#ifndef NOMINMAX
#define NOMINMAX
#endif
#include <windows.h>
#else
#include <fcntl.h>
#include <unistd.h>
#endif

namespace Chimera::TextCalibration {
    namespace {
        constexpr std::size_t MAX_BYTES = 1024 * 1024, MAX_PROFILES = 2048, MAX_LINE = 4096;
        bool bounded(double n, double low, double high) noexcept {
            return std::isfinite(n) && n >= low && n <= high;
        }
        std::string trim(const std::string &s) {
            const auto first = s.find_first_not_of(" \t\r");
            if(first == std::string::npos) return {};
            return s.substr(first, s.find_last_not_of(" \t\r") - first + 1);
        }
        bool valid_family(const std::string &s, bool empty = true) {
            if(s.size() > 31 || (!empty && s.empty()) || trim(s) != s) return false;
            for(unsigned char c : s) {
                if(c < 32 || c == 127 || c == ';' || c == '#' || c == '[' || c == ']' || c == '=') return false;
            }
            return true;
        }
        bool valid_key(const std::string &key) {
            return key.size() == 16 && std::all_of(key.begin(), key.end(), [](char c) {
                return (c >= '0' && c <= '9') || (c >= 'a' && c <= 'f');
            });
        }
        bool valid_language(const std::string &s) {
            static const char *languages[] = {"auto", "unknown", "en", "es", "it", "de", "fr", "ja", "ko", "zh"};
            for(auto *language : languages) if(s == language) return true;
            return false;
        }
        bool number(const std::string &s, double &out, double low, double high) {
            if(s.empty() || s.size() > 40) return false;
            std::istringstream stream(s);
            stream.imbue(std::locale::classic());
            double value;
            stream >> std::noskipws >> value;
            if(!stream || stream.peek() != std::char_traits<char>::eof() || !bounded(value, low, high)) return false;
            out = value;
            return true;
        }
        bool boolean(const std::string &s, bool &out) {
            if(s == "1" || s == "true") { out = true; return true; }
            if(s == "0" || s == "false") { out = false; return true; }
            return false;
        }
        bool metadata(const std::string &s) {
            return s.size() <= 2048 && std::all_of(s.begin(),s.end(),[](unsigned char c) { return c>=32 && c!=127 && c!='=' && c!='[' && c!=']'; });
        }
        bool valid_adjustment(const Adjustment &a) {
            return bounded(a.dx, -256, 256) && bounded(a.dy, -256, 256) &&
                   bounded(a.size_scale, 0.5, 2) && (a.weight == 0 || (a.weight >= 100 && a.weight <= 900)) && valid_family(a.family) && a.mask <= 2047 && bounded(a.widget_dx,-256,256) && bounded(a.widget_dy,-256,256) && bounded(a.widget_dw,-256,256) && bounded(a.widget_dh,-256,256) && a.horizontal >= -1 && a.horizontal <= 2 && a.vertical >= -1 && a.vertical <= 2 &&
                   metadata(a.language) && metadata(a.menu) && metadata(a.widget) && a.role.size()<=256 &&
                   std::all_of(a.role.begin(),a.role.end(),[](unsigned char c){return c>=32 && c!=127 && c!='[' && c!=']';});
        }
        bool valid_store(const ProfileStore &s, std::string &error) {
            if(!valid_language(s.settings.language)) { error = "Unsupported profile language"; return false; }
            if(s.settings.font_families.empty() || s.settings.font_families.size() > 16) { error = "Expected 1..16 font families"; return false; }
            std::set<std::string> families;
            for(const auto &family : s.settings.font_families) {
                if(!valid_family(family, false) || !families.insert(family).second) { error = "Invalid or duplicate font family"; return false; }
            }
            if(s.profiles.size() > MAX_PROFILES) { error = "Too many calibration profiles"; return false; }
            for(const auto &entry : s.profiles) {
                if(!valid_key(entry.first) || !valid_adjustment(entry.second)) { error = "Invalid calibration profile"; return false; }
            }
            return true;
        }
        struct StableHash {
            std::uint64_t value = UINT64_C(14695981039346656037);
            void byte(std::uint8_t b) { value = (value ^ b) * UINT64_C(1099511628211); }
            void integer(std::uint64_t n) { for(unsigned i = 0; i != 8; ++i) { byte(n & 255); n >>= 8; } }
            void string(const std::string &s) { integer(s.size()); for(unsigned char c : s) byte(c); }
            void real(double n) {
                if(!std::isfinite(n) || n == 0) n = 0; // canonical -0 and invalid geometry
                static_assert(sizeof(double) == sizeof(std::uint64_t));
                std::uint64_t bits;
                std::memcpy(&bits, &n, sizeof bits);
                integer(bits);
            }
        };
    }

    Layout layout(Rect c, Metrics m, Alignment align, bool automatic, const Adjustment &a,
                  double legacy_dx, double legacy_dy) noexcept {
        Layout result;
        const double width = c.right - c.left, height = c.bottom - c.top, line = m.ascent + m.descent;
        if(!bounded(c.left, -8192, 8192) || !bounded(c.top, -8192, 8192) ||
           !bounded(c.right, -8192, 8192) || !bounded(c.bottom, -8192, 8192) ||
           !bounded(width, 0.001, 8192) || !bounded(height, 0.001, 8192) ||
           !bounded(m.width, 0, 1048576) || !bounded(m.ascent, 0.001, 1024) ||
           !bounded(m.descent, 0, 1024) || !bounded(m.external_leading, 0, 1024) ||
           !bounded(legacy_dx, -1024, 1024) || !bounded(legacy_dy, -1024, 1024) ||
           !bounded(a.dx, -256, 256) || !bounded(a.dy, -256, 256)) return result;

        double x = c.left;
        if(align == Alignment::center) x += (width - m.width) / 2;
        else if(align == Alignment::right) x += width - m.width;
        double y = c.top;

        // A rendering rectangle is not necessarily a widget hitbox. In
        // particular 1024-high clipping areas are never interpreted as buttons.
        result.automatic_applied = automatic && align == Alignment::center &&
                                   height >= line && height <= 3 * line &&
                                   height <= 96 && width <= 2048;
        if(result.automatic_applied) y += (height - line) / 2;
        else { x += legacy_dx; y += legacy_dy; }
        x += a.dx;
        y += a.dy;
        result.text = {x, y, x + m.width, y + line};
        result.baseline = y + m.ascent;
        result.fit = result.text.left >= c.left - 0.001 && result.text.right <= c.right + 0.001 &&
                     result.text.top >= c.top - 0.001 && result.text.bottom <= c.bottom + 0.001;
        return result;
    }

    bool plain_single_line(const std::wstring &text) noexcept {
        if(text.empty() || text.size() > 1024) return false;
        for(wchar_t c : text) {
            auto value = static_cast<std::uint32_t>(c);
            if(value < 32 || value == 127 || c == L'|' || c == L'&' || value == 0x2028 || value == 0x2029) return false;
        }
        return true;
    }

    std::string stable_key(const std::string &context, const std::wstring &text,
                           Rect original_bounds, const std::string &font_identity, int source) {
        StableHash hash;
        hash.string("chimera-text-profile-v1");
        hash.string(context);
        hash.string(font_identity);
        hash.integer(static_cast<std::uint32_t>(source));
        hash.real(original_bounds.left);
        hash.real(original_bounds.top);
        hash.real(original_bounds.right);
        hash.real(original_bounds.bottom);
        // Encode explicitly as UTF-16 so Windows wchar_t and host Linux wchar_t
        // yield the same key, including supplementary Unicode characters.
        std::vector<std::uint16_t> utf16;
        utf16.reserve(text.size());
        for(wchar_t c : text) {
            std::uint32_t code = static_cast<std::uint32_t>(c);
            if(code > 0x10FFFF) code = 0xFFFD;
            if(code >= 0x10000) {
                code -= 0x10000;
                utf16.push_back(static_cast<std::uint16_t>(0xD800 + (code >> 10)));
                utf16.push_back(static_cast<std::uint16_t>(0xDC00 + (code & 0x3FF)));
            }
            else utf16.push_back(static_cast<std::uint16_t>(code));
        }
        hash.integer(utf16.size());
        for(auto c : utf16) { hash.byte(c & 255); hash.byte(c >> 8); }
        std::ostringstream out;
        out.imbue(std::locale::classic());
        out << std::hex << std::setfill('0') << std::setw(16) << hash.value;
        return out.str();
    }

    std::string aspect_bucket(unsigned width, unsigned height) {
        if(!width || !height) return "unknown";
        double ratio = static_cast<double>(width) / height;
        if(std::abs(ratio - 4.0 / 3.0) <= 0.015) return "4:3";
        if(std::abs(ratio - 16.0 / 9.0) <= 0.015) return "16:9";
        if(ratio >= 2.25 && ratio <= 2.5) return "21:9";
        auto gcd = std::gcd(width, height);
        return std::to_string(width / gcd) + ":" + std::to_string(height / gcd);
    }

    std::string language_for_ui_crc(std::uint32_t crc) {
        switch(crc) {
            case 0x1EBD0AA4: return "de";
            case 0x73EE7229: return "en";
            case 0x28BA7172: return "es";
            case 0x241F13FD: return "fr";
            case 0xEA85B182: return "it";
            case 0x4DB0817B: return "ja";
            case 0x05D8C6A3: return "ko";
            case 0x1F222A6C: return "zh";
            default: return "unknown";
        }
    }

    bool parse_profiles(const std::string &input, ProfileStore &out, std::string &error) {
        error.clear();
        if(input.size() > MAX_BYTES || input.find('\0') != std::string::npos) { error = "Profile file is oversized or contains NUL"; return false; }
        ProfileStore parsed;
        std::istringstream stream(input);
        std::string line, section;
        std::set<std::string> seen_sections, seen_fields;
        std::size_t line_number = 0;
        bool version = false;
        auto fail = [&](const char *reason) { error = "Line " + std::to_string(line_number) + ": " + reason; return false; };
        while(std::getline(stream, line)) {
            ++line_number;
            if(line.size() > MAX_LINE) return fail("line too long");
            for(unsigned char c : line) if(c < 32 && c != '\t' && c != '\r') return fail("control character");
            line = trim(line);
            if(line.empty() || line[0] == ';' || line[0] == '#') continue;
            if(line.front() == '[') {
                if(line.back() != ']') return fail("invalid section");
                section = line.substr(1, line.size() - 2);
                if(section != "settings" && (section.rfind("profile.", 0) != 0 || !valid_key(section.substr(8)))) return fail("unknown section");
                if(!seen_sections.insert(section).second) return fail("duplicate section");
                if(section != "settings") {
                    if(parsed.profiles.size() >= MAX_PROFILES) return fail("too many profiles");
                    parsed.profiles.emplace(section.substr(8), Adjustment{});
                }
                continue;
            }
            const auto equals = line.find('=');
            if(equals == std::string::npos || section.empty()) return fail("expected section and key=value");
            const auto key = trim(line.substr(0, equals)), value = trim(line.substr(equals + 1));
            if(!seen_fields.insert(section + "/" + key).second) return fail("duplicate setting");
            bool ok = false;
            if(section == "settings") {
                if(key == "version") { ok = value == "1" || value == "2" || value == "3"; version = ok; }
                else if(key == "enabled") ok = boolean(value, parsed.settings.enabled);
                else if(key == "automatic") ok = boolean(value, parsed.settings.automatic);
                else if(key == "language") { ok = valid_language(value); if(ok) parsed.settings.language = value; }
                else if(key == "font_families") {
                    parsed.settings.font_families.clear();
                    std::size_t begin = 0;
                    do {
                        auto end = value.find(';', begin);
                        parsed.settings.font_families.push_back(trim(value.substr(begin, end == std::string::npos ? end : end - begin)));
                        if(end == std::string::npos) break;
                        begin = end + 1;
                    } while(begin <= value.size() && parsed.settings.font_families.size() <= 16);
                    ok = true;
                }
            }
            else {
                auto &a = parsed.profiles.at(section.substr(8));
                if(key == "widget_dx") ok=number(value,a.widget_dx,-256,256);
                else if(key == "widget_dy") ok=number(value,a.widget_dy,-256,256);
                else if(key == "widget_dw") ok=number(value,a.widget_dw,-256,256);
                else if(key == "widget_dh") ok=number(value,a.widget_dh,-256,256);
                else if(key == "dx") ok = number(value, a.dx, -256, 256);
                else if(key == "dy") ok = number(value, a.dy, -256, 256);
                else if(key == "size_scale") ok = number(value, a.size_scale, 0.5, 2);
                else if(key == "weight") {
                    double weight;
                    ok = number(value, weight, 0, 900) && std::floor(weight) == weight && (weight == 0 || weight >= 100);
                    if(ok) a.weight = static_cast<int>(weight);
                }
                else if(key == "family") { ok = valid_family(value); if(ok) a.family = value; }
                else if(key == "manual") ok = boolean(value, a.manual);
                else if(key == "native_scale") ok = boolean(value,a.native_scale);
                else if(key == "mask" || key == "horizontal" || key == "vertical") {
                    double n=0; ok=number(value,n,key=="mask"?0:-1,key=="mask"?2047:2) && n==std::floor(n);
                    if(ok) { if(key=="mask") a.mask=static_cast<std::uint32_t>(n); else if(key=="horizontal") a.horizontal=static_cast<int>(n); else a.vertical=static_cast<int>(n); }
                }
                else if(key == "role") {
                    ok=value.size()<=256 && std::all_of(value.begin(),value.end(),[](unsigned char c){return c>=32&&c!=127&&c!='['&&c!=']';});
                    if(ok)a.role=value;
                }
                else if(key == "language" || key == "menu" || key == "widget") {
                    ok=metadata(value); if(ok) { if(key=="language") a.language=value; else if(key=="menu") a.menu=value; else a.widget=value; }
                }
            }
            if(!ok) return fail("unknown key or invalid value");
        }
        if(!version) { error = "Missing settings version=1, 2 or 3"; return false; }
        if(!valid_store(parsed, error)) return false;
        out = std::move(parsed);
        return true;
    }

    std::string serialize_profiles(const ProfileStore &store, std::string &error) {
        error.clear();
        if(!valid_store(store, error)) return {};
        std::ostringstream out;
        out.imbue(std::locale::classic());
        out << std::setprecision(17);
        const bool roles=std::any_of(store.profiles.begin(),store.profiles.end(),[](const auto &p){return !p.second.role.empty();});
        out << "; Chimera Restored per-menu-text calibration. Coordinates: virtual 480px.\n"
               "; Generated atomically; chimera.ini is never modified.\n[settings]\nversion=" << (roles?3:2) << '\n'
            << "enabled=" << store.settings.enabled << "\nautomatic=" << store.settings.automatic
            << "\nlanguage=" << store.settings.language << "\nfont_families=";
        for(std::size_t i = 0; i < store.settings.font_families.size(); ++i) {
            if(i) out << ';';
            out << store.settings.font_families[i];
        }
        out << '\n';
        for(const auto &entry : store.profiles) {
            const auto &a = entry.second;
            out << "\n[profile." << entry.first << "]\nmanual=" << a.manual << "\ndx=" << a.dx
                << "\ndy=" << a.dy << "\nsize_scale=" << a.size_scale << "\nweight=" << a.weight
                << "\nfamily=" << a.family << "\nwidget_dx=" << a.widget_dx << "\nwidget_dy=" << a.widget_dy
                << "\nwidget_dw=" << a.widget_dw << "\nwidget_dh=" << a.widget_dh << "\nmask=" << a.mask
                << "\nhorizontal=" << a.horizontal << "\nvertical=" << a.vertical
                << "\nlanguage=" << a.language << "\nmenu=" << a.menu << "\nwidget=" << a.widget << '\n';
            if(!a.role.empty()) out << "role=" << a.role << "\nnative_scale=" << a.native_scale << '\n';
        }
        auto result = out.str();
        if(result.size() > MAX_BYTES) { error = "Serialized profile file exceeds size limit"; return {}; }
        return result;
    }

    bool ProfileStore::load(const std::filesystem::path &path, std::string &error) {
        error.clear();
        std::error_code ec;
        auto exists = std::filesystem::exists(path, ec);
        if(ec) { error = "Cannot inspect profile: " + ec.message(); return false; }
        if(!exists) return true;
        auto size = std::filesystem::file_size(path, ec);
        if(ec || size > MAX_BYTES) { error = "Profile is unreadable or too large"; return false; }
        std::ifstream file(path, std::ios::binary);
        if(!file) { error = "Cannot open calibration profile"; return false; }
        std::string content(static_cast<std::size_t>(size), '\0');
        if(!content.empty()) file.read(content.data(), static_cast<std::streamsize>(content.size()));
        if(file.gcount() != static_cast<std::streamsize>(content.size()) || file.peek() != std::char_traits<char>::eof()) {
            error = "Profile changed or failed while reading";
            return false;
        }
        return parse_profiles(content, *this, error);
    }

    bool ProfileStore::save(const std::filesystem::path &path, std::string &error) const {
        auto content = serialize_profiles(*this, error);
        if(!error.empty()) return false;
        std::error_code ec;
        if(path.has_parent_path()) std::filesystem::create_directories(path.parent_path(), ec);
        if(ec) { error = "Cannot create calibration directory: " + ec.message(); return false; }
        // First role-aware save preserves the exact previous v2 file. The old
        // records remain in the store; migration never reinterprets their SIZE.
        const bool existing=std::filesystem::exists(path,ec);
        if(ec){error="Cannot inspect profile before migration: "+ec.message();return false;}
        if(content.find("version=3\n")!=std::string::npos && existing) {
            auto backup=path;backup+=".pre-role-v3";
            const bool backed_up=std::filesystem::exists(backup,ec);
            if(ec){error="Cannot inspect profile backup: "+ec.message();return false;}
            if(!backed_up) {
                std::filesystem::copy_file(path,backup,std::filesystem::copy_options::none,ec);
                if(ec) {error="Cannot preserve pre-role profile backup: "+ec.message();return false;}
            }
        }
        static std::atomic<unsigned long> counter{0};
        auto temp = path;
#ifdef _WIN32
        temp += ".tmp." + std::to_string(GetCurrentProcessId()) + "." + std::to_string(++counter);
        HANDLE file = CreateFileW(temp.c_str(), GENERIC_WRITE, 0, nullptr, CREATE_NEW, FILE_ATTRIBUTE_NORMAL, nullptr);
        if(file == INVALID_HANDLE_VALUE) { error = "Cannot create temporary profile (" + std::to_string(GetLastError()) + ")"; return false; }
        DWORD written = 0;
        bool ok = WriteFile(file, content.data(), static_cast<DWORD>(content.size()), &written, nullptr) &&
                  written == content.size() && FlushFileBuffers(file);
        CloseHandle(file);
        if(ok) ok = MoveFileExW(temp.c_str(), path.c_str(), MOVEFILE_REPLACE_EXISTING | MOVEFILE_WRITE_THROUGH) != 0;
        if(!ok) { auto code = GetLastError(); DeleteFileW(temp.c_str()); error = "Cannot atomically save profile (" + std::to_string(code) + ")"; }
#else
        temp += ".tmp." + std::to_string(getpid()) + "." + std::to_string(++counter);
        int file = ::open(temp.c_str(), O_WRONLY | O_CREAT | O_EXCL, 0600);
        if(file < 0) { error = "Cannot create temporary profile: " + std::string(std::strerror(errno)); return false; }
        bool ok = true;
        std::size_t pos = 0;
        while(pos < content.size()) {
            auto count = ::write(file, content.data() + pos, content.size() - pos);
            if(count < 0 && errno == EINTR) continue;
            if(count <= 0) { ok = false; break; }
            pos += static_cast<std::size_t>(count);
        }
        if(ok) ok = ::fsync(file) == 0;
        if(::close(file) != 0) ok = false;
        if(ok) ok = ::rename(temp.c_str(), path.c_str()) == 0;
        if(!ok) { error = "Cannot atomically save profile: " + std::string(std::strerror(errno)); ::unlink(temp.c_str()); }
#endif
        return ok;
    }
}
