// SPDX-License-Identifier: GPL-3.0-only
#include "map_downloader/signed_collections.hpp"
#include "map_downloader/p2p/crypto/monocypher-ed25519.h"
#include "chimera/settings_panels/custom_content.hpp"
#ifndef NOMINMAX
#define NOMINMAX
#endif
#include <windows.h>
#include <array>
#include <fstream>
#include <iostream>
#include <iterator>
#include <stdexcept>

namespace {
    namespace Signed = ChimeraCollections::Signed;
    using Path = std::filesystem::path;
    const std::string document = R"({"schema_version":1,"collections":[{"id":"test","kind":"campaign","title":"Test","maps":[{"name":"alpha","title":"Level A","blake2b":"c111111111111111111111111111111111111111111111111111111111111111"}]}]})";

    unsigned checks = 0;
    void require(bool ok, const std::string &test) {
        if (!ok) throw std::runtime_error(test);
        ++checks;
    }

    struct TestKey {
        std::array<std::uint8_t, 64> secret{};
        Signed::PublicKey pub{};
        TestKey() {
            std::array<std::uint8_t, 32> test_seed{};
            test_seed.fill(0xab); // Deterministic unit-test key; local fixtures only.
            crypto_ed25519_key_pair(secret.data(), pub.data(), test_seed.data());
        }
        std::string sign(std::string serial, std::string_view doc = document,
                         std::string_view domain = Signed::context) const {
            const std::string body = serial + "\n" + std::string(doc);
            const std::string message = std::string(domain) + body;
            std::array<std::uint8_t, 64> sig{};
            crypto_ed25519_sign(sig.data(), secret.data(), reinterpret_cast<const std::uint8_t *>(message.data()), message.size());
            constexpr char digits[] = "0123456789abcdef";
            std::string result(Signed::context);
            for (auto byte : sig) {
                result.push_back(digits[byte >> 4]);
                result.push_back(digits[byte & 15]);
            }
            return result + "\n" + body;
        }
    };

    HANDLE spawn_writer(const Path &cache, unsigned serial) {
        wchar_t program[MAX_PATH]{};
        if (!GetModuleFileNameW(nullptr, program, MAX_PATH)) throw std::runtime_error("Cannot locate test executable");
        std::wstring command = L"\"" + std::wstring(program) + L"\" --write \"" + cache.native() +
                               L"\" " + std::to_wstring(serial);
        STARTUPINFOW startup{};
        startup.cb = sizeof(startup);
        PROCESS_INFORMATION child{};
        if (!CreateProcessW(program, command.data(), nullptr, nullptr, FALSE, CREATE_NO_WINDOW,
                            nullptr, nullptr, &startup, &child))
            throw std::runtime_error("Cannot launch concurrent cache writer");
        CloseHandle(child.hThread);
        return child.hProcess;
    }

    std::string read(const Path &p) {
        std::ifstream f(p, std::ios::binary);
        if (!f) throw std::runtime_error("Cannot open file");
        return {std::istreambuf_iterator<char>(f), std::istreambuf_iterator<char>()};
    }

