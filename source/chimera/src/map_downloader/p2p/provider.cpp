// SPDX-License-Identifier: GPL-3.0-only
#include "provider.hpp"
#include "crypto/monocypher.h"
#include "../fallback/payload.hpp"
extern "C" {
#include "transport/torrent.h"
}
#define CURL_STATICLIB
#include "../catalog_http.hpp"
#include <curl/curl.h>
#define WIN32_LEAN_AND_MEAN
#include <winsock2.h>
#include <windows.h>
#include <algorithm>
#include <array>
#include <chrono>
#include <fstream>
#include <mutex>
#include <stdexcept>
#include <thread>

namespace ChimeraP2P {
    namespace {
        using Clock = std::chrono::steady_clock;
        using namespace std::chrono_literals;
        constexpr char index_url[] =
            "https://raw.githubusercontent.com/FractumSeraph/OpenCE/map-index/map_torrents.txt";
        constexpr char tracker_urls[] =
            "udp://halovps.fractumseraph.net:6969/announce,http://halovps.fractumseraph.net:6969/announce";
        constexpr char web_seed_url[] = "http://halomaps.fractumseraph.net/maps/";
        std::mutex catalog_mutex, session_mutex;
        std::shared_ptr<const Catalog> catalog;
        unsigned session_users=0, download_users=0, seed_users=0;
        bool session_loopback=false;
        struct SeedLimit { const void *owner;std::uint32_t rate;unsigned peers; };
        std::vector<SeedLimit> seed_limits;
        void apply_session_policy() {
            std::uint32_t rate=detail::maximum_upload;unsigned peers=12;
            for(const auto &limit:seed_limits){rate=std::min(rate,limit.rate);peers=std::min(peers,limit.peers);}
            torrent_set_limits(seed_users?static_cast<long>(rate):0,8L*1024L*1024L);
            torrent_set_peer_limit(static_cast<int>(peers));
            torrent_set_upload_enabled(seed_users!=0);
        }

        void check_cancel(const std::atomic_bool &cancel) {
            if (cancel.load(std::memory_order_relaxed)) {
                throw std::runtime_error("Canceled");
            }
        }


        struct StagedFile {
            std::filesystem::path path;
            bool keep = false;
            ~StagedFile() {
                std::error_code error;
                if (!keep) std::filesystem::remove(path, error);
            }
        };

        struct ExclusiveLease {
            HANDLE file = INVALID_HANDLE_VALUE;
            ~ExclusiveLease() { if (file != INVALID_HANDLE_VALUE) CloseHandle(file); }
        };

        void reject_reparse_point(const std::filesystem::path &path) {
            const auto attributes = GetFileAttributesW(path.c_str());
            if (attributes != INVALID_FILE_ATTRIBUTES && (attributes & FILE_ATTRIBUTE_REPARSE_POINT)) {
                throw std::runtime_error("BitTorrent cache path is a reparse point");
            }
        }

    }

