// SPDX-License-Identifier: GPL-3.0-only

#include <fstream>
#include <windows.h>
#include <iostream>
#include <istream>
#include <locale>
#include <codecvt>
#include "ini.hpp"
#include "../command/command.hpp"
#include "../chimera.hpp"
#include "../output/error_box.hpp"
#include <cstring>
#include <stdexcept>

namespace Chimera {
    static std::locale locale;

    const char *Ini::get_value(const char *key) const noexcept {
        for(auto &i : this->p_values) {
            if(i.first == key) {
                return i.second.data();
            }
        }
        return nullptr;
    }

    std::optional<std::string> Ini::get_value_string(const char *key) const noexcept {
        const char *val = this->get_value(key);
        if (!val){
            return std::nullopt;
        }
        return std::string(val);
    }

    std::optional<bool> Ini::get_value_bool(const char *key) const noexcept {
        auto *v = this->get_value(key);
        if(!v) {
            return std::nullopt;
        }
        return STR_TO_BOOL(v);
    }

    std::optional<double> Ini::get_value_float(const char *key) const noexcept {
        auto *v = this->get_value(key);
        if(!v) {
            return std::nullopt;
        }
        try {
            return std::stod(v);
        }
        catch(std::exception &) {
            char error[512];
            std::snprintf(error, sizeof(error), "%s (=> %s) is not a valid real number", key, v);
            show_error_box("INI error", error);
            std::exit(136);
        }
    }

    std::optional<long> Ini::get_value_long(const char *key) const noexcept {
        auto *v = this->get_value(key);
        if(!v) {
            return std::nullopt;
        }
        try {
            return std::stol(v);
        }
        catch(std::exception &) {
            char error[512];
            std::snprintf(error, sizeof(error), "%s (=> %s) is not a valid integer or is out of range (%li - %li)", key, v, LONG_MIN, LONG_MAX);
            show_error_box("INI error", error);
            std::exit(136);
        }
    }

    std::optional<unsigned long long> Ini::get_value_size(const char *key) const noexcept {
        auto *v = this->get_value(key);
        if(!v) {
            return std::nullopt;
        }
        try {
            return std::stoull(v);
        }
        catch(std::exception &) {
            char error[512];
            std::snprintf(error, sizeof(error), "%s (=> %s) is not a valid integer or is out of range (0 - %llu)", key, v, ULONG_LONG_MAX);
            show_error_box("INI error", error);
            std::exit(136);
        }
    }

    void Ini::set_value(const char *key, const char *value) noexcept {
        for(auto &i : this->p_values) {
            if(i.first == key) {
                i.second = value;
                break;
            }
        }
        this->p_values.emplace_back(key, value);
    }

    void Ini::set_value(std::pair<std::string, std::string> key_value) noexcept {
        for(auto &i : this->p_values) {
            if(i.first == key_value.first) {
                i.second = std::move(key_value.second);
                break;
            }
        }
        this->p_values.emplace_back(key_value);
    }

    void Ini::delete_value(const char *key) noexcept {
        for(auto &i : this->p_values) {
            if(i.first == key) {
                this->p_values.erase(this->p_values.begin() + (&i - this->p_values.data()));
                break;
            }
        }
    }

    static std::pair<bool, bool> utf8_to_ansi(std::string& str) {
        if(str.length() == 0) {
            return { true, false };
        }

        // Get length and ensure input is valid UTF-8
        auto wcount = MultiByteToWideChar(CP_UTF8, MB_ERR_INVALID_CHARS, str.c_str(), str.length(), nullptr, 0);
        if(wcount == 0) {
            DWORD error = GetLastError();
            if(error == ERROR_NO_UNICODE_TRANSLATION) {
                return { false, false };
            }
            else {
                throw std::runtime_error("could not convert from UTF-8 because of some insane memes");
            }
        }

        // Must check for these before using WideCharToMultiByte()
        auto acp = GetACP();
        if(acp == CP_UTF7) {
            throw std::runtime_error("the system code page is UTF-7");
        }
        else if(acp == CP_UTF8) {
            return { true, false }; // "ansi" is UTF-8 so do nothing
        }

        // Covert UTF-8 to wide
        std::wstring wstr(wcount, 0);
        MultiByteToWideChar(CP_UTF8, 0, str.c_str(), str.length(), wstr.data(), wcount);

        // Convert wide to the system code page
        auto count = WideCharToMultiByte(CP_ACP, 0, wstr.c_str(), wstr.length(), nullptr, 0, nullptr, nullptr);
        std::string tmp(count, 0);
        BOOL defaulted;
        WideCharToMultiByte(CP_ACP, 0, wstr.c_str(), -1, tmp.data(), count, nullptr, &defaulted);
        str.swap(tmp);

        return { true, defaulted };
    }

