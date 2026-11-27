// SPDX-License-Identifier: GPL-3.0-only
#include "seeding.hpp"
#define WIN32_LEAN_AND_MEAN
#include <windows.h>
#include <algorithm>
#include <array>
#include <chrono>
#include <deque>
#include <fstream>
#include <mutex>
#include <set>
#include <stdexcept>
#include <thread>

namespace ChimeraP2P {
namespace {
using namespace std::chrono_literals;
std::mutex test_catalog_mutex;
std::vector<std::weak_ptr<const Catalog>> test_catalogs;
bool loopback_authenticated(const std::shared_ptr<const Catalog> &catalog) {
    std::lock_guard lock(test_catalog_mutex);
    test_catalogs.erase(std::remove_if(test_catalogs.begin(),test_catalogs.end(),[](const auto &p){return p.expired();}),test_catalogs.end());
    return std::any_of(test_catalogs.begin(),test_catalogs.end(),[&](const auto &p){return p.lock()==catalog;});
}
std::string lower(std::string text){for(auto &c:text)if(c>='A'&&c<='Z')c=static_cast<char>(c-'A'+'a');return text;}
bool protected_name(const std::string &name) {
    static constexpr const char *protected_names[]={"a10","a30","a50","b30","b40","c10","c20","c40","d20","d40",
        "beavercreek","bloodgulch","boardingaction","carousel","chillout","damnation","dangercanyon","deathisland",
        "gephyrophobia","hangemhigh","icefields","infinity","longest","prisoner","putput","ratrace","sidewinder","timberland","wizard",
        "battlecreek","chiron","derelict","training","ui","bitmaps","sounds","loc","shared","single_player_shared","mainmenu"};
    const auto folded=lower(name);
    return std::any_of(std::begin(protected_names),std::end(protected_names),[&](const auto *p){return folded==p;});
}
void plain_path(const std::filesystem::path &path,const std::filesystem::path &allowed_my_games) {
    std::filesystem::path part;
    for(const auto &component:path) {
        part/=component;if(part==path.root_name())continue;
        const auto text=component.u8string();const auto name=lower(std::string(reinterpret_cast<const char*>(text.data()),text.size()));
        const bool application_maps=name=="my games"&&!allowed_my_games.empty()&&
            CompareStringOrdinal(part.c_str(),-1,allowed_my_games.c_str(),-1,TRUE)==CSTR_EQUAL;
        if((name=="my games"&&!application_maps)||name=="profiles"||name=="savegames"||name=="dedicated server"||name.starts_with("baseline_"))
            throw std::runtime_error("Protected game/profile/baseline path cannot be seeded");
        const auto attributes=GetFileAttributesW(part.c_str());
        if(attributes==INVALID_FILE_ATTRIBUTES || (attributes&FILE_ATTRIBUTE_REPARSE_POINT))
            throw std::runtime_error("Seed path is missing or traverses a reparse point");
    }
}
struct ReadLease {
    HANDLE file=INVALID_HANDLE_VALUE;
    ReadLease(const std::filesystem::path &path,const std::filesystem::path &maps_root,const Entry &entry) {
        const auto root=maps_root.lexically_normal(),source=path.lexically_normal();
        if(!root.is_absolute()||!source.is_absolute()||root.root_name().native().starts_with(L"\\\\"))
            throw std::runtime_error("Seed requires an absolute local maps root");
        const auto drive=GetDriveTypeW(root.root_path().c_str());
        if(drive!=DRIVE_FIXED&&drive!=DRIVE_REMOVABLE&&drive!=DRIVE_RAMDISK)throw std::runtime_error("Network/device roots cannot be seeded");
        if(CompareStringOrdinal(root.filename().c_str(),-1,L"maps",-1,TRUE)!=CSTR_EQUAL)
            throw std::runtime_error("Seed maps root must be a directory named maps");
        std::filesystem::path application_my_games;auto ancestor=root;bool application_layout=true;
        for(const auto *name:{L"maps",L"chimera",L"Halo CE",L"My Games"}) {
            if(CompareStringOrdinal(ancestor.filename().c_str(),-1,name,-1,TRUE)!=CSTR_EQUAL){application_layout=false;break;}
            if(std::wstring_view(name)==L"My Games")application_my_games=ancestor;
            ancestor=ancestor.parent_path();
        }
        if(!application_layout)application_my_games.clear();
        plain_path(root,application_my_games);plain_path(source,application_my_games);
        if(!std::filesystem::equivalent(source.parent_path(),root))throw std::runtime_error("Seed is outside its explicit maps root");
        const auto physical_root=std::filesystem::canonical(root);
        const std::filesystem::path expected(reinterpret_cast<const char8_t*>(entry.filename.c_str()));
        if(CompareStringOrdinal(source.filename().c_str(),-1,expected.c_str(),-1,TRUE)!=CSTR_EQUAL)
            throw std::runtime_error("Seed filename does not match authenticated identity");
        file=CreateFileW(source.c_str(),GENERIC_READ,FILE_SHARE_READ,nullptr,OPEN_EXISTING,
            FILE_FLAG_OPEN_REPARSE_POINT|FILE_FLAG_SEQUENTIAL_SCAN,nullptr);
        if(file==INVALID_HANDLE_VALUE)throw std::runtime_error("Seed cannot be pinned read-only against writes/replacement");
        BY_HANDLE_FILE_INFORMATION info{};
        if(!GetFileInformationByHandle(file,&info)||GetFileType(file)!=FILE_TYPE_DISK||info.nNumberOfLinks!=1||
            (info.dwFileAttributes&(FILE_ATTRIBUTE_DIRECTORY|FILE_ATTRIBUTE_REPARSE_POINT|FILE_ATTRIBUTE_SPARSE_FILE|FILE_ATTRIBUTE_OFFLINE))||
            ((std::uint64_t(info.nFileSizeHigh)<<32)|info.nFileSizeLow)!=entry.byte_size) {
            CloseHandle(file);file=INVALID_HANDLE_VALUE;throw std::runtime_error("Seed is not a plain, single-link file of the signed size");
        }
        std::array<wchar_t,32768> final_name{};
        const auto length=GetFinalPathNameByHandleW(file,final_name.data(),static_cast<DWORD>(final_name.size()),FILE_NAME_NORMALIZED|VOLUME_NAME_DOS);
        std::wstring resolved=length&&length<final_name.size()?std::wstring(final_name.data(),length):std::wstring();
        if(resolved.starts_with(L"\\\\?\\"))resolved.erase(0,4);
        const auto final_parent=std::filesystem::path(resolved).parent_path();
        if(resolved.empty()||CompareStringOrdinal(final_parent.c_str(),-1,physical_root.c_str(),-1,TRUE)!=CSTR_EQUAL) {
            CloseHandle(file);file=INVALID_HANDLE_VALUE;throw std::runtime_error("Seed final handle escaped its checked maps root");
        }
    }
    ~ReadLease(){if(file!=INVALID_HANDLE_VALUE)CloseHandle(file);}
    ReadLease(const ReadLease&)=delete;
};
std::uint32_t word(const unsigned char *p){return std::uint32_t(p[0])|(std::uint32_t(p[1])<<8)|(std::uint32_t(p[2])<<16)|(std::uint32_t(p[3])<<24);}
void verify_seed(const Entry &entry,const SeedFile &file,const std::atomic_bool &cancel) {
    if(!file.file_consent)throw std::runtime_error("Per-file upload consent is missing");
    if(entry.family!=Family::custom_edition || protected_name(std::filesystem::path(entry.filename).stem().string()))
        throw std::runtime_error("Official/resource files cannot be seeded");
    std::array<unsigned char,2048> header{};std::ifstream input(file.path,std::ios::binary);
    input.read(reinterpret_cast<char*>(header.data()),header.size());
    if(input.gcount()!=static_cast<std::streamsize>(header.size())||word(header.data()+4)!=0x261)
        throw std::runtime_error("Only plain native CE maps can be seeded");
    const auto end=std::find(header.begin()+0x20,header.begin()+0x40,0);
    if(end==header.begin()+0x40||protected_name(std::string(header.begin()+0x20,end)))throw std::runtime_error("Protected or invalid native map identity");
    if(word(header.data()+0x64)!=entry.version)throw std::runtime_error("Native checksum differs from the signed catalog");
    verify_file_identity(entry,file.path,cancel);
    ChimeraFallback::validate_map(file.path,std::filesystem::path(entry.filename).stem().string(),"halom",{},[&]{return cancel.load();},ChimeraFallback::ScenarioPolicy::campaign_or_multiplayer);
}
struct Task {
    SeedProgress progress;
    const SeedFile *source = nullptr;
    std::chrono::steady_clock::time_point started, last_upload;
    std::unique_ptr<ReadLease> file;
    std::unique_ptr<detail::SessionHandle> session;
};
void release_task(Task &task, SeedState state, std::string message, const SeedProgressCallback &callback) {
    task.session.reset();
    task.file.reset();
    task.progress.active = false;
    task.progress.state = state;
    task.progress.message = std::move(message);
    if (callback) callback(task.progress);
}
}
std::shared_ptr<const Catalog> authenticate_loopback_seed_catalog(std::string_view document,std::string_view signature,const PublicKey &key) {
    auto parsed=std::make_shared<Catalog>();std::string error;
    if(!verify_catalog(document,signature,{key},0,*parsed,error))throw std::runtime_error(error);
    std::lock_guard lock(test_catalog_mutex);
    test_catalogs.erase(std::remove_if(test_catalogs.begin(),test_catalogs.end(),[](const auto &p){return p.expired();}),test_catalogs.end());
    if(test_catalogs.size()>=16)throw std::runtime_error("Too many retained loopback test catalogs");
    test_catalogs.push_back(parsed);return parsed;
}
void run_seeding(std::shared_ptr<const Catalog> catalog,const std::vector<SeedFile> &selected,const SeedOptions &options,
                 std::atomic_bool &cancel,const SeedProgressCallback &callback) {
    if(!options.user_opt_in)throw std::runtime_error("Global upload opt-in is disabled");
    if(!catalog || (catalog!=current_catalog() && !(options.loopback_only&&loopback_authenticated(catalog))))
        throw std::runtime_error("Seeding requires the current authenticated catalog");
    using Clock = std::chrono::steady_clock;
    const auto rotation = options.loopback_only && options.loopback_rotation.count() > 0
        ? options.loopback_rotation : std::chrono::milliseconds(2min);
    auto next_rotation = Clock::now() + rotation;
    auto budget = [&] {
        return options.live_upload_limit ? options.live_upload_limit->load() : options.upload_limit;
    };
    std::vector<std::unique_ptr<Task>> tasks;
    std::deque<const SeedFile *> waiting;
    std::set<std::string> identities;
    // Deduplicate once, independent of how many times the same slot is rotated.
    for (const auto &selection : selected) {
        if (cancel.load()) return;
        std::string error;
        const auto *entry = catalog->find(selection.filename, selection.checksum, error);
        if (!selection.file_consent) error = "Per-file upload consent is missing";
        else if (entry && !identities.insert(entry->info_hash).second) error = "Duplicate seed selection";
        if (!error.empty() || !entry) {
            SeedProgress p;
            p.path = selection.path;
            p.state = SeedState::rejected;
            p.message = std::move(error);
            if (callback) callback(p);
        } else {
            waiting.push_back(&selection);
        }
    }
    auto start_task = [&](const SeedFile &selection) {
        auto task = std::make_unique<Task>();
        task->source = &selection;
        task->progress.path = selection.path;
        try {
            if(!selection.file_consent)throw std::runtime_error("Per-file upload consent is missing");
            std::string error;const auto *entry=catalog->find(selection.filename,selection.checksum,error);
            if(!entry)throw std::runtime_error(error);
            task->progress.id=entry->info_hash;
            task->progress.state=SeedState::verifying;task->progress.message="Verifying signed file identity";
            if(callback)callback(task->progress);
            task->file=std::make_unique<ReadLease>(selection.path,selection.maps_root,*entry);
            verify_seed(*entry,selection,cancel);
            if(cancel.load())return;
            task->session=std::make_unique<detail::SessionHandle>(options.loopback_only,true,budget(),options.peer_limit);
            task->session->add(*entry,selection.path);
            task->progress.port=task->session->port();task->progress.state=SeedState::checking;
            task->progress.message="Checking native torrent info hash";
            task->started = task->last_upload = Clock::now();
            tasks.push_back(std::move(task));
        }catch(const std::exception &e) {
            if (!cancel.load()) release_task(*task, SeedState::rejected, e.what(), callback);
        }
    };
    std::uint32_t applied_budget = budget();
    while (!cancel.load() && (!tasks.empty() || !waiting.empty())) {
        const auto current_budget = budget();
        if (current_budget != applied_budget) {
            for (auto &task : tasks) task->session->set_upload_limit(current_budget);
            applied_budget = current_budget;
        }
        if (tasks.size() < 4 && !waiting.empty()) {
            const auto *next = waiting.front();
            waiting.pop_front();
            start_task(*next);
        }
        const auto now = Clock::now();
        auto waiting_slots = now >= next_rotation ? waiting.size() : 0;
        if (now >= next_rotation) next_rotation = now + rotation;
        for(auto it=tasks.begin();it!=tasks.end();) {
            auto &task=**it;
            try {
                const auto status=task.session->status();
                if(status.state==_torrent_state_failed)throw std::runtime_error(status.detail);
                task.progress.active=status.state==_torrent_state_seeding;
                task.progress.state=task.progress.active?SeedState::seeding:SeedState::checking;
                task.progress.message=status.detail;
                if (task.progress.uploaded != status.uploaded_bytes) task.last_upload = now;
                task.progress.uploaded=status.uploaded_bytes;
                task.progress.upload_bytes_per_second=double(std::max(0L,status.upload_rate));
                task.progress.peers=static_cast<unsigned>(std::max(0,status.peers_connected));
                task.progress.seeds=static_cast<unsigned>(std::max(0,status.seeds_connected));
                if(callback)callback(task.progress);
                // Only replace as many idle slots as have an actual waiting map.
                // Give productive peers up to 15 windows (30 min in production).
                if (waiting_slots && ((task.progress.active && now - task.last_upload >= rotation) ||
                                      now - task.started >= 15 * rotation)) {
                    waiting.push_back(task.source);
                    release_task(task, SeedState::stopped, "Sharing slot rotated", callback);
                    --waiting_slots;
                    it = tasks.erase(it);
                    continue;
                }
                ++it;
            }catch(const std::exception &e) {
                release_task(task, SeedState::rejected, e.what(), callback);
                it=tasks.erase(it);
            }
        }
        std::this_thread::sleep_for(125ms);
    }
    for(auto &task:tasks) {
        try {
            const auto final_status=task->session->status();
            task->progress.uploaded=final_status.uploaded_bytes;
            task->progress.upload_bytes_per_second=double(std::max(0L,final_status.upload_rate));
            task->progress.peers=static_cast<unsigned>(std::max(0,final_status.peers_connected));
            task->progress.seeds=static_cast<unsigned>(std::max(0,final_status.seeds_connected));
        }catch(...) {}
        release_task(*task, SeedState::stopped, "Upload stopped", callback);
    }
}
}
