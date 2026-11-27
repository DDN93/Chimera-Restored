// SPDX-License-Identifier: GPL-3.0-only
#include "custom_content.hpp"
#include "../../map_downloader/fallback/vendor/json.hpp"
#include <algorithm>
#include <fstream>
#include <set>
#include <stdexcept>
#include <system_error>

namespace Chimera::CustomContent {
namespace {
    std::uint32_t u32(const unsigned char *p) noexcept {
        return std::uint32_t(p[0])|(std::uint32_t(p[1])<<8)|(std::uint32_t(p[2])<<16)|(std::uint32_t(p[3])<<24);
    }
    bool text(const nlohmann::json &j,const char *key,std::string &out,std::size_t maximum) {
        if(!j.contains(key)||!j[key].is_string())return false;
        out=j[key].get<std::string>();
        return !out.empty()&&out.size()<=maximum&&std::none_of(out.begin(),out.end(),[](unsigned char c){return c<32||c==127;});
    }
    bool known_fields(const nlohmann::json &j,std::initializer_list<std::string_view> allowed) {
        for(auto it=j.begin();it!=j.end();++it)
            if(std::find(allowed.begin(),allowed.end(),it.key())==allowed.end())return false;
        return true;
    }
    bool read_level(const std::filesystem::path &path,Level &level,std::string &reason) {
        std::error_code ec;
        if(!std::filesystem::is_regular_file(std::filesystem::symlink_status(path,ec))||ec){reason="not a regular non-linked map";return false;}
        const auto size=std::filesystem::file_size(path,ec);
        if(ec||size<2048||size>0x7fffffffULL){reason="map size outside supported range";return false;}
        std::array<unsigned char,2048> bytes{};std::ifstream f(path,std::ios::binary);
        if(!f.read(reinterpret_cast<char *>(bytes.data()),bytes.size())){reason="cannot read complete map header";return false;}
        if(!inspect_header(bytes,path.stem().string(),size,level,reason))return false;
        level.path=path;return true;
    }
    // Scalar identities only, measured from the user's verified r220 files.
    // This classifies stock campaign presentation; it is not a multiplayer
    // CRC override, an executable-code trust decision or a file-security hash.
    struct StockReference {const char *code;std::uint64_t fingerprint;};
    constexpr StockReference stock_references[]={
        #include "custom_content_stock.inc"
    };
}
    bool valid_code(std::string_view code) noexcept {
        return !code.empty()&&code.size()<=31&&std::all_of(code.begin(),code.end(),[](unsigned char c){
            return (c>='a'&&c<='z')||(c>='A'&&c<='Z')||(c>='0'&&c<='9')||c=='_'||c=='-';
        });
    }
    std::string lower_code(std::string value) {
        for(auto &c:value)if(c>='A'&&c<='Z')c=static_cast<char>(c-'A'+'a');
        return value;
    }
    bool parse_catalog(std::string_view input,std::vector<Definition> &groups,std::string &error) noexcept {
        try {
            groups.clear();
            if(input.size()>max_catalog_bytes){error="catalog exceeds 1 MiB";return false;}
            std::vector<std::set<std::string>> object_keys;std::size_t events=0;
            const auto j=nlohmann::json::parse(input.begin(),input.end(),[&](int depth,nlohmann::json::parse_event_t event,nlohmann::json &value) {
                if(depth>12||++events>16384)throw std::runtime_error("catalog nesting/event budget exceeded");
                if(event==nlohmann::json::parse_event_t::object_start)object_keys.emplace_back();
                else if(event==nlohmann::json::parse_event_t::key) {
                    if(object_keys.empty()||!object_keys.back().insert(value.get<std::string>()).second)
                        throw std::runtime_error("duplicate catalog object key");
                } else if(event==nlohmann::json::parse_event_t::object_end)object_keys.pop_back();
                return true;
            });
            if(!j.is_object()||!known_fields(j,{"schema_version","groups"})||!j.contains("schema_version")||
               !j["schema_version"].is_number_integer()||j["schema_version"]!=1||!j.contains("groups")||
               !j["groups"].is_array()||j["groups"].size()>max_groups){error="expected schema_version 1 and bounded groups";return false;}
            std::vector<Definition> parsed;std::set<std::string> ids,codes;std::size_t count=0;
            for(const auto &g:j["groups"]) {
                Definition next;std::string kind;
                if(!g.is_object()||!known_fields(g,{"id","title","kind","missions"})||
                   !text(g,"id",next.id,31)||!valid_code(next.id)||lower_code(next.id)=="halo-original"||
                   !ids.insert(lower_code(next.id)).second||!text(g,"title",next.title,160)||
                   !text(g,"kind",kind,16)||(kind!="campaign"&&kind!="firefight")||
                   !g.contains("missions")||!g["missions"].is_array()||g["missions"].empty()) {
                    error="invalid, duplicate or reserved group; expected campaign/firefight";return false;
                }
                next.id=lower_code(next.id);next.kind=kind=="campaign"?Kind::Campaign:Kind::Firefight;
                for(const auto &m:g["missions"]) {
                    Level level;
                    if(++count>max_missions||!m.is_object()||!known_fields(m,{"code","title"})||
                       !text(m,"code",level.code,31)||!valid_code(level.code)||!text(m,"title",level.title,160)) {
                        error="invalid mission or catalog exceeds 512 missions";return false;
                    }
                    level.code=lower_code(level.code);
                    if(!codes.insert(level.code).second){error="mission belongs to more than one catalog group";return false;}
                    level.group_id=next.id;level.group_title=next.title;level.kind=next.kind;
                    level.mission_order=static_cast<unsigned>(next.missions.size());level.available=false;
                    next.missions.push_back(std::move(level));
                }
                parsed.push_back(std::move(next));
            }
            groups=std::move(parsed);error.clear();return true;
        } catch(const nlohmann::json::parse_error &e) {groups.clear();error="invalid catalog JSON at byte "+std::to_string(e.byte);return false;}
        catch(const std::exception &) {groups.clear();error="catalog rejected: invalid structure, duplicate key or nesting/event limit";return false;}
        catch(...) {groups.clear();error="invalid catalog JSON";return false;}
    }
    bool inspect_header(const std::array<unsigned char,2048> &h,std::string_view filename,
                        std::uintmax_t physical,Level &out,std::string &reason) noexcept {
        try {
            if(!valid_code(filename)){reason="invalid map filename";return false;}
            if(u32(h.data())!=0x68656164||u32(h.data()+2044)!=0x666f6f74){reason="not a playable map header";return false;}
            const auto engine=u32(h.data()+4);const bool compressed=engine==0x861a0261||engine==0x861a0007;
            if(engine!=0x261&&engine!=7&&!compressed){reason="unsupported map cache version";return false;}
            if(h[96]!=0||h[97]!=0){reason="not a single-player scenario";return false;}
            const auto end=std::find(h.begin()+32,h.begin()+64,0);
            if(end==h.begin()+64){reason="unterminated internal map name";return false;}
            const std::string code(reinterpret_cast<const char *>(h.data()+32),static_cast<std::size_t>(end-(h.begin()+32)));
            if(!valid_code(code)||lower_code(code)!=lower_code(std::string(filename))){reason="filename differs from internal map name";return false;}
            const auto size=u32(h.data()+8),offset=u32(h.data()+16),tags=u32(h.data()+20);
            if(size<2048||size>0x7fffffff||offset<2048||offset>size||!tags||tags>size-offset||
               physical<2048||(!compressed&&physical<size)) {reason="invalid map header ranges or truncated file";return false;}
            std::uint64_t fingerprint=14695981039346656037ULL;
            for(auto byte:h){fingerprint^=byte;fingerprint*=1099511628211ULL;}
            out.code=lower_code(code);out.title=out.code;out.physical_size=physical;out.header_fingerprint=fingerprint;
            out.verified_stock=verified_stock_header(out.code,fingerprint);out.available=true;reason.clear();return true;
        }catch(...){reason="cannot inspect map header";return false;}
    }
    bool verified_stock_header(std::string_view code,std::uint64_t fingerprint) noexcept {
        return std::any_of(std::begin(stock_references),std::end(stock_references),[&](const auto &r){return code==r.code&&fingerprint==r.fingerprint;});
    }
    ScanResult scan(const std::vector<std::filesystem::path> &directories,std::string_view catalog,
                    bool present,const std::map<std::string,std::string> &titles) {
        ScanResult result;result.catalog_present=present;std::vector<Definition> groups;std::string reason;
        if(present&&!parse_catalog(catalog,groups,reason)){result.catalog_valid=false;result.diagnostics.push_back(reason);}
        std::map<std::string,Level> found;std::set<std::string> claimed;std::size_t inspected=0;
        for(const auto &directory:directories) {
            if(result.budget_exhausted)break;
            std::error_code ec;std::vector<std::filesystem::path> paths;
            for(std::filesystem::directory_iterator it(directory,ec),end;!ec&&it!=end;it.increment(ec)) {
                if(++inspected>max_directory_entries){result.budget_exhausted=true;break;}
                if(lower_code(it->path().extension().string())==".map")paths.push_back(it->path());
            }
            if(ec)result.diagnostics.push_back("cannot enumerate map directory");
            std::sort(paths.begin(),paths.end(),[](const auto &a,const auto &b){
                const auto x=lower_code(a.filename().string()),y=lower_code(b.filename().string());
                return x==y?a.filename().native()<b.filename().native():x<y;
            });
            for(const auto &path:paths) {
                // The engine resolves by filename before inspecting the scenario.
                // Reserve even an unreadable, invalid, UI or MP primary: otherwise
                // the browser could offer an SP fallback that map_name will not load.
                const auto code=lower_code(path.stem().string());
                if(!valid_code(code)||!claimed.insert(code).second)continue;
                if(found.size()>=max_missions){result.budget_exhausted=true;break;}
                Level level;
                if(!read_level(path,level,reason)) {
                    if(reason!="not a single-player scenario"&&reason!="not a playable map header")
                        result.diagnostics.push_back(path.filename().string()+": "+reason);
                    continue;
                }
                if(level.verified_stock) {
                    level.kind=Kind::Campaign;level.group_id="halo-original";level.group_title="Halo";
                    constexpr const char *codes[]={"a10","a30","a50","b30","b40","c10","c20","c40","d20","d40"};
                    level.mission_order=std::find(std::begin(codes),std::end(codes),level.code)-std::begin(codes);
                    if(auto i=titles.find(level.code);i!=titles.end())level.title=i->second;
                }
                found.emplace(level.code,std::move(level));
            }
        }
        for(const auto &group:groups)for(const auto &defined:group.missions) {
            auto row=defined;auto match=found.find(row.code);
            if(match!=found.end()) {
                // Do not relabel a known original campaign as a different mod.
                if(match->second.verified_stock){result.diagnostics.push_back(row.code+": catalog cannot relabel verified stock campaign");continue;}
                row.available=true;row.path=match->second.path;row.header_fingerprint=match->second.header_fingerprint;
                row.physical_size=match->second.physical_size;found.erase(match);
            }
            result.levels.push_back(std::move(row));
        }
        for(auto &[code,level]:found)result.levels.push_back(std::move(level));
        if(result.budget_exhausted)result.diagnostics.push_back("map scan budget reached; list may be incomplete");
        return result;
    }
    bool revalidate(const Level &level,std::string &reason,
                    const std::vector<std::filesystem::path> &directories) noexcept {
        try {
            if(!level.available||level.path.empty()){reason="selected mission is not installed";return false;}
            if(!directories.empty()) {
                bool resolved=false;
                for(const auto &directory:directories) {
                    std::error_code ec;const auto candidate=directory/(level.code+".map");
                    const bool exists=std::filesystem::exists(candidate,ec);
                    if(ec){reason="cannot resolve engine map source; refresh the list";return false;}
                    if(!exists)continue;
                    resolved=true;
                    if(!std::filesystem::equivalent(candidate,level.path,ec)||ec) {
                        reason="engine map source changed or shadows selection; refresh the list";return false;
                    }
                    break;
                }
                if(!resolved){reason="selected mission is no longer installed";return false;}
            }
            Level current;
            if(!read_level(level.path,current,reason))return false;
            if(current.code!=level.code||current.header_fingerprint!=level.header_fingerprint||current.physical_size!=level.physical_size) {
                reason="selected map changed; refresh the list";return false;
            }
            return true;
        }catch(...){reason="cannot revalidate selected map";return false;}
    }
}