    // Category fonts are consumed by the UTF-16 D3DX renderer. Preserve those
    // six family values as UTF-8, including names outside the process ACP.
    // Every other INI value keeps the existing ANSI conversion/error policy.
    static bool category_family_uses_utf8(const std::string &key) {
        auto normalized = key;
        for(auto &c : normalized) {
            if(c >= 'A' && c <= 'Z') c = static_cast<char>(c + ('a' - 'A'));
        }
        const auto dot = normalized.find('.');
        if(dot == std::string::npos) return false;
        auto trim = [](std::string value) {
            const auto first = value.find_first_not_of(" \t");
            if(first == std::string::npos) return std::string();
            return value.substr(first, value.find_last_not_of(" \t") - first + 1);
        };
        normalized = trim(normalized.substr(0, dot)) + "." + trim(normalized.substr(dot + 1));
        for(const char *category : {"system", "large", "small", "smaller", "ticker", "console"}) {
            if(normalized == std::string("font_override.") + category + "_font_family") return true;
        }
        return false;
    }

    static std::pair<bool, bool> validate_category_family_utf8(const std::string &value) {
        if(value.empty()) return { true, false };
        const auto count = MultiByteToWideChar(CP_UTF8, MB_ERR_INVALID_CHARS, value.data(),
                                               static_cast<int>(value.size()), nullptr, 0);
        return { count > 0, false };
    }

    // Returns false on error, a key/value pair, or true to do nothing
    static std::variant<std::pair<std::string, std::string>, bool> digest_line(const char *data, const char **new_offset, std::string &current_group, std::size_t line_number) {
        // Determine how big the line is
        std::size_t line_length = 0;
        bool non_whitespace = false;
        std::size_t equals_offset = 0;
        std::size_t right_square_bracket_offset = 0;
        while(data[line_length] && data[line_length] != '\r' && data[line_length] != '\n') {
            if(!non_whitespace && data[line_length] != ' ' && data[line_length] != '\t') {
                non_whitespace = true;
            }
            if(!equals_offset && data[line_length] == '=') {
                equals_offset = line_length;
            }
            if(!right_square_bracket_offset && data[line_length] == ']') {
                right_square_bracket_offset = line_length;
            }
            line_length++;
        }

        // Set new_offset, making sure it doesn't start on a line break
        if(new_offset) {
            *new_offset = data + line_length;
            while(**new_offset == '\r' || **new_offset == '\n') {
                (*new_offset)++;
            }
        }

        // If there's nothing here, bail
        if(!non_whitespace) {
            return true;
        }

        // If we are starting on a comma, bail
        if(*data == ';') {
            return true;
        }

        auto show_error = [&line_number, &data]() {
            // We can't feasibly continue from this without causing undefined behavior. Abort the process after showing an error message.
            char error[1024];
            std::snprintf(error, sizeof(error), "chimera.INI error (line #%zu):\n\n%s\n\nThis line could not be parsed.\n", line_number, data);
            show_error_box("INI error", error);
            std::exit(136);
        };

        // Check if we're in a group
        if(*data == '[') {
            if(right_square_bracket_offset == 0) {
                show_error();
                return false;
            }
            else {
                current_group = std::string(data + 1, right_square_bracket_offset - 1);
                return true;
            }
        }

        // Check if we have a key value
        if(equals_offset) {
            std::string key;
            std::string value;
            if(current_group.size() == 0) {
                key = std::string(data, equals_offset);
            }
            else {
                key = current_group + "." + std::string(data, equals_offset);
            }

            // Get the value and decode it
            value = std::string(data + equals_offset + 1, line_length - equals_offset - 1);
            auto [decoded, defaulted] = category_family_uses_utf8(key)
                ? validate_category_family_utf8(value) : utf8_to_ansi(value);
            if(!decoded) {
                show_error_box("INI error", (std::string() + "Failed to decode value of '" + key + "' in chimera.ini.\n\nMake sure the file is encoded using UTF-8.").data());
                std::exit(136);
            }
            if(defaulted){
                show_error_box("INI error", (std::string() + "Invalid character in the value of '" + key + "' in chimera.ini:\n\n" + value + "\n\nOnly characters your system can encode in ANSI are valid.").data());
                std::exit(136);
            }

            return std::pair(key, value);
        }

        show_error();
        return false;
    }

    Ini::Ini(const char *path) {
        std::ifstream stream(path);
        this->load_from_stream(stream);
    }

    Ini::Ini(std::istream &stream) {
        this->load_from_stream(stream);
    }

    void Ini::load_from_stream(std::istream &stream) {
        try {
            locale = std::locale("");
        }
        catch(std::exception &e) {
            std::fprintf(stderr, "Failed to use default locale - %s\n", e.what());
        }

        std::string group;
        std::string line;
        std::size_t no = 0;

        if(!stream.good()) {
            show_error_box("INI error", "chimera.ini could not be opened.\n\nMake sure it exists and you have permission to it.");
            std::exit(1);
        }

        while(std::getline(stream, line)) {
            // Notepad may add a UTF-8 BOM when users edit/reload chimera.ini.
            // Only the first line may carry this file-encoding marker.
            if(no == 0 && line.compare(0, 3, "\xef\xbb\xbf") == 0) line.erase(0, 3);
            auto result = digest_line(line.data(), nullptr, group, ++no);
            if(result.index() == 0) {
                this->set_value(std::move(std::get<0>(result)));
            }
            else if(std::get<1>(result) == false) {
                this->p_values.clear();
                return;
            }
        }
    }
}