    void run(const Path &cache) {
        TestKey key;
        std::string error;
        const auto release = key.sign("4");
        Signed::Snapshot snapshot;
        require(Signed::verify(release,key.pub,4,snapshot,error) && snapshot.serial == 4 &&
                snapshot.document == document && snapshot.catalog.collections.size() == 1,"accept signed envelope");
        std::vector<Chimera::CustomContent::Definition> local;
        require(Chimera::CustomContent::parse_catalog(snapshot.local_document,local,error) &&
                local.size() == 1 && local[0].missions[0].title == "Level A", "native Local projection");
        const auto original_local = snapshot.local_document;
        auto rejected = [&](std::string bytes, const char *reason) {
            require(!Signed::verify(bytes,key.pub,1,snapshot,error) && !error.empty() &&
                    snapshot.serial == 4 && snapshot.document == document &&
                    snapshot.local_document == original_local,reason);
        };
        rejected(release + " ", "payload mutation");
        rejected(release.substr(0,release.size()-1), "truncation");
        auto bad_sig = release;
        bad_sig[Signed::context.size()] = 'g';
        rejected(bad_sig, "malformed signature");
        rejected(key.sign("4",document,ChimeraP2P::CATALOG_CONTEXT), "separate signing domains");
        rejected(key.sign("04"), "canonical serial");
        rejected(key.sign("0"), "zero serial");
        rejected(key.sign("9007199254740992"), "serial above publisher limit");
        rejected(std::string(Signed::max_bundle_bytes+1,'x'), "bounded envelope");
        rejected(key.sign("4", document + '\0'), "signed embedded NUL");
        rejected(key.sign("4","{\"schema_version\":2,\"collections\":[]}"), "signed unsupported schema");
        auto invalid_local=document;
        invalid_local.replace(invalid_local.find("alpha"),5,"a b");
        rejected(key.sign("4",invalid_local), "signed invalid local code");
        require(!Signed::verify(release,Signed::PublicKey{},1,snapshot,error), "empty key rejected");
        auto wrong_key=key.pub;
        wrong_key[8]^=1;
        require(!Signed::verify(release,wrong_key,1,snapshot,error), "wrong publisher");
        require(!Signed::verify(release,key.pub,5,snapshot,error), "minimum release serial");
        require(!Signed::read_cache(cache,key.pub,1,snapshot,error), "first offline startup");
        require(Signed::accept(cache,release,key.pub,4,snapshot,error), "first verified installation: " + error);
        require(read(cache)==release,"signed envelope persisted byte for byte");
        const auto timestamp=std::filesystem::last_write_time(cache);
        require(Signed::accept(cache,release,key.pub,1,snapshot,error) &&
                std::filesystem::last_write_time(cache)==timestamp,"same release skips replacement");
        Signed::Snapshot restarted;
        require(!Signed::accept(cache,key.sign("3"),key.pub,1,restarted,error) && read(cache)==release,
                "rollback rejected after process restart");
        require(!Signed::accept(cache,key.sign("4",document+"\n"),key.pub,1,restarted,error) && read(cache)==release,
                "same serial different exact bytes rejected");
        require(!Signed::accept(cache,release+" ",key.pub,1,restarted,error) && read(cache)==release,
                "tampering keeps previous cache");
        require(Signed::read_cache(cache,key.pub,4,restarted,error) && restarted.serial==4, "offline cached catalog");
        HANDLE deny_replace=CreateFileW(cache.c_str(), GENERIC_READ, FILE_SHARE_READ, nullptr, OPEN_EXISTING,0,nullptr);
        require(deny_replace!=INVALID_HANDLE_VALUE,"open cache with replacement denied");
        const bool installed=Signed::accept(cache,key.sign("5"),key.pub,1,restarted,error);
        CloseHandle(deny_replace);
        require(!installed && restarted.serial==4 && read(cache)==release,"interrupted publication keeps previous state");
        require(Signed::accept(cache,key.sign("5"),key.pub,5,restarted,error) && restarted.serial==5,
                "install newer release above previous floor");

        HANDLE children[] = {spawn_writer(cache,10),spawn_writer(cache,9),spawn_writer(cache,11)};
        const DWORD waited=WaitForMultipleObjects(3,children,TRUE,10000);
        bool succeeded=waited==WAIT_OBJECT_0;
        for(auto child : children) {
            DWORD code=1;
            succeeded = GetExitCodeProcess(child,&code) && code==0 && succeeded;
            CloseHandle(child);
        }
        require(succeeded,"three competing publisher processes finish");
        require(Signed::read_cache(cache,key.pub,1,restarted,error) && restarted.serial==11 &&
                read(cache)==key.sign("11"),"latest serial wins concurrent publication");
        std::ofstream(cache,std::ios::trunc | std::ios::binary) << "interrupted data";
        require(!Signed::read_cache(cache,key.pub,1,restarted,error) && restarted.serial==11,
                "corrupt cache cannot replace in-memory snapshot");
        require(!Signed::accept(cache,key.sign("10"),key.pub,1,restarted,error),
                "in-memory serial protects repair");
        require(Signed::accept(cache,key.sign("12"),key.pub,1,restarted,error) && restarted.serial==12,
                "valid signed update repairs invalid cache");
        std::ofstream(cache,std::ios::trunc | std::ios::binary) << std::string(Signed::max_bundle_bytes+1,'x');
        require(!Signed::read_cache(cache,key.pub,1,restarted,error) && restarted.serial==12 &&
                error.find("size limit")!=std::string::npos, "oversized cache rejected before allocation");
        require(Signed::accept(cache,key.sign("13"),key.pub,1,restarted,error) && restarted.serial==13 &&
                read(cache)==key.sign("13"), "repair oversized ordinary file with authentic update");
    }
}

int main(int argc,char **argv) {
    try {
        Signed::Snapshot result;
        std::string error;
        if(argc==4 && std::string_view(argv[1])=="--write") {
            TestKey key;
            return (Signed::accept(Path(argv[2]),key.sign(argv[3]),key.pub,1,result,error) ||
                    error=="Collections rollback rejected") ? 0 : 1;
        }
        if(argc==4 && std::string_view(argv[1])=="--verify-feed") {
            const std::string hex=argv[3];
            Signed::PublicKey key{};
            require(hex.size()==key.size()*2,"invalid public key length");
            for(std::size_t i=0;i<key.size();++i) key[i]=static_cast<std::uint8_t>(std::stoul(hex.substr(i*2,2),nullptr,16));
            if(!Signed::verify(read(argv[2]),key,1,result,error))throw std::runtime_error(error);
            std::cout<<"Verified published feed serial "<<result.serial<<", "<<result.catalog.collections.size()<<" collections\n";
            return 0;
        }
        const auto directory=std::filesystem::temp_directory_path()/
            ("chimera-signed-collections-"+std::to_string(GetCurrentProcessId())+"-"+std::to_string(GetTickCount64()));
        require(std::filesystem::create_directory(directory),"new isolated test directory");
        const auto file=directory/"collections.cache";
        run(file);
        std::filesystem::remove(file);
        std::filesystem::remove(file.native()+L".lock");
        require(std::filesystem::remove(directory),"no leaked temporary files");
        std::cout<<checks<<" native signed collections checks passed\n";
        return 0;
    }catch(const std::exception &failure) {std::cerr<<failure.what()<<'\n'; return 1;}
}
