// SPDX-License-Identifier: GPL-3.0-only
// Synthetic maps only. No Halo installation, network, peers or proprietary data.
#include "map_downloader/installed_maps.hpp"
#include "map_downloader/p2p/catalog.hpp"
#ifndef NOMINMAX
#define NOMINMAX
#endif
#include <windows.h>
#include <winioctl.h>
#include <algorithm>
#include <array>
#include <fstream>
#include <iostream>
#include <stdexcept>
#include <vector>

namespace I = ChimeraInstalled;
namespace fs = std::filesystem;
using Bytes = std::vector<unsigned char>;
static unsigned checks = 0;
static void require(bool b, const std::string &what) {
    ++checks;
    if (!b) throw std::runtime_error(what);
}
static void p32(Bytes &b, unsigned at, unsigned n) {
    for (unsigned i = 0; i < 4; ++i) b.at(at + i) = static_cast<unsigned char>(n >> (8 * i));
}
static void p16(Bytes &b, unsigned at, unsigned n) {
    b.at(at) = static_cast<unsigned char>(n); b.at(at + 1) = static_cast<unsigned char>(n >> 8);
}
static Bytes map(const std::string &name, unsigned kind = 1) {
    Bytes b(0x2000, 0);
    p32(b,0,0x68656164); p32(b,4,0x261); p32(b,8,static_cast<unsigned>(b.size()));
    p32(b,0x10,0x800); p32(b,0x14,0x1000);
    std::copy(name.begin(),name.end(),b.begin()+0x20);
    p16(b,0x60,kind); p32(b,0x64,0x12345678); p32(b,0x7fc,0x666f6f74);
    p32(b,0x800,0x40440040); p32(b,0x804,0); p32(b,0x80c,1);
    p32(b,0x814,0x1900); p32(b,0x820,0x100); p32(b,0x824,0x74616773);
    p32(b,0x840,0x73636e72); p32(b,0x854,0x40440100); p32(b,0x858,0);
    p32(b,0x900+0x5a4,1); p32(b,0x900+0x5a8,0x40440700);
    p32(b,0xf00,0x1800); p32(b,0xf04,0x100);
    return b;
}
static void write(const fs::path &p, const Bytes &b) {
    std::ofstream f(p,std::ios::binary); f.write(reinterpret_cast<const char*>(b.data()),b.size());
    if (!f) throw std::runtime_error("fixture write failed");
}
static I::Record record(const I::Policy &p, const fs::path &path) {
    const auto inventory=I::scan(p);
    for (const auto &r:inventory.records) if(r.path==path) return r;
    throw std::runtime_error("fixture missing from inventory");
}
static std::string string_bytes(const Bytes &b) {
    return std::string(reinterpret_cast<const char*>(b.data()),b.size());
}
static bool junction(const fs::path &link,const fs::path &target) {
    if(!CreateDirectoryW(link.c_str(),nullptr)) return false;
    HANDLE h=CreateFileW(link.c_str(),GENERIC_WRITE,0,nullptr,OPEN_EXISTING,
        FILE_FLAG_BACKUP_SEMANTICS|FILE_FLAG_OPEN_REPARSE_POINT,nullptr);
    if(h==INVALID_HANDLE_VALUE) return false;
    const auto substitute=L"\\??\\"+target.native(), print=target.native();
    struct Buffer {
        DWORD tag; WORD length,reserved,sub_offset,sub_length,print_offset,print_length;
        wchar_t text[4096];
    } data{};
    data.tag=IO_REPARSE_TAG_MOUNT_POINT;
    data.sub_length=static_cast<WORD>(substitute.size()*sizeof(wchar_t));
    data.print_offset=static_cast<WORD>((substitute.size()+1)*sizeof(wchar_t));
    data.print_length=static_cast<WORD>(print.size()*sizeof(wchar_t));
    data.length=static_cast<WORD>(8+data.print_offset+data.print_length+sizeof(wchar_t));
    std::copy(substitute.begin(),substitute.end(),data.text);
    std::copy(print.begin(),print.end(),data.text+substitute.size()+1);
    DWORD returned=0;
    const bool ok=DeviceIoControl(h,FSCTL_SET_REPARSE_POINT,&data,data.length+8,
                                  nullptr,0,&returned,nullptr)!=FALSE;
    const auto error=GetLastError(); CloseHandle(h); SetLastError(error);
    return ok;
}
int main() {
    // The only recursively removed directory is this freshly created, verified
    // unique fixture directory under this executable's current build directory.
    const auto workspace=fs::absolute(fs::current_path());
    const auto temp=workspace/(L"installed-synthetic-"+std::to_wstring(GetCurrentProcessId())+L"-"+
                                std::to_wstring(GetTickCount64()));
    try {
        require(!fs::exists(temp),"unique fixture root");
        fs::create_directories(temp/L"maps");
        fs::create_directories(temp/fs::path(L"\u6e2c\u8a66")/L"maps");
        const auto root=temp/L"maps", second=temp/fs::path(L"\u6e2c\u8a66")/L"maps";
        I::Policy policy; policy.roots={root,second}; policy.playing_or_connecting=false;
        policy.loaded_map_known=true;
        const auto bytes=map("test_map");
        write(root/L"test_map.map",bytes); write(second/L"TEST_MAP.MAP",bytes);
        write(root/L"solo.map",map("solo",0)); write(root/L"ui.map",map("ui",2));
        write(root/L"renamed.map",map("a10",0));
        write(root/L"bitmaps.map",Bytes(64)); write(root/L"broken.map",Bytes(0x800));
        fs::create_directories(root/L"nested"); write(root/L"nested"/L"hidden.map",map("hidden"));
        fs::create_directories(root/L"directory.map");
        auto inv=I::scan(policy);
        require(inv.records.size()==8,"top-level .map inventory only");
        require(inv.diagnostics.empty(),"clean inventory diagnostics");
        require(!inv.canceled,"not canceled");
        auto r=record(policy,root/L"test_map.map");
        require(r.name=="test_map.map","UTF8 display name");
        require(r.physical_size==bytes.size(),"physical file length");
        require(r.version==0x12345678,"header checksum");
        require(r.kind==I::Kind::multiplayer && !r.compressed,"CE multiplayer kind");
        require(!r.protected_file,"custom file eligible for removal");
        require(r.duplicate_paths.size()==1 && r.duplicate_paths[0]==second/L"TEST_MAP.MAP",
                "case-insensitive cross-root duplicate");
        require(record(policy,root/L"solo.map").kind==I::Kind::single_player,"SP kind");
        require(record(policy,root/L"ui.map").protected_file,"UI protected");
        require(record(policy,root/L"renamed.map").protected_file,"renamed campaign protected");
        require(record(policy,root/L"bitmaps.map").protected_file,"resource protected");
        require(record(policy,root/L"broken.map").protected_file,"unknown header protected");
        require(record(policy,root/L"directory.map").protected_file,"directory rejected");
        auto repeated=policy; repeated.roots.push_back(root);
        require(I::scan(repeated).records.size()==inv.records.size(),"duplicate roots ignored");
        repeated=policy; repeated.roots={fs::path(root.native()+L"\\")};
        require(I::scan(repeated).records.size()==inv.records.size()-1,"trailing root separator supported");
        auto canceled=I::scan(policy,[]{return true;});
        require(canceled.canceled && canceled.records.empty(),"scan cancellation");
        auto custom=policy; custom.protected_names={"TEST_MAP.MAP"};
        require(record(custom,r.path).protected_file,"caller protected names");
        custom=policy; custom.active_paths={r.path};
        require(record(custom,r.path).protected_file,"active map protected");
        auto unknown=policy; unknown.playing_or_connecting=true; unknown.loaded_map_known=false;
        require(record(unknown,r.path).protected_file,"unknown loaded map fail closed");

        auto v=I::verify(r,policy);
        require(v.structural,"full structural verification");
        require(v.error.empty(),"structural verification has no error");
        require(!v.signed_identity && !v.eligible_for_sharing,"unsigned map never share-eligible");
        require(v.blake2b==ChimeraP2P::blake2b256_hex(string_bytes(bytes)),"streaming exact BLAKE2b");
        ChimeraP2P::Catalog catalog;
        ChimeraP2P::Entry entry; entry.filename=r.name; entry.version=r.version;
        entry.byte_size=bytes.size(); entry.blake2b=v.blake2b; catalog.entries.push_back(entry);
        v=I::verify(r,policy,&catalog);
        require(v.structural && v.signed_identity && v.eligible_for_sharing,"signed exact identity");
        catalog.entries[0].blake2b[0]=catalog.entries[0].blake2b[0]=='0'?'1':'0';
        v=I::verify(r,policy,&catalog);
        require(v.structural && !v.signed_identity && !v.eligible_for_sharing,"signed mismatch rejected");
        catalog.entries[0].blake2b=ChimeraP2P::blake2b256_hex(string_bytes(bytes));
        require(!I::verify(r,custom,&catalog).eligible_for_sharing,"loaded map never share eligible");
        require(!I::verify(r,policy,nullptr,[]{return true;}).structural,"verify cancellation");
        auto malformed=map("bad_tags"); p32(malformed,0x10,0xfffffff0);
        write(root/L"bad_tags.map",malformed);
        require(!I::verify(record(policy,root/L"bad_tags.map"),policy).structural,
                "valid header invalid tag range rejected");
        write(root/L"wrong_name.map",map("other_name"));
        require(!I::verify(record(policy,root/L"wrong_name.map"),policy).structural,
                "internal/filename mismatch rejected");

        I::Receipt receipt; std::string error;
        require(!I::quarantine(r,policy,false,receipt,error) && fs::exists(r.path),"explicit confirm required");
        require(!I::quarantine(r,unknown,true,receipt,error) && fs::exists(r.path),"unknown engine removal blocked");
        auto guard=policy; guard.playing_or_connecting=true;
        require(!I::quarantine(r,guard,true,receipt,error),"playing requires lifecycle guard");
        guard.commit_guard=[](const fs::path&,std::string &e){e="connecting now";return false;};
        require(!I::quarantine(r,guard,true,receipt,error) && error=="connecting now","lifecycle guard veto");
        unsigned guards=0;
        guard.commit_guard=[&](const fs::path&,std::string &e){
            if (++guards==2) { e="load began during destination setup"; return false; } return true;
        };
        require(!I::quarantine(r,guard,true,receipt,error) && guards==2 && fs::exists(r.path),
                "lifecycle guard checked immediately before mutation");
        require(!I::quarantine(record(policy,root/L"renamed.map"),policy,true,receipt,error),
                "original map cannot be removed");
        require(!I::quarantine(r,custom,true,receipt,error),"fresh active policy prevents removal");
        auto foreign=policy; foreign.roots={second};
        require(!I::quarantine(r,foreign,true,receipt,error),"unregistered root rejected");
        auto escaped=r; escaped.path=root/L"nested"/L"hidden.map";
        require(!I::quarantine(escaped,policy,true,receipt,error),"nested path rejected");
        auto stale=r; auto changed=bytes; changed.back()=1; write(r.path,changed);
        require(!I::quarantine(stale,policy,true,receipt,error),"changed identity rejected");
        r=record(policy,r.path);
        require(I::quarantine(r,policy,true,receipt,error),error.c_str());
        require(!fs::exists(r.path) && fs::exists(receipt.quarantined),"recoverable removal moved only custom");
        require(fs::exists(second/L"TEST_MAP.MAP"),"duplicate not automatically removed");
        require(receipt.quarantined.parent_path().parent_path()==root/L".chimera-map-quarantine",
                "quarantine stays below source root");
        require(I::scan(policy).records.size()==9,"quarantine excluded from nonrecursive inventory");
        require(!I::restore(receipt,policy,false,error),"restore confirmation required");
        auto forged=receipt; forged.quarantined=second/L"TEST_MAP.MAP";
        require(!I::restore(forged,policy,true,error),"restore rejects foreign path receipt");
        auto active_restore=policy; active_restore.active_paths={receipt.original};
        require(!I::restore(receipt,active_restore,true,error),"restore blocks newly loaded original path");
        write(r.path,map("test_map"));
        require(!I::restore(receipt,policy,true,error),"restore never replaces newer file");
        fs::remove(r.path);
        require(I::restore(receipt,policy,true,error),error.c_str());
        require(fs::exists(r.path) && !fs::exists(receipt.quarantined),"restore recovered original name");
        require(!I::restore(receipt,policy,true,error),"receipt cannot restore twice");

        write(root/L"linked.map",map("linked"));
        require(CreateHardLinkW((root/L"linked_alias.map").c_str(),(root/L"linked.map").c_str(),nullptr),
                "create synthetic hardlink");
        auto hard=record(policy,root/L"linked.map");
        require(hard.protected_file && hard.identity.links==2,"hardlink protected");
        require(!I::quarantine(hard,policy,true,receipt,error),"hardlink removal blocked");
        HANDLE busy=CreateFileW(r.path.c_str(),GENERIC_READ|GENERIC_WRITE,
            FILE_SHARE_READ|FILE_SHARE_WRITE,nullptr,OPEN_EXISTING,FILE_ATTRIBUTE_NORMAL,nullptr);
        require(busy!=INVALID_HANDLE_VALUE,"hold fixture write handle");
        require(!I::quarantine(record(policy,r.path),policy,true,receipt,error),
                "concurrently written map cannot move");
        CloseHandle(busy);
        const auto unicode=root/fs::path(L"\u6e2c\u8a66.map");
        write(unicode,map("unicode"));
        require(record(policy,unicode).name=="\xe6\xb8\xac\xe8\xa9\xa6.map",
                "non-ANSI filename retained as UTF8");
        auto baseline=temp/L"baseline_it"/L"maps"; fs::create_directories(baseline);
        write(baseline/L"test_map.map",bytes);
        auto protected_policy=policy; protected_policy.roots={baseline};
        require(record(protected_policy,baseline/L"test_map.map").protected_file,"baseline root protected");
        require(!I::quarantine(record(protected_policy,baseline/L"test_map.map"),protected_policy,true,
                               receipt,error),"baseline mutation denied");
        const auto portable_maps=temp/L"My Games"/L"Halo CE"/L"chimera"/L"maps";
        const auto profile_maps=temp/L"My Games"/L"Halo CE"/L"profiles"/L"maps";
        fs::create_directories(portable_maps);
        fs::create_directories(profile_maps);
        write(portable_maps/L"test_map.map",bytes);
        write(profile_maps/L"test_map.map",bytes);
        auto portable_policy=policy;
        portable_policy.roots={portable_maps};
        const auto portable=record(portable_policy,portable_maps/L"test_map.map");
        require(!portable.protected_file,"portable Chimera downloaded-map directory is manageable");
        require(I::quarantine(portable,portable_policy,true,receipt,error),"portable download quarantine: "+error);
        require(I::restore(receipt,portable_policy,true,error),"portable download restore: "+error);
        protected_policy.roots={profile_maps};
        require(record(protected_policy,profile_maps/L"test_map.map").protected_file,"portable profiles remain protected");
        // No elevation: developer mode may permit the synthetic symlink. If not,
        // the test reports the missing optional fixture rather than installing it.
        const auto link=root/L"link.map";
        if (CreateSymbolicLinkW(link.c_str(),(root/L"test_map.map").c_str(),2)) {
            auto sym=record(policy,link);
            require(sym.reparse && sym.protected_file,"symlink entry rejected");
            require(!I::quarantine(sym,policy,true,receipt,error),"symlink mutation denied");
            fs::remove(link);
        }
        else std::cout<<"SKIP optional symbolic-link fixture: Windows "<<GetLastError()<<"\n";
        const auto linked_root=temp/L"junction-maps";
        if (junction(linked_root,root)) {
            auto linked_policy=policy; linked_policy.roots={linked_root};
            const auto linked_inv=I::scan(linked_policy);
            require(linked_inv.records.empty() && !linked_inv.diagnostics.empty(),
                    "junction map root never followed");
            require(RemoveDirectoryW(linked_root.c_str()),"remove only synthetic junction");
            const auto quarantine_root=root/L".chimera-map-quarantine";
            const auto saved_quarantine=temp/L"saved-quarantine";
            fs::rename(quarantine_root,saved_quarantine);
            const auto outside_quarantine=temp/L"other-quarantine";
            fs::create_directory(outside_quarantine);
            require(junction(quarantine_root,outside_quarantine),"create quarantine junction fixture");
            require(!I::quarantine(record(policy,r.path),policy,true,receipt,error) && fs::exists(r.path),
                    "quarantine junction cannot redirect removal");
            require(fs::is_empty(outside_quarantine),"no writes through quarantine junction");
            require(RemoveDirectoryW(quarantine_root.c_str()),"remove only quarantine junction");
            fs::rename(saved_quarantine,quarantine_root);
        }
        else {
            std::cout<<"SKIP optional junction fixture: Windows "<<GetLastError()<<"\n";
            RemoveDirectoryW(linked_root.c_str());
        }
        const auto names=I::protected_map_names();
        require(std::find(names.begin(),names.end(),"c10")!=names.end(),"campaign denylist");
        require(std::find(names.begin(),names.end(),"bloodgulch")!=names.end(),"stock MP denylist");
        require(temp.parent_path()==workspace && temp.filename().native().rfind(L"installed-synthetic-",0)==0,
                "fixture cleanup target checked");
        fs::remove_all(temp);
        std::cout<<"PASS "<<checks<<" installed map synthetic checks; no game/network actions\n";
        return 0;
    }
    catch(const std::exception &e) {
        std::cerr<<"FAIL after "<<checks<<" checks: "<<e.what()<<"\n";
        std::cerr<<"Synthetic fixtures retained in "<<temp<<"\n";
        return 1;
    }
}
