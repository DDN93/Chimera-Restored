// SPDX-License-Identifier: GPL-3.0-only
// Discovery behavior adapted from Chimera Hybrid Map Downloader, Mark and Dark (MIT).
#include "html.hpp"
#include <algorithm>
#include <cctype>
#include <functional>
#include <map>
#include <set>
#include <stdexcept>
#include <string_view>
namespace ChimeraFallback {
namespace Html {
namespace {
constexpr std::size_t max_html = 4 * 1024 * 1024;
constexpr std::size_t max_links = 1024;
char lower_char(char c) { return c >= 'A' && c <= 'Z' ? char(c + 32) : c; }
std::string lower(std::string s) {
    for (auto &c : s)
        c = lower_char(c);
    return s;
}
bool space(char c) { return c == ' ' || c == '\t' || c == '\r' || c == '\n' || c == '\f'; }
std::string trim(const std::string &s) {
    auto a = s.find_first_not_of(" \t\r\n\f");
    if (a == std::string::npos)
        return {};
    return s.substr(a, s.find_last_not_of(" \t\r\n\f") - a + 1);
}
std::string collapse(const std::string &s) {
    std::string out;
    bool gap = false;
    for (char c : s) {
        if (space(c))
            gap = !out.empty();
        else {
            if (gap)
                out += ' ';
            out += c;
            gap = false;
        }
    }
    return out;
}
void utf8(std::string &out, unsigned c) {
    if (c == 0 || c > 0x10FFFF || (c >= 0xD800 && c <= 0xDFFF) || c < 0x20 || c == 0x7F)
        c = 0xFFFD;
    if (c == 160)
        c = 32;
    if (c < 128)
        out += char(c);
    else if (c < 2048) {
        out += char(0xC0 | (c >> 6));
        out += char(0x80 | (c & 63));
    } else if (c < 65536) {
        out += char(0xE0 | (c >> 12));
        out += char(0x80 | ((c >> 6) & 63));
        out += char(0x80 | (c & 63));
    } else {
        out += char(0xF0 | (c >> 18));
        out += char(0x80 | ((c >> 12) & 63));
        out += char(0x80 | ((c >> 6) & 63));
        out += char(0x80 | (c & 63));
    }
}
std::string unescape(const std::string &s) {
    static const std::map<std::string, unsigned> named = {
        {"amp", 38},     {"lt", 60},      {"gt", 62},      {"quot", 34},
        {"apos", 39},    {"nbsp", 32},    {"ndash", 8211}, {"mdash", 8212},
        {"rsquo", 8217}, {"lsquo", 8216}, {"hellip", 8230}};
    std::string out;
    out.reserve(s.size());
    for (std::size_t i = 0; i < s.size(); ++i) {
        if (s[i] != '&') {
            out += s[i];
            continue;
        }
        // Scan at most the maximum entity length. Searching the entire
        // remainder for every '&' makes an ampersand-only page quadratic.
        auto end = i + 1;
        const auto limit = std::min(s.size(), i + 17);
        while (end < limit && s[end] != ';')
            ++end;
        if (end == limit) {
            out += '&';
            continue;
        }
        auto entity = s.substr(i + 1, end - i - 1);
        unsigned value = 0;
        bool found = false;
        if (!entity.empty() && entity[0] == '#') {
            std::size_t p = 1;
            unsigned base = 10;
            if (p < entity.size() && (entity[p] == 'x' || entity[p] == 'X')) {
                base = 16;
                ++p;
            }
            found = p < entity.size();
            for (; p < entity.size(); ++p) {
                char c = lower_char(entity[p]);
                unsigned d = c >= '0' && c <= '9'   ? unsigned(c - '0')
                             : c >= 'a' && c <= 'f' ? unsigned(c - 'a' + 10)
                                                    : 100;
                if (d >= base || value > 0x10FFFF / base) {
                    found = false;
                    break;
                }
                value = value * base + d;
            }
        } else {
            auto it = named.find(entity);
            if (it != named.end()) {
                value = it->second;
                found = true;
            }
        }
        if (found) {
            utf8(out, value);
            i = end;
        } else
            out += '&';
    }
    return out;
}
struct Tag {
    std::string name;
    std::map<std::string, std::string> attrs;
    bool end = false, self = false;
};
std::string attr(const Tag &t, const char *key) {
    auto i = t.attrs.find(key);
    return i == t.attrs.end() ? std::string() : i->second;
}
bool ident(char c) {
    return std::isalnum(static_cast<unsigned char>(c)) || c == '-' || c == '_' || c == ':';
}
// Streaming bounded tokenizer: no regex engine, DOM recursion or script evaluation.
void parse(const std::string &html, const std::function<void(const Tag &)> &on_tag,
           const std::function<void(const std::string &)> &on_text) {
    if (html.size() > max_html)
        throw std::runtime_error("HTML exceeds 4 MiB parser limit");
    std::size_t pos = 0, count = 0;
    std::string hidden;
    while (pos < html.size()) {
        auto start = html.find('<', pos);
        if (start == std::string::npos) {
            if (hidden.empty())
                on_text(unescape(html.substr(pos)));
            break;
        }
        if (start > pos && hidden.empty())
            on_text(unescape(html.substr(pos, start - pos)));
        if (html.compare(start, 4, "<!--") == 0) {
            auto end = html.find("-->", start + 4);
            pos = end == std::string::npos ? html.size() : end + 3;
            continue;
        }
        std::size_t p = start + 1;
        Tag t;
        if (p < html.size() && html[p] == '/') {
            t.end = true;
            ++p;
        }
        while (p < html.size() && space(html[p]))
            ++p;
        auto name_start = p;
        while (p < html.size() && ident(html[p]))
            ++p;
        if (p == name_start) {
            pos = start + 1;
            if (hidden.empty())
                on_text("<");
            continue;
        }
        t.name = lower(html.substr(name_start, p - name_start));
        std::size_t attrs = 0;
        while (p < html.size() && html[p] != '>') {
            while (p < html.size() && space(html[p]))
                ++p;
            if (p >= html.size() || html[p] == '>')
                break;
            if (html[p] == '/') {
                t.self = true;
                ++p;
                continue;
            }
            auto key_start = p;
            while (p < html.size() && ident(html[p]))
                ++p;
            if (p == key_start) {
                ++p;
                continue;
            }
            std::string key = lower(html.substr(key_start, p - key_start));
            while (p < html.size() && space(html[p]))
                ++p;
            std::string value;
            if (p < html.size() && html[p] == '=') {
                ++p;
                while (p < html.size() && space(html[p]))
                    ++p;
                char quote = 0;
                if (p < html.size() && (html[p] == '\'' || html[p] == '"'))
                    quote = html[p++];
                auto val_start = p;
                if (quote)
                    while (p < html.size() && html[p] != quote)
                        ++p;
                else
                    while (p < html.size() && !space(html[p]) && html[p] != '>')
                        ++p;
                if (p - val_start > 16384)
                    throw std::runtime_error("HTML attribute exceeds parser limit");
                value = unescape(html.substr(val_start, p - val_start));
                if (quote && p < html.size())
                    ++p;
            }
            if (++attrs > 128)
                throw std::runtime_error("Too many HTML attributes");
            t.attrs.emplace(std::move(key), std::move(value));
        }
        if (p >= html.size())
            break;
        pos = p + 1;
        if (++count > 100000)
            throw std::runtime_error("Too many HTML tags");
        if (!hidden.empty()) {
            if (t.end && t.name == hidden)
                hidden.clear();
            continue;
        }
        if ((t.name == "script" || t.name == "style" || t.name == "template") && !t.end) {
            if (!t.self)
                hidden = t.name;
            continue;
        }
        on_tag(t);
    }
}
bool extension(const std::string &u) {
    auto s = lower(u.substr(0, u.find_first_of("?#")));
    return s.size() >= 4 &&
           (s.compare(s.size() - 4, 4, ".zip") == 0 || s.compare(s.size() - 4, 4, ".map") == 0);
}
std::string strip_fragment(std::string s) {
    auto p = s.find('#');
    if (p != std::string::npos)
        s.resize(p);
    return s;
}
std::string normalized_path(const std::string &path) {
    auto q = path.find('?');
    auto part = path.substr(0, q);
    auto query = q == std::string::npos ? std::string() : path.substr(q);
    std::vector<std::string> segments;
    std::size_t pos = 0;
    while (pos <= part.size()) {
        auto p = part.find('/', pos);
        if (p == std::string::npos)
            p = part.size();
        auto seg = part.substr(pos, p - pos);
        if (seg == "..") {
            if (!segments.empty())
                segments.pop_back();
        } else if (!seg.empty() && seg != ".")
            segments.push_back(seg);
        if (p == part.size())
            break;
        pos = p + 1;
    }
    std::string out = "/";
    for (std::size_t i = 0; i < segments.size(); ++i) {
        if (i)
            out += '/';
        out += segments[i];
    }
    if (part.size() > 1 && part.back() == '/' && out.back() != '/')
        out += '/';
    return out + query;
}
} // namespace
std::string normalized_key(const std::string &name) {
    std::string out;
    for (char c : name) {
        c = lower_char(c);
        if ((c >= 'a' && c <= 'z') || (c >= '0' && c <= '9'))
            out += c;
    }
    return out;
}
std::string host(const std::string &url) {
    auto scheme = url.find("://");
    if (scheme == std::string::npos)
        return {};
    auto proto = lower(url.substr(0, scheme));
    if (proto != "http" && proto != "https")
        return {};
    auto end = url.find_first_of("/?#", scheme + 3);
    auto authority =
        url.substr(scheme + 3, end == std::string::npos ? std::string::npos : end - scheme - 3);
    if (authority.empty() || authority.find('@') != std::string::npos ||
        authority.find('\\') != std::string::npos)
        return {};
    for (unsigned char c : authority)
        if (c <= 32 || c >= 127)
            return {};
    if (authority.front() == '[') {
        auto close = authority.find(']');
        return close == std::string::npos ? std::string() : lower(authority.substr(0, close + 1));
    }
    return lower(authority.substr(0, authority.find(':')));
}
std::string absolute_url(const std::string &base, const std::string &href) {
    auto ref = trim(href);
    if (ref.size() > 8192 || base.size() > 8192)
        return {};
    for (unsigned char c : ref)
        if (c < 32 || c == 127 || c == '\\')
            return {};
    ref = strip_fragment(ref);
    auto scheme = base.find("://");
    if (ref.find("://") != std::string::npos)
        return host(ref).empty() ? std::string() : ref;
    if (scheme == std::string::npos || host(base).empty())
        return {};
    if (ref.rfind("//", 0) == 0) {
        auto url = base.substr(0, scheme) + ":" + ref;
        return host(url).empty() ? std::string() : url;
    }
    // Reject schemes such as javascript:, data:, file: and drive-letter paths.
    auto colon = ref.find(':');
    auto slash = ref.find('/');
    if (colon != std::string::npos && (slash == std::string::npos || colon < slash))
        return {};
    auto end = base.find_first_of("/?#", scheme + 3);
    auto origin = base.substr(0, end);
    if (ref.empty())
        return strip_fragment(base);
    if (ref.front() == '?')
        return strip_fragment(base.substr(0, base.find('?'))) + ref;
    if (ref.front() == '/')
        return origin + normalized_path(ref);
    auto path = end == std::string::npos ? std::string("/") : base.substr(end);
    path = path.substr(0, path.find_first_of("?#"));
    if (path.empty() || path.front() != '/')
        path = "/";
    auto last = path.rfind('/');
    return origin + normalized_path(path.substr(0, last + 1) + ref);
}
std::string visible_text(const std::string &html) {
    std::string out;
    parse(
        html,
        [&](const Tag &t) {
            if (t.name == "br" || t.name == "p" || t.name == "div" || t.name == "li" ||
                t.name == "td" || t.name == "tr" || t.name == "h1" || t.name == "h2" ||
                t.name == "h3")
                out += ' ';
        },
        [&](const std::string &s) { out += s; });
    return collapse(out);
}
std::vector<Link> links(const std::string &base, const std::string &html) {
    std::vector<Link> out;
    std::string href, label;
    bool active = false;
    auto flush = [&]() {
        if (active && !href.empty() && out.size() < max_links) {
            auto url = absolute_url(base, href);
            if (!url.empty())
                out.push_back({std::move(url), collapse(label)});
        }
        active = false;
        href.clear();
        label.clear();
    };
    parse(
        html,
        [&](const Tag &t) {
            if (t.name == "a") {
                if (t.end)
                    flush();
                else {
                    flush();
                    active = true;
                    href = attr(t, "href");
                }
            } else if (active && (t.name == "br" || t.name == "p" || t.name == "div"))
                label += ' ';
        },
        [&](const std::string &s) {
            if (active && label.size() < 16384)
                label += s;
        });
    flush();
    return out;
}
std::vector<Action> download_actions(const std::string &base, const std::string &html) {
    std::vector<Action> out;
    for (const auto &link : links(base, html)) {
        auto hay = lower(link.url + " " + link.label);
        if (hay.find("download") != std::string::npos || hay.find("dl.cfm") != std::string::npos ||
            extension(link.url)) {
            out.push_back({"GET", link.url, {}});
            if (out.size() >= 64)
                break;
        }
    }
    Action form;
    bool active = false, button = false;
    std::string descriptor, button_name, button_value, button_text;
    auto finish_button = [&]() {
        if (button) {
            if (form.fields.size() < 64 && !button_name.empty())
                form.fields.emplace_back(button_name, button_value.empty() ? collapse(button_text)
                                                                           : button_value);
            descriptor += ' ' + button_text;
            button = false;
        }
    };
    auto flush = [&]() {
        finish_button();
        if (active && out.size() < 64) {
            auto d = lower(descriptor);
            if (d.find("download") != std::string::npos || d.find("dl.") != std::string::npos ||
                d.find("fid") != std::string::npos) {
                auto url = absolute_url(base, form.url);
                if (!url.empty() && (form.method == "GET" || form.method == "POST")) {
                    form.url = std::move(url);
                    out.push_back(form);
                }
            }
        }
        form = {};
        active = false;
        descriptor.clear();
    };
    parse(
        html,
        [&](const Tag &t) {
            if (t.name == "form") {
                if (t.end)
                    flush();
                else {
                    flush();
                    active = true;
                    form.method = lower(attr(t, "method")) == "post" ? "POST" : "GET";
                    form.url = attr(t, "action");
                    descriptor = form.url;
                }
            } else if (active && t.name == "input" && !t.end) {
                auto type = lower(attr(t, "type"));
                auto name = attr(t, "name"), value = attr(t, "value");
                if (!name.empty() && form.fields.size() < 64 &&
                    (type.empty() || type == "hidden" || type == "text" || type == "search" ||
                     type == "submit")) {
                    form.fields.emplace_back(name, value);
                    descriptor += ' ' + name + '=' + value;
                }
            } else if (active && t.name == "button") {
                if (t.end)
                    finish_button();
                else {
                    finish_button();
                    button = true;
                    button_name = attr(t, "name");
                    button_value = attr(t, "value");
                    button_text.clear();
                }
            }
        },
        [&](const std::string &s) {
            if (button && button_text.size() < 16384)
                button_text += s;
        });
    flush();
    std::vector<Action> unique;
    for (auto &a : out) {
        bool duplicate = false;
        for (const auto &b : unique)
            if (a.method == b.method && a.url == b.url && a.fields == b.fields) {
                duplicate = true;
                break;
            }
        if (!duplicate)
            unique.push_back(std::move(a));
    }
    return unique;
}
bool ce3_matches(const std::string &map, const std::string &html, const std::string &title) {
    auto requested = normalized_key(map);
    if (requested.empty())
        return false;
    auto text = visible_text(html);
    auto low = lower(text);
    auto pos = low.find("map name:");
    bool has_names = false;
    if (pos != std::string::npos) {
        pos += 9;
        auto end = text.size();
        for (const auto *boundary :
             {"size:", "based on:", "download:", "downloads:", "description:",
              "original release date:", "category:", "section:"}) {
            auto p = low.find(boundary, pos);
            if (p != std::string::npos && p < end)
                end = p;
        }
        end = std::min(end, pos + 700);
        auto field = text.substr(pos, end - pos);
        auto field_low = lower(field);
        std::size_t begin = 0;
        while (begin < field.size()) {
            auto ext = field_low.find(".map", begin);
            if (ext == std::string::npos)
                break;
            has_names = true;
            auto name = trim(field.substr(begin, ext - begin));
            while (!name.empty() && (name.front() == ',' || name.front() == ';' ||
                                     name.front() == '-' || space(name.front())))
                name.erase(name.begin());
            if (normalized_key(name) == requested)
                return true;
            begin = ext + 4;
            while (begin < field.size() &&
                   (space(field[begin]) || field[begin] == ',' || field[begin] == ';'))
                ++begin;
        }
    }
    return !has_names && normalized_key(title) == requested;
}
std::vector<Link> ce3_downloads(const std::string &base, const std::string &html,
                                const std::string &map) {
    std::vector<std::pair<int, Link>> ranked;
    std::set<std::string> seen;
    auto wanted = normalized_key(map);
    for (auto link : links(base, html)) {
        auto url = lower(link.url), label = lower(link.label), h = host(url);
        bool direct = extension(url), says = label.find("download") != std::string::npos;
        // Archive category navigation and WordPress sharing URLs are not file
        // actions; following them would spend the bounded request budget on
        // unrelated entries before reaching the real CE3 Download button.
        if (url.find("/category/") != std::string::npos ||
            url.find("?share=") != std::string::npos || url.find("&share=") != std::string::npos ||
            label == "map downloads" || label == "ce downloads")
            continue;
        const bool action_path = (url.find("download") != std::string::npos &&
                                  url.find("/downloads/") == std::string::npos);
        if (!(direct || says || action_path || url.find("/dl/") != std::string::npos ||
              h.rfind("dl.", 0) == 0))
            continue;
        auto page = strip_fragment(base), candidate = strip_fragment(link.url);
        while (!page.empty() && page.back() == '/')
            page.pop_back();
        while (!candidate.empty() && candidate.back() == '/')
            candidate.pop_back();
        if (candidate == page || !seen.insert(link.url).second)
            continue;
        int score =
            (direct ? 20 : 0) +
            (label == "download" ? 80
             : says              ? 30
                                 : 0) +
            (!wanted.empty() && normalized_key(link.label).find(wanted) != std::string::npos ? 100
                                                                                             : 0);
        ranked.emplace_back(score, std::move(link));
    }
    std::stable_sort(ranked.begin(), ranked.end(),
                     [](const auto &a, const auto &b) { return a.first > b.first; });
    std::vector<Link> out;
    for (auto &r : ranked) {
        out.push_back(std::move(r.second));
        if (out.size() >= 32)
            break;
    }
    return out;
}
std::vector<Link> halomaps_entries(const std::string &base, const std::string &html) {
    std::vector<Link> out;
    std::set<std::string> seen;
    for (auto link : links(base, html)) {
        auto url = lower(link.url);
        auto h = host(url);
        if (h != "halomaps.org" && h != "www.halomaps.org" && h != "hce.halomaps.org")
            continue;
        auto p = url.find("detail.cfm?fid=");
        if (p == std::string::npos)
            p = url.find("index.cfm?fid=");
        if (p == std::string::npos || link.label.empty())
            continue;
        p = url.find("fid=", p) + 4;
        auto end = p;
        while (end < url.size() && url[end] >= '0' && url[end] <= '9')
            ++end;
        if (end == p || end - p > 12 || (end < url.size() && url[end] != '&' && url[end] != '#'))
            continue;
        auto fid = url.substr(p, end - p);
        if (!seen.insert(fid).second)
            continue;
        out.push_back({"https://www.halomaps.org/hce/detail.cfm?fid=" + fid, link.label});
        if (out.size() >= 128)
            break;
    }
    return out;
}
} // namespace Html
} // namespace ChimeraFallback
