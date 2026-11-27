// SPDX-License-Identifier: GPL-3.0-only
#include "collections_catalog.hpp"
#include "fallback/payload.hpp"
#include "fallback/vendor/json.hpp"

#include <algorithm>
#include <charconv>
#include <initializer_list>
#include <set>
#include <stdexcept>
#include <utility>

namespace ChimeraCollections {
    namespace {
        using Json = nlohmann::json;
        constexpr std::size_t max_title_bytes = 160;
        constexpr unsigned maximum_json_depth = 8;
        constexpr unsigned maximum_json_events = 16384;

        void check_fields(const Json &object, std::initializer_list<std::string_view> allowed) {
            if (!object.is_object()) throw std::runtime_error("Expected a collections catalog object");
            for (auto member = object.begin(); member != object.end(); ++member) {
                if (std::find(allowed.begin(), allowed.end(), member.key()) == allowed.end())
                    throw std::runtime_error("Unknown field in collections catalog");
            }
        }

        std::string read_text(const Json &object, const char *key, std::size_t maximum) {
            const auto field = object.find(key);
            if (field == object.end() || !field->is_string()) throw std::runtime_error("Expected a text field in collections catalog");
            const auto &text = field->get_ref<const std::string &>();
            if (text.empty() || text.size() > maximum ||
                std::any_of(text.begin(), text.end(), [](unsigned char ch) { return ch < 32 || ch == 127; }))
                throw std::runtime_error("Empty, oversized or non-printable collections catalog text");
            return text;
        }

        constexpr char lowercase(char ch) noexcept {
            return ch >= 'A' && ch <= 'Z' ? static_cast<char>(ch - 'A' + 'a') : ch;
        }

        std::string collection_id(const Json &object) {
            auto id = read_text(object, "id", 31);
            std::transform(id.begin(), id.end(), id.begin(), lowercase);
            if (id == "halo-original" || !std::all_of(id.begin(), id.end(), [](char ch) {
                return (ch >= 'a' && ch <= 'z') || (ch >= '0' && ch <= '9') || ch == '-' || ch == '_';
            })) throw std::runtime_error("Invalid or reserved collection ID");
            return id;
        }

        Kind collection_kind(const Json &object) {
            const auto kind = read_text(object, "kind", 16);
            if (kind == "campaign") return Kind::campaign;
            if (kind == "firefight") return Kind::firefight;
            if (kind == "multiplayer") return Kind::multiplayer;
            throw std::runtime_error("Expected campaign, firefight or multiplayer collection kind");
        }

        Member parse_member(const Json &object) {
            check_fields(object, {"name", "title", "blake2b", "checksum"});
            Member member;
            member.name = ChimeraFallback::normalize_map_name(read_text(object, "name", 31));
            if (member.name.starts_with('.') || member.name.ends_with(".map") ||
                member.name == "ui" || member.name == "bitmaps" || member.name == "sounds" || member.name == "loc" ||
                member.name == "custom_bitmaps" || member.name == "custom_sounds" || member.name == "custom_loc")
                throw std::runtime_error("Collection members must be playable map basenames without .map");
            member.title = object.contains("title") ? read_text(object, "title", max_title_bytes) : member.name;
            member.blake2b = read_text(object, "blake2b", 64);
            std::transform(member.blake2b.begin(), member.blake2b.end(), member.blake2b.begin(), lowercase);
            if (member.blake2b.size() != 64 ||
                std::all_of(member.blake2b.begin(), member.blake2b.end(), [](char ch) { return ch == '0'; }) ||
                !std::all_of(member.blake2b.begin(), member.blake2b.end(), [](char ch) {
                    return (ch >= '0' && ch <= '9') || (ch >= 'a' && ch <= 'f');
                })) throw std::runtime_error("Expected a 64-digit BLAKE2b-256 identity");
            if (object.contains("checksum")) {
                const auto checksum = read_text(object, "checksum", 8);
                std::uint32_t value = 0;
                const auto end = checksum.data() + checksum.size();
                const auto result = std::from_chars(checksum.data(), end, value, 16);
                if (checksum.size() != 8 || result.ec != std::errc{} || result.ptr != end)
                    throw std::runtime_error("Expected an eight-digit hexadecimal map checksum");
                member.checksum = value;
            }
            return member;
        }
    }

    bool parse_catalog(std::string_view document, Catalog &out, std::string &error) {
        if (document.size() > max_document_bytes) {
            error = "Collections catalog exceeds 1 MiB";
            return false;
        }
        if (document.find('\0') != std::string_view::npos) {
            error = "Unexpected NUL byte in collection document";
            return false;
        }
        try {
            std::vector<std::set<std::string>> keys;
            unsigned events = 0;
            const auto root = Json::parse(document.begin(), document.end(), [&](int depth, Json::parse_event_t event, Json &value) {
                if (depth > static_cast<int>(maximum_json_depth) || ++events > maximum_json_events)
                    throw std::runtime_error("Collections catalog exceeds the JSON depth or event budget");
                switch (event) {
                    case Json::parse_event_t::object_start:
                        keys.emplace_back();
                        break;
                    case Json::parse_event_t::key:
                        if (!keys.back().insert(value.get_ref<const std::string &>()).second)
                            throw std::runtime_error("Duplicate field in collections catalog");
                        break;
                    case Json::parse_event_t::object_end:
                        keys.pop_back();
                        break;
                    default:
                        break;
                }
                return true;
            });
            check_fields(root, {"schema_version", "collections"});
            const auto &schema = root.at("schema_version");
            if (!schema.is_number_integer() || schema != 1) throw std::runtime_error("Unknown collections catalog schema version");
            const auto &groups = root.at("collections");
            if (!groups.is_array() || groups.size() > max_collections) throw std::runtime_error("Invalid collections array or collection limit exceeded");
            std::set<std::string> ids;
            std::size_t total = 0;
            Catalog parsed;
            for (const auto &group : groups) {
                check_fields(group, {"id", "title", "kind", "maps"});
                Collection collection{collection_id(group), read_text(group, "title", max_title_bytes), collection_kind(group), {}};
                if (!ids.insert(collection.id).second) throw std::runtime_error("Duplicate collection ID");
                const auto &maps = group.at("maps");
                if (!maps.is_array() || maps.empty() || maps.size() > max_collection_maps || maps.size() > max_total_maps - total)
                    throw std::runtime_error("Empty, invalid or oversized collection map list");
                total += maps.size();
                std::set<std::string> names;
                for (const auto &map : maps) {
                    auto member = parse_member(map);
                    if (!names.insert(member.name).second) throw std::runtime_error("Duplicate map basename in a collection");
                    collection.members.push_back(std::move(member));
                }
                parsed.collections.push_back(std::move(collection));
            }
            error.clear();
            out = std::move(parsed);
            return true;
        } catch (const Json::parse_error &failure) {
            error = "Invalid collections JSON near byte " + std::to_string(failure.byte);
        } catch (const Json::exception &) {
            error = "Missing or invalid collections catalog field";
        } catch (const std::runtime_error &failure) {
            error = failure.what();
        }
        return false;
    }
}
