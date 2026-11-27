// SPDX-License-Identifier: GPL-3.0-only
// Native adaptation of provider discovery from Mark/Dark's MIT-licensed
// Chimera Hybrid Map Downloader. See accompanying MIT attribution/license.
#include "engine.hpp"
#include "index.hpp"
#include "payload.hpp"
#include "html.hpp"
#include "diagnostics.hpp"
#include "vendor/json.hpp"
#define CURL_STATICLIB
#include <curl/curl.h>
#include <algorithm>
#include <array>
#include <chrono>
#include <cstdio>
#include <filesystem>
#include <fstream>
#include <memory>
#include <mutex>
#include <set>
#include <sstream>
#include <stdexcept>
#include <thread>
#include <deque>
#include <cctype>
#include <limits>
#include <cerrno>
#ifdef _WIN32
#include <io.h>
#include <fcntl.h>
#include <sys/stat.h>
#else
#include <fcntl.h>
#include <unistd.h>
#endif
namespace ChimeraFallback {
namespace {
using Clock = std::chrono::steady_clock;
using json = nlohmann::json;
json parse_json(const std::string &text) {
    return json::parse(text, [](int depth, json::parse_event_t, json &) {
        if (depth > 32)
            throw std::runtime_error("JSON nesting exceeds limit");
        return true;
    });
}
namespace fs = std::filesystem;
std::string lower(std::string s) {
    for (char &c : s)
        if (c >= 'A' && c <= 'Z')
            c += 32;
    return s;
}
std::string trim(std::string s) {
    auto a = s.find_first_not_of(" \r\n\t");
    if (a == s.npos)
        return {};
    return s.substr(a, s.find_last_not_of(" \r\n\t") - a + 1);
}
std::vector<std::string> split(const std::string &s, char separator = ',') {
    std::vector<std::string> out;
    std::stringstream ss(s);
    std::string x;
    while (std::getline(ss, x, separator))
        if (!(x = trim(x)).empty())
            out.push_back(x);
    return out;
}
std::string encode(const std::string &s) {
    std::string r;
    const char *h = "0123456789ABCDEF";
    for (unsigned char c : s) {
        if ((c >= 'a' && c <= 'z') || (c >= 'A' && c <= 'Z') || (c >= '0' && c <= '9') ||
            c == '-' || c == '_' || c == '.' || c == '~')
            r += char(c);
        else {
            r += '%';
            r += h[c >> 4];
            r += h[c & 15];
        }
    }
    return r;
}
std::string form(const std::vector<std::pair<std::string, std::string>> &f) {
    std::string r;
    for (auto &p : f) {
        if (!r.empty())
            r += '&';
        r += encode(p.first) + '=' + encode(p.second);
    }
    return r;
}
std::string read_small(const fs::path &p, std::uintmax_t max = 4 * 1024 * 1024) {
    if (!fs::is_regular_file(p) || fs::file_size(p) > max)
        throw std::runtime_error("File absent or exceeds metadata limit");
    std::ifstream in(p, std::ios::binary);
    return std::string(std::istreambuf_iterator<char>(in), {});
}
struct Config {
    bool enabled = true, logging = true, allow_http = true;
    long connect = 12, stall = 15, transfer = 300, request = 360, search = 20, retries = 1;
    Limits limits;
    std::vector<std::string> sources = {"halonet_zip", "ce3", "halomaps"};
};
Config load_config(const fs::path &dir) {
    Config c;
    const auto p = dir / "map_fallback.ini";
    if (!fs::exists(p))
        return c;
    auto text = read_small(p, 64 * 1024);
    std::istringstream in(text);
    std::string line;
    auto number = [](const std::string &v, long low, long high) {
        std::size_t n = 0;
        long x = std::stol(v, &n);
        if (n != v.size() || x < low || x > high)
            throw std::runtime_error("Invalid numeric fallback configuration");
        return x;
    };
    while (std::getline(in, line)) {
        line = trim(line);
        if (line.empty() || line[0] == ';' || line[0] == '#' || line[0] == '[')
            continue;
        auto eq = line.find('=');
        if (eq == line.npos)
            throw std::runtime_error("Invalid fallback configuration line");
        auto k = lower(trim(line.substr(0, eq))), v = trim(line.substr(eq + 1));
        auto end = v.find_first_of(";#");
        if (end != v.npos)
            v = trim(v.substr(0, end));
        if (k == "enabled")
            c.enabled = number(v, 0, 1);
        else if (k == "logging")
            c.logging = number(v, 0, 1);
        else if (k == "allow_http")
            c.allow_http = number(v, 0, 1);
        else if (k == "connect_timeout_seconds")
            c.connect = number(v, 1, 60);
        else if (k == "stall_timeout_seconds")
            c.stall = number(v, 1, 120);
        else if (k == "transfer_timeout_seconds")
            c.transfer = number(v, 5, 1800);
        else if (k == "request_timeout_seconds")
            c.request = number(v, 10, 3600);
        else if (k == "search_timeout_seconds")
            c.search = number(v, 2, 120);
        else if (k == "retries")
            c.retries = number(v, 0, 2);
        else if (k == "max_download_mib")
            c.limits.max_download_bytes = std::uint64_t(number(v, 1, 1024)) * 1024 * 1024;
        else if (k == "max_map_mib")
            c.limits.max_map_bytes = std::uint64_t(number(v, 1, 1024)) * 1024 * 1024;
        else if (k == "sources") {
            c.sources = split(lower(v));
            std::set<std::string> seen;
            for (auto &x : c.sources)
                if ((x != "halonet_zip" && x != "ce3" && x != "halomaps") || !seen.insert(x).second)
                    throw std::runtime_error("Invalid or duplicate fallback source");
        }
    }
    return c;
}
struct HttpError : std::runtime_error {
    long status;
    CURLcode code;
    HttpError(const std::string &s, long status = 0, CURLcode code = CURLE_OK)
        : std::runtime_error(s), status(status), code(code) {}
};
struct Response {
    long status = 0;
    std::string text, type, url;
};
bool provider_host(const std::string &, const std::string &);
bool known_download(const std::string &);
std::FILE *exclusive_file(const fs::path &path) {
#ifdef _WIN32
    int fd = _wopen(path.c_str(), _O_WRONLY | _O_CREAT | _O_EXCL | _O_BINARY, _S_IREAD | _S_IWRITE);
    if (fd < 0)
        return nullptr;
    auto *f = _fdopen(fd, "wb");
    if (!f)
        _close(fd);
    return f;
#else
    int fd = open(path.c_str(), O_WRONLY | O_CREAT | O_EXCL | O_CLOEXEC, 0600);
    if (fd < 0)
        return nullptr;
    auto *f = fdopen(fd, "wb");
    if (!f)
        close(fd);
    return f;
#endif
}
std::FILE *append_file(const fs::path &path) {
#ifdef _WIN32
    int fd = _wopen(path.c_str(), _O_WRONLY | _O_APPEND | _O_BINARY);
    if (fd < 0)
        return nullptr;
    auto *f = _fdopen(fd, "ab");
    if (!f)
        _close(fd);
    return f;
#else
    int fd = open(path.c_str(), O_WRONLY | O_APPEND | O_CLOEXEC | O_NOFOLLOW);
    if (fd < 0)
        return nullptr;
    auto *f = fdopen(fd, "ab");
    if (!f)
        close(fd);
    return f;
#endif
}
void append_log(const std::string &directory,const std::string &map,const std::string &source,const std::string &message) noexcept {
        try {
            static std::mutex lock;
            std::lock_guard<std::mutex> guard(lock);
            auto p = fs::path(directory) / "map_fallback.log";
            if (fs::exists(p) && fs::file_size(p) > 2 * 1024 * 1024) {
                std::error_code ec;
                fs::remove(p.string() + ".1", ec);
                fs::rename(p, p.string() + ".1", ec);
            }
            std::ofstream out(p, std::ios::app);
            out << "["
                << std::chrono::duration_cast<std::chrono::seconds>(
                       std::chrono::system_clock::now().time_since_epoch())
                       .count()
                << "] " << diagnostic_line(map) << " | " << diagnostic_line(source) << " | " << diagnostic_line(message) << '\n';
        } catch (...) {
        }
    }

struct Session {
    const Request &request;
    std::atomic_bool &cancel;
    const ProgressCallback &callback;
    Config cfg;
    Clock::time_point deadline;
    CURL *easy = nullptr;
    CURLM *multi = nullptr;
    std::string source;
    fs::path transfer_path;
    Progress progress;
    Clock::time_point started, last_emit;
    std::FILE *sink = nullptr;
    std::string memory;
    std::uint64_t bytes = 0, cap = 0;
    std::size_t header_bytes = 0;
    std::string content_type, location, etag, last_modified, accept_ranges, content_range;
    std::string resume_validator;
    bool resume_uses_etag = false;
    std::uint64_t resume_offset = 0, range_total = 0;
    long response_status = 0;
    bool file_mode = false, headers_ready = false, write_failed = false;
    const char *io_reason="";
    int io_errno=0;
    curl_slist *request_headers = nullptr;
    Session(const Request &r, std::atomic_bool &cancel, const ProgressCallback &callback)
        : request(r), cancel(cancel), callback(callback), cfg(load_config(r.config_directory)),
          deadline(Clock::now() + std::chrono::seconds(cfg.request)) {
        static std::once_flag init;
        static CURLcode code;
        std::call_once(init, [] { code = curl_global_init(CURL_GLOBAL_DEFAULT); });
        if (code != CURLE_OK)
            throw std::runtime_error("Cannot initialize HTTP library");
        easy = curl_easy_init();
        multi = curl_multi_init();
        if (!easy || !multi) {
            if (easy)
                curl_easy_cleanup(easy);
            if (multi)
                curl_multi_cleanup(multi);
            throw std::runtime_error("Cannot allocate HTTP session");
        }
        static std::atomic_uint counter{0};
        transfer_path = fs::path(r.output_path).string() + ".transfer-" +
                        std::to_string(Clock::now().time_since_epoch().count()) + "-" +
                        std::to_string(counter++);
    }
    ~Session() {
        if (request_headers)
            curl_slist_free_all(request_headers);
        if (sink)
            std::fclose(sink);
        if (multi)
            curl_multi_cleanup(multi);
        if (easy)
            curl_easy_cleanup(easy);
        std::error_code ec;
        fs::remove(transfer_path, ec);
    }
    bool stopped() const {
        return cancel.load(std::memory_order_relaxed) || Clock::now() >= deadline;
    }
    void check() const {
        if (cancel.load(std::memory_order_relaxed))
            throw std::runtime_error("Canceled");
        if (Clock::now() >= deadline)
            throw std::runtime_error("Overall download deadline exceeded");
    }
    void log(const std::string &message) {
        if(cfg.logging)append_log(request.config_directory,request.map,source,message);
    }
    void notify(const std::string &message) {
        progress.source = source;
        progress.message = message;
        progress.downloaded = progress.total = 0;
        progress.bytes_per_second = 0;
        emit();
        log(message);
    }
    void emit() noexcept {
        try {
            if (callback)
                callback(progress);
        } catch (...) {
        }
    }
    static size_t write(char *ptr, size_t size, size_t count, void *data) noexcept {
        auto &s = *static_cast<Session *>(data);
        try {
            if (count && size > std::numeric_limits<size_t>::max() / count)
                return 0;
            size_t n = size * count;
            if (s.stopped() || n > s.cap - s.bytes) {
                s.io_reason=s.stopped()?"canceled_or_deadline":"download_size_limit";
                s.write_failed = true;
                return 0;
            }
            if (s.file_mode && !s.sink) {
                if (n > 4 * 1024 * 1024 - s.bytes) {
                    s.io_reason="metadata_size_limit";
                    return 0;
                }
                s.bytes += n;
                return n;
            }
            if (s.sink) {
                if (std::fwrite(ptr, 1, n, s.sink) != n) {
                    s.io_reason="temporary_file_write";s.io_errno=errno;
                    s.write_failed = true;
                    return 0;
                }
            } else
                s.memory.append(ptr, n);
            s.bytes += n;
            return n;
        } catch (...) {
            s.io_reason="write_callback_exception";
            s.write_failed = true;
            return 0;
        }
    }
    static size_t header(char *ptr, size_t size, size_t count, void *data) noexcept {
        auto &s = *static_cast<Session *>(data);
        try {
            if (count && size > std::numeric_limits<size_t>::max() / count)
                return 0;
            size_t n = size * count;
            if (n > 65536 - s.header_bytes) {
                s.io_reason="header_size_limit";
                return 0;
            }
            s.header_bytes += n;
            if (s.headers_ready)
                return n; // Ignore HTTP trailers: they cannot reopen or mutate a payload.
            std::string line(ptr, n);
            auto at = line.find(':');
            if (line.rfind("HTTP/", 0) == 0) {
                auto space = line.find(' ');
                if (space == line.npos)
                    return 0;
                s.response_status = std::stol(line.substr(space + 1, 3));
                s.content_type.clear();
                s.location.clear();
                s.etag.clear();
                s.last_modified.clear();
                s.accept_ranges.clear();
                s.content_range.clear();
            } else if (at != line.npos) {
                auto key = lower(trim(line.substr(0, at))), value = trim(line.substr(at + 1));
                if (key == "content-type")
                    s.content_type = lower(value);
                else if (key == "location")
                    s.location = value;
                else if (key == "etag")
                    s.etag = value;
                else if (key == "last-modified")
                    s.last_modified = value;
                else if (key == "accept-ranges")
                    s.accept_ranges = lower(value);
                else if (key == "content-range")
                    s.content_range = lower(value);
                else if (key == "content-encoding" && lower(value) != "identity" && !value.empty()) {
                    s.io_reason="unexpected_content_encoding";
                    return 0;
                }
            }
            if (trim(line).empty() && s.response_status >= 200) {
                if (s.file_mode && s.response_status >= 200 && s.response_status < 300) {
                    if (s.resume_offset && s.response_status == 206) {
                        if ((s.resume_uses_etag ? s.etag : s.last_modified) != s.resume_validator) {
                            s.io_reason="resume_validator_mismatch";
                            return 0;
                        }
                        unsigned long long first = 0, last = 0, total = 0;
                        int consumed = 0;
                        if (std::sscanf(s.content_range.c_str(), "bytes %llu-%llu/%llu%n", &first,
                                        &last, &total, &consumed) != 3 ||
                            std::size_t(consumed) != s.content_range.size() ||
                            first != s.resume_offset || last < first || total == 0 ||
                            last != total - 1 || total > s.cap) {
                            s.io_reason="invalid_content_range";
                            return 0;
                        }
                        s.range_total = total;
                        s.sink = append_file(s.transfer_path);
                        s.bytes = s.resume_offset;
                    } else if (s.response_status == 200) {
                        // If Range is ignored or validator changed, discard partial before body.
                        std::error_code ec;
                        fs::remove(s.transfer_path, ec);
                        s.resume_offset = 0;
                        s.range_total = 0;
                        s.bytes = 0;
                        s.sink = exclusive_file(s.transfer_path);
                    } else {
                        s.io_reason="unsolicited_partial_or_unsupported_status";
                        return 0; // Unsolicited partial content or other 2xx is not a full map.
                    }
                    if (!s.sink) {
                        s.io_reason="temporary_file_open";s.io_errno=errno;
                        return 0;
                    }
                }
                s.headers_ready = true;
            }
            return n;
        } catch (...) {
            s.io_reason="header_callback_exception";
            return 0;
        }
    }
    static int xfer(void *data, curl_off_t total, curl_off_t now, curl_off_t, curl_off_t) noexcept {
        auto &s = *static_cast<Session *>(data);
        if (s.stopped())
            return 1;
        if (total > 0 && (std::uint64_t(total) > s.cap - s.resume_offset)) {
            s.io_reason="content_length_limit";
            return 1;
        }
        auto t = Clock::now();
        if (t - s.last_emit >= std::chrono::milliseconds(150)) {
            s.progress.downloaded = s.resume_offset + (now > 0 ? now : 0);
            s.progress.total = total > 0 ? s.resume_offset + total : 0;
            auto elapsed = std::chrono::duration<double>(t - s.started).count();
            s.progress.bytes_per_second = elapsed > 0 ? (now > 0 ? now : 0) / elapsed : 0;
            s.progress.source = s.source;
            s.progress.message = "Downloading";
            s.emit();
            s.last_emit = t;
        }
        return 0;
    }
    Response fetch(const std::string &url, bool file = false, long seconds = 0,
                   const std::string &method = "GET", const std::string &body = "",
                   const std::string &referer = "", std::uint64_t offset = 0,
                   const std::string &validator = "", bool validator_etag = false,
                   unsigned redirects = 0, Clock::time_point fetch_end = Clock::time_point::max()) {
        check();
        auto lowered = lower(url);
        if (url.size() > 8192 || (lowered.rfind("https://", 0) != 0 &&
                                  (lowered.rfind("http://", 0) != 0 || !cfg.allow_http)))
            throw HttpError("URL protocol not permitted");
        if (url.find_first_of("\r\n") != url.npos)
            throw HttpError("Unsafe URL");
        if (sink) {
            std::fclose(sink);
            sink = nullptr;
        }
        if (request_headers) {
            curl_slist_free_all(request_headers);
            request_headers = nullptr;
        }
        memory.clear();
        bytes = header_bytes = 0;
        content_type.clear();
        location.clear();
        etag.clear();
        last_modified.clear();
        accept_ranges.clear();
        content_range.clear();
        write_failed = false;
        io_reason="";io_errno=0;
        headers_ready = false;
        response_status = 0;
        range_total = 0;
        file_mode = file;
        resume_offset = offset;
        resume_validator = validator;
        resume_uses_etag = validator_etag;
        cap = file ? cfg.limits.max_download_bytes : 4 * 1024 * 1024;
        if (file && !offset) {
            std::error_code ec;
            fs::remove(transfer_path, ec);
        }
        if (redirects == 0)
            fetch_end = std::min(
                deadline, Clock::now() + std::chrono::seconds(seconds ? seconds : cfg.transfer));
        auto remaining = std::chrono::duration_cast<std::chrono::milliseconds>(
                             std::min(deadline, fetch_end) - Clock::now())
                             .count();
        long budget = static_cast<long>(remaining);
        if (budget <= 0)
            throw HttpError("Request deadline exceeded");
        curl_easy_reset(easy);
        std::array<char,CURL_ERROR_SIZE> error_buffer{};
        curl_easy_setopt(easy,CURLOPT_ERRORBUFFER,error_buffer.data());
        curl_easy_setopt(easy, CURLOPT_URL, url.c_str());
        curl_easy_setopt(easy, CURLOPT_USERAGENT,
                         "ChimeraMapFallback/0.1 (Halo Custom Edition Restored)");
        curl_easy_setopt(easy, CURLOPT_COOKIEFILE, "");
        curl_easy_setopt(easy, CURLOPT_PROTOCOLS_STR, cfg.allow_http ? "http,https" : "https");
        curl_easy_setopt(easy, CURLOPT_REDIR_PROTOCOLS_STR,
                         lowered.rfind("https://", 0) == 0
                             ? "https"
                             : (cfg.allow_http ? "http,https" : "https"));
        curl_easy_setopt(easy, CURLOPT_SUPPRESS_CONNECT_HEADERS, 1L);
        curl_easy_setopt(easy, CURLOPT_FOLLOWLOCATION, 0L);
        curl_easy_setopt(easy, CURLOPT_MAXREDIRS, 5L);
        curl_easy_setopt(easy, CURLOPT_SSL_VERIFYPEER, 1L);
        curl_easy_setopt(easy, CURLOPT_SSL_VERIFYHOST, 2L);
        curl_easy_setopt(easy, CURLOPT_FAILONERROR, 1L);
        curl_easy_setopt(easy, CURLOPT_NOSIGNAL, 1L);
        curl_easy_setopt(easy, CURLOPT_CONNECTTIMEOUT_MS,
                         std::min<long>(budget, cfg.connect * 1000));
        curl_easy_setopt(easy, CURLOPT_TIMEOUT_MS, budget);
        curl_easy_setopt(easy, CURLOPT_LOW_SPEED_LIMIT, 1L);
        curl_easy_setopt(easy, CURLOPT_LOW_SPEED_TIME, cfg.stall);
        curl_easy_setopt(easy, CURLOPT_MAXFILESIZE_LARGE, static_cast<curl_off_t>(cap));
        curl_easy_setopt(easy, CURLOPT_WRITEFUNCTION, &write);
        curl_easy_setopt(easy, CURLOPT_WRITEDATA, this);
        curl_easy_setopt(easy, CURLOPT_HEADERFUNCTION, &header);
        curl_easy_setopt(easy, CURLOPT_HEADERDATA, this);
        curl_easy_setopt(easy, CURLOPT_XFERINFOFUNCTION, &xfer);
        curl_easy_setopt(easy, CURLOPT_XFERINFODATA, this);
        curl_easy_setopt(easy, CURLOPT_NOPROGRESS, 0L);
        curl_easy_setopt(easy, CURLOPT_ACCEPT_ENCODING, "identity");
        curl_easy_setopt(easy, CURLOPT_HTTP_CONTENT_DECODING, 0L);
        if (!referer.empty())
            curl_easy_setopt(easy, CURLOPT_REFERER, referer.c_str());
        if (method == "POST") {
            curl_easy_setopt(easy, CURLOPT_POST, 1L);
            curl_easy_setopt(easy, CURLOPT_POSTFIELDS, body.c_str());
            curl_easy_setopt(easy, CURLOPT_POSTFIELDSIZE_LARGE,
                             static_cast<curl_off_t>(body.size()));
        }
        if (offset) {
            std::string range = std::to_string(offset) + "-";
            curl_easy_setopt(easy, CURLOPT_RANGE, range.c_str());
            std::string condition = "If-Range: " + validator;
            request_headers = curl_slist_append(nullptr, condition.c_str());
            if (!request_headers)
                throw HttpError("Cannot allocate resume header");
            curl_easy_setopt(easy, CURLOPT_HTTPHEADER, request_headers);
        }
        started = last_emit = Clock::now();
        log("HTTP_BEGIN method="+method+" url="+diagnostic_url(url)+" redirect="+std::to_string(redirects)+
            " offset="+std::to_string(offset)+" budget_ms="+std::to_string(budget));
        CURLcode result = CURLE_FAILED_INIT;
        int running = 0;
        CURLMcode mc = curl_multi_add_handle(multi, easy);
        bool added = mc == CURLM_OK;
        if (added) {
            do {
                mc = curl_multi_perform(multi, &running);
                if (mc != CURLM_OK || !running || stopped())
                    break;
                int events = 0;
                mc = curl_multi_poll(multi, nullptr, 0, 100, &events);
            } while (mc == CURLM_OK);
            int left = 0;
            while (auto msg = curl_multi_info_read(multi, &left))
                if (msg->msg == CURLMSG_DONE)
                    result = msg->data.result;
            curl_multi_remove_handle(multi, easy);
        }
        if (sink) {
            if (std::fclose(sink) != 0) {
                io_reason="temporary_file_close";io_errno=errno;
                write_failed = true;
            }
            sink = nullptr;
        }
        Response r;
        curl_easy_getinfo(easy, CURLINFO_RESPONSE_CODE, &r.status);
        char *final = nullptr;
        curl_easy_getinfo(easy, CURLINFO_EFFECTIVE_URL, &final);
        r.url = final ? final : url;
        r.type = content_type;
        r.text = std::move(memory);
        curl_off_t lookup=0,connect=0,tls=0,first_byte=0,total_time=0,declared_length=-1;
        long os_error=0;
        curl_easy_getinfo(easy,CURLINFO_NAMELOOKUP_TIME_T,&lookup);
        curl_easy_getinfo(easy,CURLINFO_CONNECT_TIME_T,&connect);
        curl_easy_getinfo(easy,CURLINFO_APPCONNECT_TIME_T,&tls);
        curl_easy_getinfo(easy,CURLINFO_STARTTRANSFER_TIME_T,&first_byte);
        curl_easy_getinfo(easy,CURLINFO_TOTAL_TIME_T,&total_time);
        curl_easy_getinfo(easy,CURLINFO_CONTENT_LENGTH_DOWNLOAD_T,&declared_length);
        curl_easy_getinfo(easy,CURLINFO_OS_ERRNO,&os_error);
        const std::string outcome=cancel.load()?"canceled":Clock::now()>=deadline?"overall_deadline":
            *io_reason?io_reason:r.status==404?"not_found":r.status==410?"gone":
            result==CURLE_OPERATION_TIMEDOUT?"timeout":result==CURLE_COULDNT_RESOLVE_HOST?"dns":
            result==CURLE_COULDNT_CONNECT?"connect":result==CURLE_FILESIZE_EXCEEDED?"download_size_limit":result==CURLE_PEER_FAILED_VERIFICATION?"tls_verification":
            result!=CURLE_OK?"curl_error":r.status>=300&&r.status<400?"redirect":r.status>=400?"http_error":"complete";
        log("HTTP_END outcome="+outcome+" status="+std::to_string(r.status)+" curl="+std::to_string(result)+
            " multi="+std::to_string(mc)+" os_errno="+std::to_string(os_error)+" io_errno="+std::to_string(io_errno)+
            " bytes="+std::to_string(bytes)+" declared_bytes="+std::to_string(declared_length)+" dns_us="+std::to_string(lookup)+" connect_us="+std::to_string(connect)+
            " tls_us="+std::to_string(tls)+" first_byte_us="+std::to_string(first_byte)+" total_us="+std::to_string(total_time)+
            " type="+r.type+" url="+diagnostic_url(r.url));
        check();
        if (mc != CURLM_OK)
            throw HttpError("HTTP event loop failed", r.status);
        if (result != CURLE_OK)
            throw HttpError(std::string("Transfer failed: ") + curl_easy_strerror(result)+
                            " [status="+std::to_string(r.status)+" curl="+std::to_string(result)+" reason="+outcome+"]", r.status,
                            result);
        if (write_failed)
            throw HttpError("Transfer exceeds limit or cannot be written", r.status);
        if (r.status >= 300 && r.status < 400 && !location.empty()) {
            if (redirects >= 5)
                throw HttpError("Redirect limit exceeded", r.status);
            auto next = Html::absolute_url(url, location);
            log("HTTP_REDIRECT status="+std::to_string(r.status)+" target="+diagnostic_url(next));
            if (next.empty() ||
                (lowered.rfind("https://", 0) == 0 && lower(next).rfind("https://", 0) != 0))
                throw HttpError("Unsafe redirect rejected", r.status);
            if (source != "HaloNet locator" && !known_download(next))
                throw HttpError("Redirect host outside supported map archives", r.status);
            // Resume is never carried across a different URL; restart at redirect target.
            bool post = method == "POST" && (r.status == 307 || r.status == 308);
            return fetch(next, file, seconds, post ? "POST" : "GET", post ? body : "", referer, 0,
                         "", false, redirects + 1, fetch_end);
        }
        if (range_total && bytes != range_total)
            throw HttpError("Resumed body length does not match Content-Range", r.status,
                            CURLE_PARTIAL_FILE);
        if (r.status < 200 || r.status >= 300)
            throw HttpError("HTTP " + std::to_string(r.status), r.status);
        return r;
    }
    bool payload(const std::string &url, const std::string &referer = "",
                 const std::string &method = "GET", const std::string &body = "",
                 Response *landing = nullptr) {
        std::uint64_t offset = 0;
        std::string validator;
        bool validator_etag = false;
        for (long retry = 0; retry <= cfg.retries; retry++) {
            try {
                auto r =
                    fetch(url, true, 0, method, body, referer, offset, validator, validator_etag);
                std::ifstream input(transfer_path, std::ios::binary);
                std::array<char, 32> head{};
                input.read(head.data(), head.size());
                auto h = lower(trim(std::string(head.data(), std::size_t(input.gcount()))));
                input.close();
                if (r.type.find("text/html") != r.type.npos || h.rfind("<!doctype", 0) == 0 ||
                    h.rfind("<html", 0) == 0) {
                    log(landing?"PAYLOAD_HTML discovery_page":"PAYLOAD_REJECT HTML_instead_of_map");
                    if (landing) {
                        r.text = read_small(transfer_path);
                        *landing = std::move(r);
                        return false;
                    }
                    throw HttpError("Source returned HTML instead of a map");
                }
                notify("Verifying map");
                const std::string format=h.rfind("7z",0)==0?"7z":h.rfind("rar!",0)==0?"rar":
                    h.rfind("pk",0)==0?"zip":h.rfind("daeh",0)==0?"raw_map":"unknown";
                log("PAYLOAD_BEGIN format="+format+" bytes="+std::to_string(fs::file_size(transfer_path)));
                try {
                    prepare_payload(transfer_path, request.output_path, request.map, request.game,
                                    cfg.limits, [this] { return stopped(); }, request.scenario);
                } catch(const std::exception &e) { log("PAYLOAD_REJECT format="+format+" reason="+e.what());throw; }
                try {
                    if (request.verify_candidate) request.verify_candidate(request.output_path);
                    check();
                } catch (const std::exception &e) {
                    std::error_code ec;
                    fs::remove(request.output_path, ec);
                    log("PAYLOAD_REJECT format="+format+" reason="+e.what());
                    throw;
                }
                log("PAYLOAD_VALID format="+format+" bytes="+std::to_string(fs::file_size(request.output_path)));
                notify("Map verified");
                return true;
            } catch (const HttpError &e) {
                check();
                bool transient = e.status >= 500 || e.code == CURLE_PARTIAL_FILE ||
                                 e.code == CURLE_RECV_ERROR || e.code == CURLE_COULDNT_CONNECT ||
                                 e.code == CURLE_OPERATION_TIMEDOUT;
                if (retry >= cfg.retries || !transient)
                    throw;
                offset = 0;
                validator.clear();
                char *effective = nullptr;
                curl_easy_getinfo(easy, CURLINFO_EFFECTIVE_URL, &effective);
                if (method == "GET" && effective && url == effective && accept_ranges == "bytes" &&
                    bytes && bytes < cap && fs::is_regular_file(transfer_path)) {
                    if (!etag.empty() && etag.rfind("W/", 0) != 0) {
                        validator = etag;
                        validator_etag = true;
                    } else if (!last_modified.empty()) {
                        validator = last_modified;
                        validator_etag = false;
                    }
                    if (!validator.empty() && validator.find_first_of("\r\n") == validator.npos) {
                        offset = fs::file_size(transfer_path);
                        if (offset != bytes)
                            offset = 0;
                    }
                }
                notify(offset ? "Interrupted transfer; resuming verified source"
                              : "Interrupted transfer; retrying from beginning");
            }
        }
        return false;
    }
};
bool provider_host(const std::string &url, const std::string &base) {
    auto h = lower(Html::host(url));
    return h == base ||
           (h.size() > base.size() && h.compare(h.size() - base.size(), base.size(), base) == 0 &&
            h[h.size() - base.size() - 1] == '.');
}
bool known_download(const std::string &url) {
    return provider_host(url, "haloce3.com") || provider_host(url, "halomaps.org") ||
           provider_host(url, "halonet.net") || provider_host(url, "mediafire.com") ||
           provider_host(url, "mediafireuserdownload.com");
}
std::vector<std::string> terms(const std::string &map) {
    std::vector<std::string> r{map};
    auto spaced = map;
    for (auto &c : spaced)
        if (c == '_' || c == '-' || c == '[' || c == ']')
            c = ' ';
    if (spaced != map)
        r.push_back(spaced);
    return r;
}
long left_seconds(Clock::time_point end) {
    auto n = std::chrono::duration_cast<std::chrono::milliseconds>(end - Clock::now()).count();
    if (n <= 0)
        throw HttpError("Source lookup deadline exceeded");
    return std::max<long>(1, std::min<long>(5, (n + 999) / 1000));
}
bool halonet_zip(Session &s) {
    std::vector<std::string> names;
    auto add = [&](const std::string &x) {
        if (x.size() <= 64 && normalize_map_name(trim(x)) == s.request.map &&
            std::find(names.begin(), names.end(), x) == names.end())
            names.push_back(x);
    };
    add(s.request.map);
    try {
        std::string external;
        try {external=read_small(fs::path(s.request.config_directory)/"halonet_map_index.json");}catch(const std::exception &){}
        bool used_external=false;
        auto index=halonet_index(external,used_external);
        s.log(used_external?"HaloNet index: embedded catalog plus external update":"HaloNet index: embedded catalog (external absent or invalid)");
        for (auto it = index["index"].begin(); it != index["index"].end(); ++it) {
            if (lower(trim(it.key())) != s.request.map || !it->is_array())
                continue;
            for (auto &v : *it)
                if (v.is_string() && names.size() < 16)
                    add(v.get<std::string>());
        }
    } catch (const std::exception &) {
        s.log("Index unavailable/invalid; bounded case probes enabled");
    }
    auto capital = s.request.map;
    if (!capital.empty())
        capital[0] = std::toupper(static_cast<unsigned char>(capital[0]));
    add(capital);
    capital = s.request.map;
    bool word = true;
    for (char &c : capital) {
        if (word)
            c = std::toupper(static_cast<unsigned char>(c));
        word = c == '_' || c == ' ' || c == '-';
    }
    add(capital);
    capital = s.request.map;
    for (char &c : capital)
        c = std::toupper(static_cast<unsigned char>(c));
    add(capital);
    for (auto &name : names) {
        s.check();
        try {
            if (s.payload("https://maps.halonet.net/maps/" + encode(name) + ".zip"))
                return true;
        } catch (const HttpError &e) {
            s.log(e.what());
            if (e.status == 404)
                continue;
            throw;
        } catch (const std::exception &e) {
            s.log(e.what());
        }
    }
    throw HttpError("HaloNet static archive has no verified match");
}
bool ce3(Session &s) {
    const std::string base = "https://haloce3.com";
    const auto end = Clock::now() + std::chrono::seconds(s.cfg.search);
    std::vector<Html::Link> pending;
    std::set<std::string> seen_candidates;
    std::string detail, html;
    unsigned detail_attempts = 0, candidate_count = 0;
    const auto wanted = Html::normalized_key(s.request.map);
    auto available = [&]() { return detail.empty() && Clock::now() < end && detail_attempts < 12; };
    auto add = [&](const Html::Link &l) {
        if (candidate_count >= 32 || !provider_host(l.url, "haloce3.com") ||
            l.url.find("/downloads/") == l.url.npos || l.url.find("/category/") != l.url.npos)
            return;
        if (seen_candidates.insert(l.url).second) {
            pending.push_back(l);
            ++candidate_count;
        }
    };
    // Verify as each search surface produces candidates. Exact title candidates
    // are tried first, but the actual Map Name metadata decides acceptance.
    // A nonempty yet irrelevant REST result cannot suppress HTML search.
    auto verify = [&](unsigned batch) {
        std::stable_sort(pending.begin(), pending.end(),
                         [&](const Html::Link &a, const Html::Link &b) {
                             return (Html::normalized_key(a.label) == wanted) >
                                    (Html::normalized_key(b.label) == wanted);
                         });
        while (batch-- && available() && !pending.empty()) {
            auto candidate = pending.front();
            pending.erase(pending.begin());
            ++detail_attempts;
            try {
                auto r = s.fetch(candidate.url, false, left_seconds(end));
                if (Html::ce3_matches(s.request.map, r.text, candidate.label)) {
                    detail = r.url;
                    html = std::move(r.text);
                    break;
                }
            } catch (const std::exception &e) {
                s.check();
                s.log(e.what());
            }
        }
    };
    const auto search_terms = terms(s.request.map);
    for (const auto &term : search_terms) {
        if (!available())
            break;
        try {
            auto r = s.fetch(base + "/wp-json/wp/v2/search?search=" + encode(term) + "&per_page=20",
                             false, left_seconds(end));
            auto j = parse_json(r.text);
            if (j.is_array())
                for (const auto &item : j) {
                    if (item.is_object() && item.contains("url") && item["url"].is_string()) {
                        std::string title;
                        if (item.contains("title") && item["title"].is_string())
                            title = item["title"].get<std::string>();
                        add({item["url"].get<std::string>(), std::move(title)});
                    }
                }
        } catch (const std::exception &e) {
            s.check();
            s.log(e.what());
        }
        verify(2);
    }
    for (const auto &term : search_terms) {
        if (!available())
            break;
        for (const auto prefix : {"/?s=", "/ce/?_sf_s="}) {
            if (!available())
                break;
            try {
                auto r = s.fetch(base + prefix + encode(term), false, left_seconds(end));
                for (const auto &l : Html::links(r.url, r.text))
                    add(l);
            } catch (const std::exception &e) {
                s.check();
                s.log(e.what());
            }
            verify(3);
        }
    }
    for (const auto category : {"original-multiplayer/", "modified-multiplayer/", ""}) {
        if (!available())
            break;
        try {
            auto r = s.fetch(base + "/category/downloads/multiplayer/" + category, false,
                             left_seconds(end));
            for (const auto &l : Html::links(r.url, r.text))
                add(l);
        } catch (const std::exception &e) {
            s.check();
            s.log(e.what());
        }
        verify(2);
    }
    verify(12);
    if (detail.empty())
        throw HttpError(Clock::now()>=end?"CE3 search budget exhausted before identity could be verified":"CE3 search found no exact map identity");
    struct Item {
        std::string url, referer;
        int depth;
    };
    std::deque<Item> queue;
    for (const auto &l : Html::ce3_downloads(detail, html, s.request.map))
        if (queue.size() < 8)
            queue.push_back({l.url, detail, 0});
    std::set<std::string> visited;
    unsigned requests = 0;
    while (!queue.empty() && requests < 18) {
        auto item = queue.front();
        queue.pop_front();
        if (item.depth > 2 || !visited.insert(item.url).second || !known_download(item.url) ||
            provider_host(item.url, "halomaps.org"))
            continue;
        ++requests;
        try {
            Response landing;
            if (s.payload(item.url, item.referer, "GET", "", &landing))
                return true;
            if (!landing.text.empty())
                for (const auto &l : Html::ce3_downloads(landing.url, landing.text, s.request.map))
                    if (queue.size() < 24)
                        queue.push_back({l.url, landing.url, item.depth + 1});
        } catch (const std::exception &e) {
            s.check();
            s.log(e.what());
        }
    }
    throw HttpError("CE3 candidates produced no verified map");
}

bool halomaps(Session &s) {
    const std::string base = "https://www.halomaps.org/hce/index.cfm";
    auto end = Clock::now() + std::chrono::seconds(s.cfg.search);
    std::vector<Html::Link> entries;
    std::set<std::string> found;
    for (const auto id : s.request.halomaps_ids) {
        if (entries.size() == 8) break;
        if (!id) continue;
        auto url = "https://www.halomaps.org/hce/detail.cfm?fid=" + std::to_string(id);
        if (found.insert(url).second) entries.push_back({std::move(url), {}});
    }
    auto collect = [&](const Response &r) {
        for (auto &l : Html::halomaps_entries(r.url, r.text))
            if (provider_host(l.url, "halomaps.org") &&
                Html::normalized_key(l.label) == Html::normalized_key(s.request.map) &&
                found.insert(l.url).second && entries.size() < 8)
                entries.push_back(l);
    };
    if (entries.empty()) for (auto term : terms(s.request.map)) {
        std::replace(term.begin(), term.end(), '_', ' ');
        try {
            collect(s.fetch(base, false, left_seconds(end), "POST",
                            form({{"Action", "search"}, {"search", term}, {"B1", "Search"}}),
                            base));
        } catch (const std::exception &e) {
            s.check();
            s.log(e.what());
        }
        if (!entries.empty() || Clock::now() >= end)
            break;
    }
    if (entries.empty())
        for (auto sid : {24, 10, 39, 29, 40, 41, 27, 35}) {
            try {
                collect(s.fetch(base + "?sid=" + std::to_string(sid) + "&sort=6", false,
                                left_seconds(end)));
            } catch (const std::exception &e) {
                s.check();
                s.log(e.what());
            }
            if (!entries.empty() || Clock::now() >= end)
                break;
        }
    if (entries.empty())
        throw HttpError(Clock::now()>=end?"HaloMaps search budget exhausted before identity could be verified":"HaloMaps search found no exact title candidate");
    struct Page {
        std::string url, html;
        int depth;
    };
    std::deque<Page> pages;
    for (auto &entry : entries) {
        try {
            auto r = s.fetch(entry.url, false, 5);
            pages.push_back({r.url, r.text, 0});
        } catch (const std::exception &e) {
            s.check();
            s.log(e.what());
        }
    }
    std::set<std::string> visited;
    unsigned requests = 0;
    while (!pages.empty() && requests < 18) {
        auto p = pages.front();
        pages.pop_front();
        if (p.depth > 3)
            continue;
        for (auto &a : Html::download_actions(p.url, p.html)) {
            if (requests >= 18)
                break;
            auto body = form(a.fields);
            auto key = a.method + " " + a.url + " " + body;
            if (!known_download(a.url) || !visited.insert(key).second)
                continue;
            auto url = a.url;
            if (a.method == "GET" && !body.empty())
                url += (url.find('?') == url.npos ? "?" : "&") + body;
            ++requests;
            try {
                Response landing;
                if (s.payload(url, p.url, a.method, a.method == "POST" ? body : "", &landing))
                    return true;
                if (!landing.text.empty() && pages.size() < 24)
                    pages.push_back({landing.url, landing.text, p.depth + 1});
            } catch (const std::exception &e) {
                s.check();
                s.log(e.what());
            }
        }
    }
    throw HttpError("HaloMaps candidates produced no verified map");
}
} // namespace
void log_install_result(const std::string &directory,const std::string &map,bool success,const std::string &reason) noexcept {
    try { if(load_config(directory).logging)append_log(directory,map,"Install",std::string(success?"INSTALL_OK":"INSTALL_REJECT")+" reason="+reason); } catch(...) {}
}
Result run(const Request &original, std::atomic_bool &cancel, const ProgressCallback &callback) {
    try {
        Request request = original;
        request.map = normalize_map_name(request.map);
        if (request.output_path.empty() || request.config_directory.empty())
            throw std::runtime_error("Missing download paths");
        if (fs::exists(request.output_path))
            throw std::runtime_error("Refusing to overwrite existing output");
        Session s(request, cancel, callback);
        try {
        s.log("REQUEST_BEGIN game="+request.game+" map="+request.map);
        s.source = "HaloNet locator";
        s.notify("Connecting to map server");
        auto urls = request.primary_urls;
        if (urls.empty())
            urls.push_back("http://maps.halonet.net/halonet/locator.php?format=inv&map=" +
                           encode(request.map) + "&type=" + encode(request.game));
        for (std::size_t i = 0; i < urls.size() && i < 8; i++) {
            try {
                if (s.payload(urls[i]))
                    return {true, {}};
            } catch (const std::exception &e) {
                s.check();
                s.log(e.what());
            }
        }
        if (!s.cfg.enabled)
            throw std::runtime_error("Standard download failed; fallback disabled");
        if (request.game != "halom")
            throw std::runtime_error("Archive fallbacks support Custom Edition only");
        for (auto &source : s.cfg.sources) {
            s.source = source == "halonet_zip" ? "HaloNet ZIP"
                       : source == "ce3"       ? "CE3"
                                               : "HaloMaps.org";
            s.notify("Trying next source");
            try {
                bool ok = source == "halonet_zip" ? halonet_zip(s)
                          : source == "ce3"       ? ce3(s)
                                                  : halomaps(s);
                if (ok)
                    return {true, {}};
            } catch (const std::exception &e) {
                s.check();
                s.notify(std::string("Source failed: ") + e.what());
            }
        }
        throw std::runtime_error("No source supplied a valid matching map");
        } catch(const std::exception &e) { s.log(std::string("REQUEST_FAILURE reason=")+e.what());throw; }
    } catch (const std::exception &e) {
        std::error_code ec; // prepare_payload removes its own failed output; do not remove a
                            // pre-existing caller file.
        return {false, e.what()};
    } catch (...) {
        return {false, "Unexpected downloader error"};
    }
}
} // namespace ChimeraFallback
