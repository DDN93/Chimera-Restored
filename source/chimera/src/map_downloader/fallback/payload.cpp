// SPDX-License-Identifier: GPL-3.0-only
// Native bounded payload handling for Halo Custom Edition Restored.
#include "payload.hpp"

#include <algorithm>
#include <array>
#include <atomic>
#include <cerrno>
#include <chrono>
#include <cstdio>
#include <cstring>
#include <fstream>
#include <memory>
#include <stdexcept>
#include <system_error>
#include <vector>
#include <zlib.h>
#include <zstd.h>
#include <archive.h>
#include <archive_entry.h>
#ifdef _WIN32
#ifndef NOMINMAX
#define NOMINMAX
#endif
#include <windows.h>
#include <io.h>
#include <fcntl.h>
#include <sys/stat.h>
#else
#include <fcntl.h>
#include <unistd.h>
#endif

namespace ChimeraFallback {
namespace {
using Path = std::filesystem::path;
using Bytes = std::vector<unsigned char>;
constexpr std::size_t chunk_size = 65536;
[[noreturn]] void fail(const char *message) { throw std::runtime_error(message); }
void check_cancel(const CancelCheck &canceled) {
    if (canceled && canceled())
        fail("Payload operation canceled");
}
std::uint16_t u16(const unsigned char *p) {
    return static_cast<std::uint16_t>(p[0] | (static_cast<unsigned>(p[1]) << 8));
}
std::uint32_t u32(const unsigned char *p) {
    return p[0] | (static_cast<std::uint32_t>(p[1]) << 8) |
           (static_cast<std::uint32_t>(p[2]) << 16) | (static_cast<std::uint32_t>(p[3]) << 24);
}
void put32(unsigned char *p, std::uint32_t n) {
    for (int i = 0; i < 4; ++i)
        p[i] = static_cast<unsigned char>(n >> (i * 8));
}
std::string lower(std::string s) {
    for (char &c : s)
        if (c >= 'A' && c <= 'Z')
            c = static_cast<char>(c + ('a' - 'A'));
    return s;
}
bool reserved_name(const std::string &name) {
    auto n = lower(name.substr(0, name.find('.')));
    while (!n.empty() && (n.back() == ' ' || n.back() == '.'))
        n.pop_back();
    return n == "con" || n == "prn" || n == "aux" || n == "nul" || n == "conin$" ||
           n == "conout$" || n == "clock$" ||
           (n.size() == 4 && (n.substr(0, 3) == "com" || n.substr(0, 3) == "lpt") && n[3] >= '0' &&
            n[3] <= '9');
}
void check_span(std::uint64_t offset, std::uint64_t count, std::uint64_t size,
                const char *message) {
    if (offset > size || count > size - offset)
        fail(message);
}
struct Reader {
    std::ifstream stream;
    std::uint64_t size;
    explicit Reader(const Path &path) : stream(path, std::ios::binary), size(0) {
        if (!stream || !std::filesystem::is_regular_file(std::filesystem::symlink_status(path)))
            fail("Payload is not a regular file");
        size = std::filesystem::file_size(path);
    }
    void read(std::uint64_t offset, void *target, std::size_t n) {
        check_span(offset, n, size, "Truncated payload");
        stream.clear();
        stream.seekg(static_cast<std::streamoff>(offset));
        stream.read(static_cast<char *>(target), static_cast<std::streamsize>(n));
        if (!stream)
            fail("Payload read failed");
    }
    Bytes read(std::uint64_t offset, std::size_t n) {
        Bytes result(n);
        read(offset, result.data(), n);
        return result;
    }
};
struct Sink {
    std::FILE *file = nullptr;
    explicit Sink(const Path &path) {
#ifdef _WIN32
        int descriptor =
            _wopen(path.c_str(), _O_WRONLY | _O_CREAT | _O_EXCL | _O_BINARY, _S_IREAD | _S_IWRITE);
        if (descriptor >= 0)
            file = _fdopen(descriptor, "wb");
        if (descriptor >= 0 && !file) {
            _close(descriptor);
            _wunlink(path.c_str());
        }
#else
        int descriptor = open(path.c_str(), O_WRONLY | O_CREAT | O_EXCL | O_CLOEXEC, 0600);
        if (descriptor >= 0)
            file = fdopen(descriptor, "wb");
        if (descriptor >= 0 && !file) {
            close(descriptor);
            unlink(path.c_str());
        }
#endif
        if (!file)
            throw std::system_error(errno,std::generic_category(),"Cannot create exclusive temporary map file");
    }
    ~Sink() {
        if (file)
            std::fclose(file);
    }
    void write(const unsigned char *data, std::size_t count) {
        if (count && std::fwrite(data, 1, count, file) != count)
            fail("Map write failed (disk full or I/O error)");
    }
    void finish() {
        if (std::fflush(file) != 0)
            fail("Map flush failed");
#ifdef _WIN32
        if (_commit(_fileno(file)) != 0)
            fail("Map disk commit failed");
#else
        if (fsync(fileno(file)) != 0)
            fail("Map disk commit failed");
#endif
        auto *f = file;
        file = nullptr;
        if (std::fclose(f) != 0)
            fail("Map close failed");
    }
};
struct RemoveOnFailure {
    Path path;
    Sink *sink;
    bool keep = false;
    ~RemoveOnFailure() {
        if (!keep) {
            // Windows cannot unlink an open CRT file. Close before cleaning up.
            if (sink && sink->file) {
                std::fclose(sink->file);
                sink->file = nullptr;
            }
            std::error_code ec;
            std::filesystem::remove(path, ec);
        }
    }
};

std::string safe_archive_name(std::string name) {
    if (name.empty() || name.size() > 1024)
        fail("Invalid archive entry name length");
    std::replace(name.begin(), name.end(), '\\', '/');
    if (name.front() == '/')
        fail("Absolute archive entry path rejected");
    for (unsigned char c : name)
        if (c < 32 || c == 127 || c == ':' || c == '*' || c == '?' || c == '"' || c == '<' ||
            c == '>' || c == '|')
            fail("Unsafe archive entry name");
    std::size_t start = 0;
    while (start < name.size()) {
        auto end = name.find('/', start);
        if (end == std::string::npos)
            end = name.size();
        const auto part = name.substr(start, end - start);
        if (part.empty() || part == "." || part == ".." || part.back() == '.' ||
            part.back() == ' ' || reserved_name(part))
            fail("Unsafe archive entry path component");
        start = end + 1;
    }
    return name;
}
void validate_extra(const unsigned char *extra, std::size_t length) {
    std::size_t p = 0;
    while (p < length) {
        if (length - p < 4)
            fail("Truncated ZIP extra field");
        const auto id = u16(extra + p), size = u16(extra + p + 2);
        p += 4;
        if (size > length - p)
            fail("Invalid ZIP extra field length");
        if (id == 1)
            fail("ZIP64 archives are unsupported");
        p += size;
    }
}
struct Entry {
    std::string original_name;
    std::uint16_t flags = 0, method = 0;
    std::uint32_t crc = 0, compressed = 0, uncompressed = 0, offset = 0;
};
void extract_zip(Reader &zip, Sink &output, const std::string &requested, const Limits &limits,
                 const CancelCheck &canceled) {
    if (zip.size < 22 || zip.size > limits.max_download_bytes)
        fail("ZIP size exceeds allowed limits");
    auto tail_size = static_cast<std::size_t>(std::min<std::uint64_t>(zip.size, 65557));
    auto tail = zip.read(zip.size - tail_size, tail_size);
    std::size_t eocd = tail.size();
    for (std::size_t p = tail.size() - 22 + 1; p-- > 0;) {
        if (u32(tail.data() + p) == 0x06054b50 &&
            p + 22 + u16(tail.data() + p + 20) == tail.size()) {
            eocd = p;
            break;
        }
    }
    if (eocd == tail.size())
        fail("Missing or invalid ZIP end directory");
    const auto *end = tail.data() + eocd;
    const auto count = u16(end + 10);
    const std::uint64_t central_size = u32(end + 12), central_offset = u32(end + 16);
    const auto eocd_offset = zip.size - tail_size + eocd;
    if (u16(end + 4) || u16(end + 6) || u16(end + 8) != count)
        fail("Multi-disk ZIP rejected");
    if (count == 0xffff || central_size == 0xffffffff || central_offset == 0xffffffff)
        fail("ZIP64 archive rejected");
    if (count == 0 || count > limits.max_entries)
        fail("ZIP entry count exceeds limits");
    check_span(central_offset, central_size, eocd_offset, "ZIP central directory out of bounds");
    if (central_offset + central_size != eocd_offset)
        fail("Unexpected data between ZIP directory and end record");
    std::uint64_t pos = central_offset, total_uncompressed = 0;
    Entry selected;
    bool found = false;
    for (unsigned i = 0; i < count; ++i) {
        check_cancel(canceled);
        check_span(pos, 46, central_offset + central_size, "Truncated ZIP central entry");
        const auto entry = zip.read(pos, 46);
        if (u32(entry.data()) != 0x02014b50)
            fail("Invalid ZIP central entry");
        const auto flags = u16(entry.data() + 8), method = u16(entry.data() + 10);
        const auto name_length = u16(entry.data() + 28), extra_length = u16(entry.data() + 30),
                   comment_length = u16(entry.data() + 32);
        const auto compressed = u32(entry.data() + 20), uncompressed = u32(entry.data() + 24),
                   offset = u32(entry.data() + 42);
        if ((flags & (1 | 0x20 | 0x40 | 0x2000)) != 0)
            fail("Encrypted or patched ZIP entry rejected");
        if (u16(entry.data() + 34))
            fail("Multi-disk ZIP entry rejected");
        if (compressed == 0xffffffff || uncompressed == 0xffffffff || offset == 0xffffffff)
            fail("ZIP64 entry rejected");
        const auto unix_type = (u32(entry.data() + 38) >> 16) & 0170000;
        if (unix_type && unix_type != 0100000 && unix_type != 0040000)
            fail("ZIP symlink or special entry rejected");
        check_span(pos + 46,
                   static_cast<std::uint64_t>(name_length) + extra_length + comment_length,
                   central_offset + central_size, "ZIP variable entry fields out of bounds");
        auto fields = zip.read(pos + 46, static_cast<std::size_t>(name_length) + extra_length);
        std::string original(reinterpret_cast<const char *>(fields.data()), name_length);
        auto name = safe_archive_name(original);
        validate_extra(fields.data() + name_length, extra_length);
        if (uncompressed > limits.max_map_bytes || compressed > limits.max_download_bytes)
            fail("ZIP member size exceeds limits");
        total_uncompressed += uncompressed;
        if (total_uncompressed > limits.max_map_bytes * 4)
            fail("ZIP aggregate expanded size exceeds limits");
        if (uncompressed &&
            (!compressed || static_cast<std::uint64_t>(uncompressed) >
                                static_cast<std::uint64_t>(compressed) * limits.max_ratio))
            fail("ZIP expansion ratio exceeds limits");
        const auto slash = name.find_last_of('/');
        const auto basename = lower(name.substr(slash == std::string::npos ? 0 : slash + 1));
        if (basename == requested + ".map") {
            if (found)
                fail("Ambiguous ZIP contains multiple matching maps");
            if (method != 0 && method != 8)
                fail("Unsupported ZIP compression method");
            if (unix_type == 0040000 || (u32(entry.data() + 38) & 0x10))
                fail("Requested ZIP map is a directory");
            selected = {original,   flags,        method, u32(entry.data() + 16),
                        compressed, uncompressed, offset};
            found = true;
        }
        pos += 46ULL + name_length + extra_length + comment_length;
    }
    if (pos != central_offset + central_size)
        fail("ZIP central directory size mismatch");
    if (!found)
        fail("ZIP does not contain the exact requested .map");
    check_span(selected.offset, 30, central_offset, "ZIP local header out of bounds");
    auto local = zip.read(selected.offset, 30);
    if (u32(local.data()) != 0x04034b50 || u16(local.data() + 6) != selected.flags ||
        u16(local.data() + 8) != selected.method)
        fail("ZIP local/central header mismatch");
    const auto name_size = u16(local.data() + 26), extra_size = u16(local.data() + 28);
    check_span(selected.offset + 30ULL, static_cast<std::uint64_t>(name_size) + extra_size,
               central_offset, "ZIP local fields out of bounds");
    auto local_fields =
        zip.read(selected.offset + 30ULL, static_cast<std::size_t>(name_size) + extra_size);
    if (std::string(reinterpret_cast<const char *>(local_fields.data()), name_size) !=
        selected.original_name)
        fail("ZIP local/central filename mismatch");
    validate_extra(local_fields.data() + name_size, extra_size);
    if (!(selected.flags & 8) &&
        (u32(local.data() + 14) != selected.crc || u32(local.data() + 18) != selected.compressed ||
         u32(local.data() + 22) != selected.uncompressed))
        fail("ZIP local/central size or CRC mismatch");
    std::uint64_t payload_pos = selected.offset + 30ULL + name_size + extra_size;
    check_span(payload_pos, selected.compressed, central_offset, "ZIP payload out of bounds");
    if (selected.flags & 8) {
        const auto descriptor_pos = payload_pos + selected.compressed;
        check_span(descriptor_pos, 12, central_offset, "ZIP data descriptor missing");
        auto descriptor = zip.read(descriptor_pos, 12);
        if (u32(descriptor.data()) == 0x08074b50) {
            check_span(descriptor_pos, 16, central_offset, "ZIP data descriptor truncated");
            descriptor = zip.read(descriptor_pos + 4, 12);
        }
        if (u32(descriptor.data()) != selected.crc ||
            u32(descriptor.data() + 4) != selected.compressed ||
            u32(descriptor.data() + 8) != selected.uncompressed)
            fail("ZIP data descriptor mismatch");
    }
    std::array<unsigned char, chunk_size> input{}, decoded{};
    std::uint64_t remaining = selected.compressed, produced = 0;
    auto checksum = crc32(0, Z_NULL, 0);
    auto emit = [&](const unsigned char *data, std::size_t amount) {
        check_cancel(canceled);
        if (amount > selected.uncompressed - produced)
            fail("ZIP output exceeds declared size");
        output.write(data, amount);
        checksum = crc32(checksum, data, static_cast<uInt>(amount));
        produced += amount;
    };
    if (selected.method == 0) {
        if (selected.compressed != selected.uncompressed)
            fail("Stored ZIP member has inconsistent sizes");
        while (remaining) {
            check_cancel(canceled);
            auto amount =
                static_cast<std::size_t>(std::min<std::uint64_t>(remaining, input.size()));
            zip.read(payload_pos, input.data(), amount);
            emit(input.data(), amount);
            remaining -= amount;
            payload_pos += amount;
        }
    } else {
        z_stream stream{};
        if (inflateInit2(&stream, -MAX_WBITS) != Z_OK)
            fail("Cannot initialize ZIP inflater");
        struct EndInflate {
            z_stream *s;
            ~EndInflate() { inflateEnd(s); }
        } cleanup{&stream};
        bool finished = false;
        while (!finished) {
            check_cancel(canceled);
            if (!stream.avail_in && remaining) {
                auto amount =
                    static_cast<std::size_t>(std::min<std::uint64_t>(remaining, input.size()));
                zip.read(payload_pos, input.data(), amount);
                stream.next_in = input.data();
                stream.avail_in = static_cast<uInt>(amount);
                payload_pos += amount;
                remaining -= amount;
            }
            stream.next_out = decoded.data();
            stream.avail_out = static_cast<uInt>(decoded.size());
            auto input_before = stream.avail_in;
            auto result = inflate(&stream, Z_NO_FLUSH);
            auto amount = decoded.size() - stream.avail_out;
            emit(decoded.data(), amount);
            if (result == Z_STREAM_END) {
                finished = true;
                if (stream.avail_in || remaining)
                    fail("Trailing data in ZIP deflate stream");
            } else if (result != Z_OK || (!amount && input_before == stream.avail_in && !remaining))
                fail("Corrupt or incomplete ZIP deflate stream");
        }
    }
    if (produced != selected.uncompressed || checksum != selected.crc)
        fail("ZIP map size or CRC verification failed");
}

// RAR/7z are read as bounded streams. We never invoke archive_write_disk,
// archive extraction helpers, external filters or an archive-supplied pathname.
// The strict existing ZIP parser remains the only ZIP path.
void extract_extended_archive(const Path &input,Sink &output,const std::string &requested,
                              std::uint64_t input_size,const Limits &limits,const CancelCheck &canceled) {
    struct ArchiveOwner {
        archive *handle=archive_read_new();
        ~ArchiveOwner() { if(handle)archive_read_free(handle); }
    } owner;
    auto *a=owner.handle;
    if(!a)fail("Cannot allocate archive reader");
    auto require=[&](int result,const char *operation) {
        if(result!=ARCHIVE_OK) {
            const char *detail=archive_error_string(a);
            throw std::runtime_error(std::string(operation)+": "+(detail?detail:"archive error"));
        }
    };
    require(archive_read_support_filter_none(a),"Archive filter setup");
    require(archive_read_support_format_7zip(a),"7z setup");
    require(archive_read_support_format_rar(a),"RAR setup");
    require(archive_read_support_format_rar5(a),"RAR5 setup");
#ifdef _WIN32
    require(archive_read_open_filename_w(a,input.c_str(),chunk_size),"Archive open");
#else
    require(archive_read_open_filename(a,input.c_str(),chunk_size),"Archive open");
#endif
    std::uint64_t total=0;unsigned entries=0;bool found=false;
    std::array<unsigned char,chunk_size> buffer{};
    archive_entry *entry=nullptr;
    int result;
    while((result=archive_read_next_header(a,&entry))!=ARCHIVE_EOF) {
        check_cancel(canceled);
        require(result,"Archive header");
        if(++entries>limits.max_entries)fail("Archive entry count exceeds limits");
        const char *raw_name=archive_entry_pathname_utf8(entry);
        if(!raw_name)fail("Archive pathname cannot be decoded safely");
        const auto name=safe_archive_name(raw_name);
        const auto type=archive_entry_filetype(entry);
        if(archive_entry_is_encrypted(entry) || archive_read_has_encrypted_entries(a)>0)
            fail("Encrypted archive rejected");
        if(archive_entry_symlink(entry) || archive_entry_hardlink(entry) ||
           (type!=AE_IFREG && type!=AE_IFDIR) || archive_entry_sparse_count(entry)>0)
            fail("Archive link, sparse or special entry rejected");
        if(!archive_entry_size_is_set(entry) || archive_entry_size(entry)<0)
            fail("Archive member has unknown or invalid size");
        const auto size=static_cast<std::uint64_t>(archive_entry_size(entry));
        if(size>limits.max_map_bytes)fail("Archive member size exceeds limits");
        // Saturating comparisons avoid multiplication/addition overflows even
        // when a caller supplies limits larger than the shipped configuration.
        if(total>UINT64_MAX-size)fail("Archive aggregate size overflow");
        total+=size;
        if(total/4>limits.max_map_bytes || (total%4 && total/4==limits.max_map_bytes))
            fail("Archive aggregate expanded size exceeds limits");
        if(!limits.max_ratio || total/input_size>limits.max_ratio ||
           (total/input_size==limits.max_ratio && total%input_size))
            fail("Archive expansion ratio exceeds limits");
        const auto slash=name.find_last_of('/');
        const bool selected=lower(name.substr(slash==name.npos?0:slash+1))==requested+".map";
        if(selected && (found || type!=AE_IFREG))
            fail("Ambiguous archive or requested map is not a regular file");
        if(selected)found=true;
        if(type==AE_IFDIR) {
            if(size)fail("Archive directory contains unexpected data");
            require(archive_read_data_skip(a),"Archive directory");
            continue;
        }
        std::uint64_t produced=0;
        for(;;) {
            check_cancel(canceled);
            const auto amount=archive_read_data(a,buffer.data(),buffer.size());
            if(amount<0)require(static_cast<int>(amount),"Archive data/CRC");
            if(!amount)break;
            if(static_cast<std::uint64_t>(amount)>size-produced)
                fail("Archive output exceeds declared size");
            produced+=amount;
            if(selected)output.write(buffer.data(),static_cast<std::size_t>(amount));
        }
        if(produced!=size)fail("Truncated archive member");
    }
    check_cancel(canceled);
    if(archive_read_has_encrypted_entries(a)>0)fail("Encrypted archive rejected");
    if(!found)fail("Archive does not contain the exact requested .map");
    require(archive_read_close(a),"Archive close/CRC");
}

struct MapInfo {
    std::uint32_t engine, stated_size, tag_offset, tag_size;
    bool compressed, demo;
};
MapInfo map_header(const Bytes &header, const std::string &requested,
                   const std::string &game_engine, ScenarioPolicy policy) {
    bool demo =
        u32(header.data() + 0x2c0) == 0x45686564 && u32(header.data() + 0x5f0) == 0x47666f74;
    if (!demo && (u32(header.data()) != 0x68656164 || u32(header.data() + 0x7fc) != 0x666f6f74))
        fail("Map header/footer magic invalid");
    const auto engine = u32(header.data() + (demo ? 0x588 : 4));
    const auto base_engine = engine & 0xffff;
    const bool compressed = (engine & 0xffff0000) == 0x861a0000;
    if ((engine != base_engine && !compressed) ||
        (base_engine != 6 && base_engine != 7 && base_engine != 0x261))
        fail("Unsupported map engine");
    const auto expected_engine = game_engine == "halom"   ? 0x261
                                 : game_engine == "halor" ? 7
                                 : game_engine == "halod" ? 6
                                                          : 0;
    if (!expected_engine || base_engine != static_cast<unsigned>(expected_engine))
        fail("Map engine does not match requested game");
    if (demo && base_engine != 6)
        fail("Demo map header engine mismatch");
    const auto *name = header.data() + (demo ? 0x58c : 0x20);
    const auto *terminator = static_cast<const unsigned char *>(std::memchr(name, 0, 32));
    if (!terminator)fail("Map internal name is not terminated");
    const auto actual=normalize_map_name(std::string(reinterpret_cast<const char *>(name),
                                                    static_cast<std::size_t>(terminator-name)));
    if(actual!=requested)
        throw std::runtime_error("Map internal name does not match requested map: requested="+requested+" actual="+actual);
    const auto scenario = u16(header.data() + (demo ? 2 : 0x60));
    if (scenario != 1 && (scenario != 0 || policy != ScenarioPolicy::campaign_or_multiplayer))
        fail("Downloaded map has a scenario type unsupported by this request");
    return {base_engine,
            u32(header.data() + (demo ? 0x5e8 : 8)),
            u32(header.data() + (demo ? 0x5ec : 0x10)),
            u32(header.data() + (demo ? 0x2c4 : 0x14)),
            compressed,
            demo};
}

// Validate exactly the pointer/range chains used by Chimera's initial CRC reader.
// Unused/protected tags are intentionally not walked, matching upstream support.
void validate_tag_ranges(Reader &map, const MapInfo &info, const CancelCheck &canceled) {
    if (info.tag_offset < 0x800 || info.tag_size < 0x28)
        fail("Map tag block is too small or overlaps header");
    check_span(info.tag_offset, info.tag_size, map.size, "Map tag data exceeds file length");
    const std::uint64_t base = info.engine == 6 ? 0x4bf10000ULL : 0x40440000ULL;
    auto tag_span = [&](std::uint64_t pointer, std::uint64_t count) {
        if (pointer < base)
            fail("Map tag pointer is below tag address space");
        check_span(pointer - base, count, info.tag_size, "Map tag pointer is outside tag data");
        return info.tag_offset + pointer - base;
    };
    auto tag = map.read(info.tag_offset, 0x28);
    const auto array_pointer = u32(tag.data()), count = u32(tag.data() + 0xc),
               scenario_index = u32(tag.data() + 4) & 0xffff;
    if (!count || count > 65535 || scenario_index >= count)
        fail("Invalid map tag count or scenario index");
    auto array_offset = tag_span(array_pointer, static_cast<std::uint64_t>(count) * 0x20);
    auto scenario =
        map.read(array_offset + static_cast<std::uint64_t>(scenario_index) * 0x20, 0x20);
    if (u32(scenario.data()) != 0x73636e72 || u32(scenario.data() + 0x18) != 0)
        fail("Map scenario tag is invalid or external");
    const auto scenario_offset = tag_span(u32(scenario.data() + 0x14), 0x5b0);
    auto bsp_reflexive = map.read(scenario_offset + 0x5a4, 8);
    const auto bsp_count = u32(bsp_reflexive.data());
    if (bsp_count > 1024)
        fail("Map BSP count exceeds safety limit");
    if (bsp_count) {
        const auto bsp_offset =
            tag_span(u32(bsp_reflexive.data() + 4), static_cast<std::uint64_t>(bsp_count) * 0x20);
        for (std::uint32_t i = 0; i < bsp_count; ++i) {
            check_cancel(canceled);
            auto bsp = map.read(bsp_offset + static_cast<std::uint64_t>(i) * 0x20, 8);
            check_span(u32(bsp.data()), u32(bsp.data() + 4), map.size,
                       "Map BSP data exceeds file length");
        }
    }
    check_span(u32(tag.data() + 0x14), u32(tag.data() + 0x20), map.size,
               "Map model data exceeds file length");
}

Path validation_path(const Path &path) {
    static std::atomic<unsigned long> sequence{0};
    auto ticks = std::chrono::steady_clock::now().time_since_epoch().count();
    auto name = path.filename().wstring() + L".validate-" + std::to_wstring(ticks) + L"-" +
                std::to_wstring(sequence.fetch_add(1));
    return path.parent_path() / name;
}
void decompress_validate(Reader &input, const Bytes &header, const MapInfo &info, const Path &path,
                         const std::string &requested, const std::string &game_engine,
                         const Limits &limits, const CancelCheck &canceled, ScenarioPolicy policy) {
    if (info.stated_size <= 0x800 || info.stated_size > limits.max_map_bytes)
        fail("Compressed map expanded size is invalid");
    if (input.size <= 0x800)
        fail("Compressed map is empty");
    if (info.stated_size - 0x800ULL > (input.size - 0x800ULL) * limits.max_ratio)
        fail("Compressed map expansion ratio exceeds limit");
    const auto temp = validation_path(path);
    Sink output(temp);
    RemoveOnFailure remove{temp, &output};
    auto plain_header = header;
    put32(plain_header.data() + (info.demo ? 0x588 : 4), info.engine);
    put32(plain_header.data() + (info.demo ? 0x5e8 : 8), 0);
    output.write(plain_header.data(), plain_header.size());
    std::unique_ptr<ZSTD_DCtx, decltype(&ZSTD_freeDCtx)> decoder(ZSTD_createDCtx(), ZSTD_freeDCtx);
    if (!decoder)
        fail("Cannot allocate zstd decoder");
    if (ZSTD_isError(ZSTD_DCtx_setParameter(decoder.get(), ZSTD_d_windowLogMax, 27)))
        fail("Cannot set zstd memory limit");
    std::array<unsigned char, chunk_size> source{}, destination{};
    std::uint64_t position = 0x800, produced = 0x800;
    bool finished = false;
    while (position < input.size) {
        check_cancel(canceled);
        auto amount =
            static_cast<std::size_t>(std::min<std::uint64_t>(input.size - position, source.size()));
        input.read(position, source.data(), amount);
        position += amount;
        ZSTD_inBuffer in{source.data(), amount, 0};
        for (;;) {
            check_cancel(canceled);
            ZSTD_outBuffer out{destination.data(), destination.size(), 0};
            auto before = in.pos;
            auto result = ZSTD_decompressStream(decoder.get(), &out, &in);
            if (ZSTD_isError(result))
                fail("Corrupt compressed map stream");
            if (out.pos > info.stated_size - produced)
                fail("Compressed map exceeds declared expanded size");
            output.write(destination.data(), out.pos);
            produced += out.pos;
            if (result == 0) {
                if (in.pos != in.size || position != input.size)
                    fail("Trailing or concatenated compressed map frames rejected");
                finished = true;
                break;
            }
            if (in.pos == in.size && out.pos < out.size)
                break;
            if (in.pos == before && out.pos == 0)
                fail("Compressed map decoder made no progress");
        }
    }
    if (!finished || produced != info.stated_size)
        fail("Incomplete compressed map stream");
    output.finish();
    validate_map(temp, requested, game_engine, limits, canceled, policy);
}
} // namespace

std::string normalize_map_name(const std::string &name) {
    if (name.empty() || name.size() > 31 || name.front() == ' ' || name.back() == ' ' ||
        name.back() == '.')
        fail("Invalid map name length or trailing characters");
    for (unsigned char c : name)
        if (c < 32 || c >= 127 || std::strchr("<>:\"/\\|?*", c))
            fail("Unsafe map name");
    if (name == "." || name == ".." || reserved_name(name))
        fail("Reserved map name rejected");
    return lower(name);
}

void validate_map(const Path &path, const std::string &requested, const std::string &game_engine,
                  const Limits &limits, const CancelCheck &canceled, ScenarioPolicy policy) {
    check_cancel(canceled);
    const auto canonical = normalize_map_name(requested);
    Reader map(path);
    if (map.size < 0x800 || map.size > limits.max_map_bytes)
        fail("Map size is outside allowed range");
    auto header = map.read(0, 0x800);
    auto info = map_header(header, canonical, game_engine, policy);
    if (info.compressed) {
        decompress_validate(map, header, info, path, canonical, game_engine, limits, canceled, policy);
        return;
    }
    // PC maps sometimes store zero or inaccurate legacy sizes. Actual bounds are
    // checked below; only a claimed size larger than available bytes is rejected.
    if (info.stated_size > map.size)
        fail("Map is shorter than its declared size");
    validate_tag_ranges(map, info, canceled);
    check_cancel(canceled);
}

void prepare_payload(const Path &input, const Path &output, const std::string &requested,
                     const std::string &game_engine, const Limits &limits,
                     const CancelCheck &canceled, ScenarioPolicy policy) {
    check_cancel(canceled);
    const auto canonical = normalize_map_name(requested);
    if (std::filesystem::absolute(input).lexically_normal() ==
        std::filesystem::absolute(output).lexically_normal())
        fail("Payload input and output must differ");
    Reader payload(input);
    if (payload.size < 4 || payload.size > limits.max_download_bytes)
        fail("Downloaded payload is outside allowed size range");
    Sink destination(output);
    RemoveOnFailure cleanup{output, &destination};
    auto magic = payload.read(0, static_cast<std::size_t>(std::min<std::uint64_t>(8,payload.size)));
    if (u32(magic.data()) == 0x04034b50)
        extract_zip(payload, destination, canonical, limits, canceled);
    else if((magic.size()>=6 && std::memcmp(magic.data(),"7z\xbc\xaf\x27\x1c",6)==0) ||
            (magic.size()>=7 && std::memcmp(magic.data(),"Rar!\x1a\x07",6)==0 && (magic[6]==0 || magic[6]==1)))
        extract_extended_archive(input,destination,canonical,payload.size,limits,canceled);
    else {
        if (payload.size > limits.max_map_bytes)
            fail("Raw map exceeds maximum size");
        std::array<unsigned char, chunk_size> buffer{};
        for (std::uint64_t offset = 0; offset < payload.size;) {
            check_cancel(canceled);
            auto amount = static_cast<std::size_t>(
                std::min<std::uint64_t>(buffer.size(), payload.size - offset));
            payload.read(offset, buffer.data(), amount);
            destination.write(buffer.data(), amount);
            offset += amount;
        }
    }
    destination.finish();
    validate_map(output, canonical, game_engine, limits, canceled, policy);
    check_cancel(canceled);
    cleanup.keep = true;
}

void install_no_replace(const Path &temp, const Path &destination) {
    if (!std::filesystem::is_regular_file(std::filesystem::symlink_status(temp)))
        fail("Temporary map is not a regular file");
    if (std::filesystem::is_symlink(std::filesystem::symlink_status(temp.parent_path())))
        fail("Temporary map directory must not be a symlink");
#ifdef _WIN32
    if (!MoveFileExW(temp.c_str(), destination.c_str(), MOVEFILE_WRITE_THROUGH))
        throw std::system_error(static_cast<int>(GetLastError()), std::system_category(),
                                "Atomic no-replace map install failed");
#else
    if (link(temp.c_str(), destination.c_str()) != 0)
        throw std::system_error(errno, std::generic_category(),
                                "Atomic no-replace map install failed");
    if (unlink(temp.c_str()) != 0)
        throw std::system_error(errno, std::generic_category(),
                                "Installed map; temporary link cleanup failed");
#endif
}
} // namespace ChimeraFallback