    detail::SessionHandle::SessionHandle(bool loopback_only,bool seed,std::uint32_t upload_limit,unsigned peer_limit):seed_(seed) {
        std::lock_guard lock(session_mutex);
        if(seed?seed_users>=4:download_users>=2)throw std::runtime_error(seed?"Four seed slots are already active":"Two BitTorrent downloads are already active");
        if(session_users && session_loopback!=loopback_only)throw std::runtime_error("Cannot mix public and isolated loopback sessions");
        upload_limit=std::clamp(upload_limit,detail::minimum_upload,detail::maximum_upload);peer_limit=std::clamp(peer_limit,4U,16U);
        if(seed)seed_limits.push_back({this,upload_limit,peer_limit});
        try {
            if(!session_users) {
                torrent_settings settings{};char error[256]{};
                settings.trackers=loopback_only?"":tracker_urls;settings.web_seeds=loopback_only?"":web_seed_url;
                settings.dht=!loopback_only;settings.loopback_only=loopback_only;
                settings.allow_upload=seed;settings.maximum_peers=12;
                settings.upload_limit=static_cast<long>(upload_limit);settings.download_limit=8L*1024L*1024L;
                if(!torrent_start(&settings,error,sizeof(error)))throw std::runtime_error(error);
                session_loopback=loopback_only;
            }
            ++session_users;if(seed)++seed_users;else ++download_users;active_=true;
            apply_session_policy();
        }catch(...) {
            if(seed)seed_limits.erase(std::remove_if(seed_limits.begin(),seed_limits.end(),[&](const auto &s){return s.owner==this;}),seed_limits.end());
            throw;
        }
    }
    detail::SessionHandle::~SessionHandle() {
        if(!active_)return;
        std::lock_guard lock(session_mutex);
        if(handle_>=0)torrent_remove(handle_);
        if(seed_) {
            --seed_users;seed_limits.erase(std::remove_if(seed_limits.begin(),seed_limits.end(),[&](const auto &s){return s.owner==this;}),seed_limits.end());
        }else --download_users;
        if(!--session_users)torrent_stop();else apply_session_policy();
    }
    void detail::SessionHandle::add(const Entry &entry,const std::filesystem::path &path) {
        std::lock_guard lock(session_mutex);char error[256]{};
        if(handle_>=0)throw std::runtime_error("A session lease already owns a torrent");
        const auto utf8=path.u8string();
        handle_=torrent_add(entry.info_hash.c_str(),entry.filename.c_str(),entry.byte_size,entry.piece_length,
            reinterpret_cast<const char*>(utf8.c_str()),seed_,error,sizeof(error));
        if(handle_<0)throw std::runtime_error(error);
    }
    void detail::SessionHandle::set_upload_limit(std::uint32_t bytes_per_second) {
        std::lock_guard lock(session_mutex);
        for (auto &limit : seed_limits) {
            if (limit.owner == this) {
                const auto rate = std::clamp(bytes_per_second, minimum_upload, maximum_upload);
                if (limit.rate != rate) {
                    limit.rate = rate;
                    apply_session_policy();
                }
                return;
            }
        }
    }
    torrent_status detail::SessionHandle::status() const {
        torrent_status result{};
        if(handle_<0 || !torrent_status_get(handle_,&result))throw std::runtime_error("BitTorrent transfer was lost");
        return result;
    }
    void detail::SessionHandle::add_loopback_peer(std::uint16_t port) {
        if(port && handle_>=0)torrent_add_peer(handle_,htonl(INADDR_LOOPBACK),htons(port));
    }
    std::uint16_t detail::SessionHandle::port() const {return static_cast<std::uint16_t>(torrent_port());}

    std::shared_ptr<const Catalog> current_catalog() {
        std::lock_guard lock(catalog_mutex);
        return catalog;
    }

    std::shared_ptr<const Catalog> refresh_catalog(const std::atomic_bool &cancel) {
        const auto signature = ChimeraCatalogHttp::fetch(std::string(index_url) + ".sig", 4096, cancel);
        const auto bytes = ChimeraCatalogHttp::fetch(index_url, 16 * 1024 * 1024, cancel);
        auto candidate = std::make_shared<Catalog>();
        const auto previous = current_catalog();
        const auto floor = previous ? previous->serial : 0;
        std::string error;
        if (!verify_catalog(bytes, signature, default_fractum_keys(), floor, *candidate, error)) {
            throw std::runtime_error(error);
        }
        check_cancel(cancel);
        std::lock_guard lock(catalog_mutex);
        if (!catalog || candidate->serial > catalog->serial) catalog = std::move(candidate);
        return catalog;
    }

    void verify_file_identity(const Entry &entry, const std::filesystem::path &path,
                              const std::atomic_bool &cancel) {
        if (entry.blake2b.size() != 64 || std::filesystem::file_size(path) != entry.byte_size) {
            throw std::runtime_error("Map size or signed digest does not match the catalog");
        }
        std::ifstream file(path, std::ios::binary);
        if (!file) throw std::runtime_error("Could not read the completed map for hashing");
        std::array<std::uint8_t, 32768> block{};
        std::array<std::uint8_t, 32> digest{};
        crypto_blake2b_ctx hash;
        crypto_blake2b_init(&hash, digest.size());
        std::uint64_t total = 0;
        while (file.read(reinterpret_cast<char *>(block.data()), block.size()) || file.gcount()) {
            check_cancel(cancel);
            const auto size = static_cast<std::size_t>(file.gcount());
            total += size;
            if (total > entry.byte_size) throw std::runtime_error("Map was changed while hashing");
            crypto_blake2b_update(&hash, block.data(), size);
        }
        if (!file.eof() || total != entry.byte_size) throw std::runtime_error("Map hashing stopped early");
        crypto_blake2b_final(&hash, digest.data());
        constexpr char hex[] = "0123456789abcdef";
        std::string encoded;
        for (auto byte : digest) {
            encoded += hex[byte >> 4];
            encoded += hex[byte & 15];
        }
        if (encoded != entry.blake2b) throw std::runtime_error("Map bytes do not match the signed catalog");
    }

