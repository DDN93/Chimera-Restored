// SPDX-License-Identifier: GPL-3.0-only
// Development-only integrated provider probe. Synthetic signed data, loopback.
#define WIN32_LEAN_AND_MEAN
#include <winsock2.h>
#include <windows.h>
#include "map_downloader/p2p/provider.hpp"
#include "map_downloader/p2p/seeding.hpp"
#include "map_downloader/p2p/crypto/monocypher-ed25519.h"
#include "map_downloader/p2p/transport/torrent.h"
#include <algorithm>
#include <array>
#include <chrono>
#include <fstream>
#include <iostream>
#include <iterator>
#include <set>
#include <stdexcept>
#include <string>
#include <thread>
extern "C" {
#include "map_downloader/p2p/transport/torrent_sha1.h"
}

namespace fs=std::filesystem;
using namespace std::chrono_literals;
namespace {
void require(bool ok,const std::string &message){if(!ok)throw std::runtime_error(message);}
std::string read(const fs::path &path){std::ifstream file(path,std::ios::binary);require(bool(file),"Cannot read fixture");return std::string(std::istreambuf_iterator<char>(file),std::istreambuf_iterator<char>());}
void write(const fs::path &path,const std::string &bytes){std::ofstream file(path,std::ios::binary);file.write(bytes.data(),static_cast<std::streamsize>(bytes.size()));require(bool(file),"Cannot write synthetic evidence");}
std::string hex(const unsigned char *data,std::size_t size){constexpr char h[]="0123456789abcdef";std::string out;for(std::size_t i=0;i<size;i++){out+=h[data[i]>>4];out+=h[data[i]&15];}return out;}
constexpr const char *filename="test_map.map";
constexpr std::uint32_t piece_length=262144;

std::shared_ptr<const ChimeraP2P::Catalog> signed_seed_catalog(const std::string &bytes,const std::string &info,
        const std::string &digest,const std::string &name=filename) {
    std::array<unsigned char,32> key_seed{};for(std::size_t i=0;i<key_seed.size();i++)key_seed[i]=static_cast<unsigned char>(i+1);
    std::array<unsigned char,64> secret{},signature{};ChimeraP2P::PublicKey key{};
    crypto_ed25519_key_pair(secret.data(),key.data(),key_seed.data());
    const auto document="# halo map torrents v1\n# serial 100\n"+name+"\t1234abcd\t"+std::to_string(bytes.size())+
        "\t262144\t"+info+"\tblake2b:"+digest+"\tshare:"+std::string(64,'a')+'\n';
    const auto message=std::string(ChimeraP2P::CATALOG_CONTEXT)+document;
    crypto_ed25519_sign(signature.data(),secret.data(),reinterpret_cast<const unsigned char*>(message.data()),message.size());
    return ChimeraP2P::authenticate_loopback_seed_catalog(document,hex(signature.data(),signature.size()),key);
}

#include "seed_rotation_test.inc"

int service_seed(const fs::path &root,const fs::path &fixture,const std::string &info,const std::string &digest,
                 bool exercise_profiles=false) {
    const auto maps=root/"My Games"/"Halo CE"/"chimera"/"maps";fs::create_directories(maps);const auto path=maps/filename;fs::copy_file(fixture,path);
    const auto catalog=signed_seed_catalog(read(fixture),info,digest);
    ChimeraP2P::SeedFile file{path,maps,filename,0x1234abcd,true};
    ChimeraP2P::SeedOptions options;options.user_opt_in=true;options.loopback_only=true;options.upload_limit=256U*1024U;
    constexpr std::uint32_t mib=1024U*1024U;
    std::atomic<std::uint32_t> active_limit{2*mib};
    if(exercise_profiles)options.live_upload_limit=&active_limit;
    const auto start=std::chrono::steady_clock::now();
    std::uint64_t last_sample=0;
    std::atomic_bool cancel=false;bool ready=false,write_blocked=false;unsigned rejected=0;std::uint64_t uploaded=0;
    std::jthread monitor([&](std::stop_token stop){const auto until=std::chrono::steady_clock::now()+45s;
        while(!stop.stop_requested()&&!fs::exists(root/"stop.seed")&&std::chrono::steady_clock::now()<until)std::this_thread::sleep_for(20ms);
        cancel=true;});
    ChimeraP2P::run_seeding(catalog,{file},options,cancel,[&](const auto &p){
        uploaded=p.uploaded;
        if(exercise_profiles && p.active && uploaded>last_sample) {
            const auto millis=std::chrono::duration_cast<std::chrono::milliseconds>(std::chrono::steady_clock::now()-start).count();
            std::cout<<"PROFILE_SAMPLE "<<millis<<' '<<uploaded<<' '<<active_limit.load()<<'\n'<<std::flush;
            last_sample=uploaded;
            active_limit.store(uploaded<6*mib || uploaded>=14*mib ? 2*mib : mib);
        }
        if(p.state==ChimeraP2P::SeedState::rejected){++rejected;std::cerr<<"REJECTED "<<p.message<<'\n';}
        if(p.active&&!ready){
            HANDLE attempt=CreateFileW(path.c_str(),GENERIC_WRITE,FILE_SHARE_READ|FILE_SHARE_WRITE|FILE_SHARE_DELETE,nullptr,OPEN_EXISTING,0,nullptr);
            write_blocked=attempt==INVALID_HANDLE_VALUE;if(attempt!=INVALID_HANDLE_VALUE)CloseHandle(attempt);
            require(write_blocked,"Active seed was not pinned against writes");
            std::cout<<"READY "<<p.port<<'\n'<<std::flush;ready=true;
        }
    });
    monitor.request_stop();require(ready&&write_blocked&&!rejected,"Seeding service rejected a valid selected file");
    std::cout<<"PINNED_FILE_WRITE_BLOCKED\nSEED_UPLOADED "<<uploaded<<'\n';return 0;
}

int parallel_receive(const fs::path &root,const fs::path &fixture,const std::string &info,const std::string &digest,std::uint16_t port) {
    const auto bytes=read(fixture);const auto catalog=signed_seed_catalog(bytes,info,digest);const auto &entry=catalog->entries[0];
    const auto local_maps=root/"maps";fs::create_directories(local_maps);write(local_maps/filename,bytes);
    ChimeraP2P::SeedFile local_file{local_maps/filename,local_maps,filename,0x1234abcd,true};
    ChimeraP2P::SeedOptions seed_options;seed_options.user_opt_in=true;seed_options.loopback_only=true;
    std::atomic_bool seed_cancel=false,seed_ready=false,seed_stopped=false,seed_failed=false;std::exception_ptr seed_error;
    std::jthread seed_worker([&]{try{ChimeraP2P::run_seeding(catalog,{local_file},seed_options,seed_cancel,[&](const auto &p){
        if(p.active)seed_ready=true;
        if(p.state==ChimeraP2P::SeedState::stopped)seed_stopped=true;
    });}catch(...){seed_error=std::current_exception();seed_failed=true;}});
    struct SeedStop {std::atomic_bool &cancel;std::jthread &worker;~SeedStop(){cancel=true;if(worker.joinable())worker.join();}} stop{seed_cancel,seed_worker};
    const auto deadline=std::chrono::steady_clock::now()+3s;
    while(!seed_ready&&!seed_failed&&std::chrono::steady_clock::now()<deadline)std::this_thread::sleep_for(20ms);
    if(seed_failed)std::rethrow_exception(seed_error);
    require(seed_ready,"Local explicit seed did not become ready before shared downloads");
    std::atomic_bool cancel=false,seen[2]{};std::atomic_bool overlap=false;
    std::exception_ptr errors[2];std::uint64_t have[2]{};std::thread workers[2];
    for(unsigned i=0;i<2;i++)workers[i]=std::thread([&,i]{try {
        const auto folder=root/std::to_string(i);fs::create_directories(folder);
        ChimeraP2P::download_map(entry,folder/filename,folder/"resume",cancel,[&](const auto &p){
            require(p.uploaded==0,"Download handle uploaded payload");have[i]=std::max(have[i],p.downloaded);seen[i]=true;
            if(seen[1-i]){overlap=true;seed_cancel=true;}
        },ChimeraFallback::ScenarioPolicy::multiplayer,port);
        require(read(folder/filename)==bytes,"Parallel installed bytes differ");
        require(!fs::exists(folder/"resume"/(info+".part")),"Parallel staging remains");
    }catch(...){errors[i]=std::current_exception();}});
    for(auto &worker:workers)worker.join();
    for(auto &error:errors)if(error)std::rethrow_exception(error);
    require(overlap&&have[0]==bytes.size()&&have[1]==bytes.size(),"Two native P2P handles did not make overlapping progress");
    require(seed_stopped,"Stopping a shared seed did not complete while downloads stayed active");
    std::cout<<"PASS TWO_CONCURRENT_P2P_HANDLES\nSEED_REMOVAL_KEPT_DOWNLOADS_ACTIVE\n";return 0;
}

int seed_guards(const fs::path &root,const fs::path &fixture,const std::string &info,const std::string &digest) {
    using namespace ChimeraP2P;const auto bytes=read(fixture);const auto maps=root/"maps";fs::create_directories(maps);
    const auto path=maps/filename;write(path,bytes);const auto catalog=signed_seed_catalog(bytes,info,digest);
    SeedFile file{path,maps,filename,0x1234abcd,true};SeedOptions options;options.user_opt_in=true;options.loopback_only=true;
    unsigned checks=0;
    auto denied=[&](std::shared_ptr<const Catalog> cat,SeedFile row,SeedOptions opts,const std::string &needle){
        std::atomic_bool cancel=false;bool active=false;std::string reason;
        try{run_seeding(std::move(cat),{row},opts,cancel,[&](const auto &p){if(p.active){active=true;cancel=true;}if(p.state==SeedState::rejected)reason=p.message;});}
        catch(const std::exception &e){reason=e.what();}
        require(!active&&reason.find(needle)!=reason.npos,"Seed guard failed: "+needle+"; actual="+reason);
        require(torrent_port()==0,"Rejected seed left a session running");++checks;
    };
    auto disabled=options;disabled.user_opt_in=false;denied(catalog,file,disabled,"opt-in");
    auto no_consent=file;no_consent.file_consent=false;denied(catalog,no_consent,options,"consent");
    denied(std::make_shared<Catalog>(*catalog),file,options,"authenticated catalog");
    denied(signed_seed_catalog(bytes,info,std::string(64,'1')),file,options,"signed catalog");
    denied(signed_seed_catalog(bytes,std::string(40,'1'),digest),file,options,"torrent");
    auto outside=file;outside.maps_root=root;denied(catalog,outside,options,"maps root");
    const auto other_maps=root/"My Games"/"Other Game"/"maps";fs::create_directories(other_maps);write(other_maps/filename,bytes);
    auto private_tree=file;private_tree.path=other_maps/filename;private_tree.maps_root=other_maps;
    denied(catalog,private_tree,options,"Protected");
    const auto official=maps/"bloodgulch.map";write(official,bytes);auto stock=file;stock.path=official;stock.filename="bloodgulch.map";
    denied(signed_seed_catalog(bytes,info,digest,"bloodgulch.map"),stock,options,"Official/resource");
    std::cout<<"PASS "<<checks<<" SEED_CONSENT_IDENTITY_PATH_GUARDS\n";return 0;
}

int seed(const fs::path &root,const fs::path &fixture,const std::string &info) {
    torrent_settings settings{};settings.allow_upload=1;settings.loopback_only=1;settings.maximum_peers=8;
    char error[256]{};require(torrent_start(&settings,error,sizeof(error)),error);
    const auto utf8=fixture.u8string();const auto handle=torrent_add(info.c_str(),filename,fs::file_size(fixture),piece_length,
        reinterpret_cast<const char*>(utf8.c_str()),1,error,sizeof(error));
    if(handle<0){torrent_stop();throw std::runtime_error(error);}
    const auto started=std::chrono::steady_clock::now();bool ready=false;std::uint64_t uploaded=0;
    while(std::chrono::steady_clock::now()-started<45s&&!fs::exists(root/"stop.seed")) {
        torrent_status status{};require(torrent_status_get(handle,&status)!=0,"Seed status lost");
        if(status.state==_torrent_state_failed){torrent_stop();throw std::runtime_error(status.detail);}
        uploaded=status.uploaded_bytes;
        if(status.state==_torrent_state_seeding&&!ready){std::cout<<"READY "<<torrent_port()<<'\n'<<std::flush;ready=true;}
        std::this_thread::sleep_for(20ms);
    }
    torrent_status final_status{};if(torrent_status_get(handle,&final_status))uploaded=final_status.uploaded_bytes;
    torrent_stop();std::cout<<"SEED_UPLOADED "<<uploaded<<'\n';return ready?0:2;
}

int receive(const std::string &mode,const fs::path &root,const fs::path &fixture,
            const std::string &info,const std::string &digest,std::uint16_t port) {
    require(mode=="success"||mode=="bad_digest"||mode=="resume","Unknown provider probe mode");
    const auto bytes=read(fixture);
    // The input geometry is already independently accepted before any transfer.
    ChimeraFallback::validate_map(fixture,"test_map","halom");
    std::array<unsigned char,32> key_seed{};for(std::size_t i=0;i<key_seed.size();i++)key_seed[i]=static_cast<unsigned char>(i+1);
    std::array<unsigned char,64> secret{},signature{};ChimeraP2P::PublicKey key{};
    crypto_ed25519_key_pair(secret.data(),key.data(),key_seed.data());
    // Nonzero and syntactically valid, so authentication/parsing succeeds and
    // the integrated provider must reject the complete downloaded file.
    const auto claimed=mode=="bad_digest"?std::string(64,'1'):digest;
    require(mode!="bad_digest"||claimed!=digest,"Wrong-digest fixture accidentally matches the file");
    const std::string document="# halo map torrents v1\n# serial 100\n"+std::string(filename)+"\t1234abcd\t"+
        std::to_string(bytes.size())+"\t262144\t"+info+"\tblake2b:"+claimed+"\tshare:"+std::string(64,'a')+'\n';
    const auto message=std::string(ChimeraP2P::CATALOG_CONTEXT)+document;
    crypto_ed25519_sign(signature.data(),secret.data(),reinterpret_cast<const unsigned char*>(message.data()),message.size());
    const auto encoded=hex(signature.data(),signature.size());ChimeraP2P::Catalog catalog;std::string error;
    const bool verified=ChimeraP2P::verify_catalog(document,encoded,{key},100,catalog,error);
    require(verified,"Synthetic signed catalog rejected: "+error);
    require(catalog.entries.size()==1,"Expected one authenticated test entry");
    write(root/"catalog.txt",document);write(root/"catalog.sig",encoded+"\n");write(root/"trusted_test_key.hex",hex(key.data(),key.size())+"\n");
    std::cout<<"SIGNED_CATALOG_VERIFIED\n";
    const auto cache=root/"resume",output=root/filename;fs::create_directories(cache);
    const auto partial=cache/(info+".part");
    if(mode=="resume") {require(bytes.size()>piece_length,"Fixture must contain multiple pieces");write(partial,bytes.substr(0,piece_length));}
    require(!fs::exists(output),"Output unexpectedly exists before transfer");
    std::atomic_bool canceled=false;std::uint64_t max_progress=0;bool rejected=false;
    try {
        ChimeraP2P::download_map(catalog.entries[0],output,cache,canceled,
            [&](const ChimeraFallback::Progress &p){max_progress=std::max(max_progress,p.downloaded);},
            ChimeraFallback::ScenarioPolicy::multiplayer,port);
    }catch(const std::exception &e) {
        if(mode!="bad_digest")throw;
        require(std::string(e.what()).find("do not match the signed catalog")!=std::string::npos,
            std::string("Wrong rejection reason: ")+e.what());rejected=true;std::cout<<"BAD_DIGEST_REJECTED "<<e.what()<<'\n';
    }
    require(max_progress==bytes.size(),"Full verified torrent transfer did not complete");
    if(mode=="bad_digest")require(rejected&&!fs::exists(output),"Wrong signed digest installed a file");
    else {require(read(output)==bytes,"Installed bytes differ from synthetic map");ChimeraFallback::validate_map(output,"test_map","halom");std::cout<<"INSTALLED_VALIDATED "<<bytes.size()<<'\n';}
    require(!fs::exists(partial),"Staging part was not consumed/removed");
    require(!fs::exists(cache/(info+".lock")),"Exclusive resume lock remains after provider return");
    require(!fs::exists(fs::path(output.string()+".p2p.part")),"Unexpected staging file remains");
    std::cout<<"STAGING_CLEAN\nMAX_PROGRESS "<<max_progress<<"\nPASS "<<mode<<'\n';return 0;
}
}
int main(int argc,char **argv) {
    try {
        if(argc!=8)throw std::runtime_error("Usage: provider_probe seed|success|bad_digest|resume case_root fixture infohash blake2b256 multiplayer loopback_port");
        const fs::path root(reinterpret_cast<const char8_t*>(argv[2])),fixture(reinterpret_cast<const char8_t*>(argv[3]));fs::create_directories(root);
        const auto raw_port=std::stoul(argv[7]);require(raw_port<=65535,"Invalid port");
        if(std::string(argv[1])=="seed")return seed(root,fixture,argv[4]);
        if(std::string(argv[1])=="service_seed")return service_seed(root,fixture,argv[4],argv[5]);
        if(std::string(argv[1])=="profiled_seed")return service_seed(root,fixture,argv[4],argv[5],true);
        if(std::string(argv[1])=="seed_guards")return seed_guards(root,fixture,argv[4],argv[5]);
        if(std::string(argv[1])=="rotation")return seed_rotation(root,fixture);
        require(raw_port>0,"A loopback seed port is mandatory; no public network mode in this probe");
        // argv[6] reserves an explicit scenario token to keep arguments auditable.
        require(std::string(argv[6])=="multiplayer","Only synthetic multiplayer fixtures are accepted");
        if(std::string(argv[1])=="parallel")return parallel_receive(root,fixture,argv[4],argv[5],static_cast<std::uint16_t>(raw_port));
        return receive(argv[1],root,fixture,argv[4],argv[5],static_cast<std::uint16_t>(raw_port));
    }catch(const std::exception &e){std::cerr<<"FAIL "<<e.what()<<'\n';return 1;}
}