    void download_map(const Entry &entry, const std::filesystem::path &output,
                      const std::filesystem::path &resume_root, std::atomic_bool &cancel,
                      const ChimeraFallback::ProgressCallback &progress, ChimeraFallback::ScenarioPolicy policy,
                      std::uint16_t loopback_peer_port) {
        check_cancel(cancel);
        if (entry.family != Family::custom_edition || entry.byte_size > ChimeraFallback::Limits{}.max_map_bytes) {
            throw std::runtime_error("This catalog entry cannot be installed by the CE map downloader");
        }
        using namespace std::filesystem;
        auto path = output;
        path += ".p2p.part";
        ExclusiveLease lease;
        std::uintmax_t prior_size = 0;
        if (!resume_root.empty()) {
            if (entry.info_hash.size() != 40 ||
                !std::all_of(entry.info_hash.begin(), entry.info_hash.end(), [](char c) {
                    return (c >= '0' && c <= '9') || (c >= 'a' && c <= 'f');
                })) throw std::runtime_error("Invalid torrent identity for resume cache");
            create_directories(resume_root);
            reject_reparse_point(resume_root);
            path = resume_root / (entry.info_hash + ".part");
            const auto lockfile = resume_root / (entry.info_hash + ".lock");
            reject_reparse_point(lockfile);
            lease.file = CreateFileW(lockfile.c_str(), GENERIC_WRITE | DELETE, 0, nullptr, OPEN_ALWAYS,
                                     FILE_FLAG_OPEN_REPARSE_POINT | FILE_FLAG_DELETE_ON_CLOSE, nullptr);
            if (lease.file == INVALID_HANDLE_VALUE) throw std::runtime_error("The partial download is in use");
            reject_reparse_point(path);
            const auto prior = symlink_status(path);
            if (is_regular_file(prior)) {
                prior_size = file_size(path);
                if (prior_size > entry.byte_size) throw std::runtime_error("Partial file exceeds the signed size");
            } else if (prior.type() != file_type::not_found) {
                throw std::runtime_error("Resume path is not a regular file");
            } else {
                std::size_t active_partials = 0;
                for (const auto &file : directory_iterator(resume_root)) {
                    if (file.path().extension() == ".part" && ++active_partials >= 8) {
                        throw std::runtime_error("BitTorrent resume cache is full");
                    }
                }
            }
        } else if (symlink_status(path).type() != file_type::not_found) {
            throw std::runtime_error("BitTorrent staging name is already in use");
        }
        if (space(path.parent_path()).available < entry.byte_size - prior_size) {
            throw std::runtime_error("Insufficient space for the map");
        }
        StagedFile staging{path, !resume_root.empty()};
        {
            detail::SessionHandle session(loopback_peer_port!=0,false);
            session.add(entry,path);session.add_loopback_peer(loopback_peer_port);
            const auto start = Clock::now();
            auto last_progress = start;
            std::uint64_t have = 0;
            for (;;) {
                check_cancel(cancel);
                const auto status=session.status();
                if (progress) {
                    ChimeraFallback::Progress p{status.have_bytes,entry.byte_size,double(std::max(0L,status.download_rate)),"BitTorrent",status.detail};
                    p.uploaded=status.uploaded_bytes;p.upload_bytes_per_second=double(std::max(0L,status.upload_rate));
                    p.peers=static_cast<unsigned>(std::max(0,status.peers_connected));p.seeds=static_cast<unsigned>(std::max(0,status.seeds_connected));
                    progress(p);
                }
                if (status.state == _torrent_state_seeding) break;
                if (status.state == _torrent_state_failed) throw std::runtime_error(status.detail);
                const auto now = Clock::now();
                if (status.have_bytes > have) {
                    have = status.have_bytes;
                    last_progress = now;
                }
                if (now - last_progress > (have ? 25s : 18s) || now - start > 10min) {
                    throw std::runtime_error("BitTorrent has no usable progress");
                }
                std::this_thread::sleep_for(125ms);
            }
        }
        try {
            verify_file_identity(entry, path, cancel);
            const auto name = std::filesystem::path(entry.filename).stem().string();
            ChimeraFallback::validate_map(path, name, "halom", {}, [&] { return cancel.load(); }, policy);
        } catch (...) {
            if (!cancel.load()) staging.keep = false;
            throw;
        }
        check_cancel(cancel);
        ChimeraFallback::install_no_replace(path, output);
    }
}
