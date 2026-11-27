// SPDX-License-Identifier: GPL-3.0-only
#include "catalog.hpp"
#include "crypto/monocypher.h"
#include "crypto/monocypher-ed25519.h"

#include <algorithm>
#include <limits>
#include <set>
#include <stdexcept>
#include <utility>

#ifdef _WIN32
#ifndef NOMINMAX
#define NOMINMAX
#endif
#include <windows.h>
#endif

namespace ChimeraP2P {
namespace {
    bool fail(std::string &error, const char *why) {error=why;return false;}
    bool space(char c) {return c==' ' || c=='\t' || c=='\r' || c=='\n';}
    std::string_view trim(std::string_view s) {
        while(!s.empty() && space(s.front()))s.remove_prefix(1);
        while(!s.empty() && space(s.back()))s.remove_suffix(1);
        return s;
    }
    int hex_digit(char c) {
        if(c>='0' && c<='9')return c-'0';
        if(c>='a' && c<='f')return c-'a'+10;
        if(c>='A' && c<='F')return c-'A'+10;
        return -1;
    }
    bool decode_hex(std::string_view text, std::uint8_t *out, std::size_t size) {
        if(text.size()!=size*2)return false;
        for(std::size_t i=0;i<size;i++) {
            int a=hex_digit(text[i*2]),b=hex_digit(text[i*2+1]);
            if(a<0 || b<0)return false;
            out[i]=static_cast<std::uint8_t>((a<<4)|b);
        }
        return true;
    }
    std::string encode_hex(const std::uint8_t *data, std::size_t size) {
        constexpr char digits[]="0123456789abcdef";
        std::string out(size*2,'0');
        for(std::size_t i=0;i<size;i++) {out[i*2]=digits[data[i]>>4];out[i*2+1]=digits[data[i]&15];}
        return out;
    }
    bool canonical_hash(std::string_view value, std::size_t bytes, std::string &out) {
        std::array<std::uint8_t,32> decoded{};
        if(bytes>decoded.size() || !decode_hex(value,decoded.data(),bytes) ||
           std::all_of(decoded.begin(),decoded.begin()+bytes,[](auto b){return b==0;}))return false;
        out=encode_hex(decoded.data(),bytes);return true;
    }
    bool integer(std::string_view text, unsigned base, std::uint64_t maximum, std::uint64_t &out) {
        if(text.empty() || text.size()>20)return false;
        std::uint64_t value=0;
        for(char c:text) {
            int digit=base==16?hex_digit(c):(c>='0' && c<='9'?c-'0':-1);
            if(digit<0 || static_cast<unsigned>(digit)>=base ||
               value>(maximum-static_cast<unsigned>(digit))/base)return false;
            value=value*base+static_cast<unsigned>(digit);
        }
        out=value;return true;
    }
    bool utf8(std::string_view s) {
        std::size_t i=0;
        while(i<s.size()) {
            unsigned c=static_cast<unsigned char>(s[i++]);
            if(c<0x80)continue;
            unsigned count=0,minimum=0,value=0;
            if(c>=0xc2 && c<=0xdf){count=1;minimum=0x80;value=c&31;}
            else if(c>=0xe0 && c<=0xef){count=2;minimum=0x800;value=c&15;}
            else if(c>=0xf0 && c<=0xf4){count=3;minimum=0x10000;value=c&7;}
            else return false;
            if(count>s.size()-i)return false;
            for(unsigned n=0;n<count;n++) {
                unsigned tail=static_cast<unsigned char>(s[i++]);
                if((tail&0xc0)!=0x80)return false;
                value=(value<<6)|(tail&63);
            }
            if(value<minimum || value>0x10ffff || (value>=0xd800 && value<=0xdfff) ||
               (value>=0x80 && value<=0x9f))return false;
        }
        return true;
    }
    std::string folded(std::string_view s) {
#ifdef _WIN32
        if(s.size()>255)throw std::invalid_argument("filename length");
        const int needed=MultiByteToWideChar(CP_UTF8,MB_ERR_INVALID_CHARS,s.data(),static_cast<int>(s.size()),nullptr,0);
        if(needed<=0)throw std::invalid_argument("filename UTF-8");
        std::wstring wide(static_cast<std::size_t>(needed),L'\0');
        if(MultiByteToWideChar(CP_UTF8,MB_ERR_INVALID_CHARS,s.data(),static_cast<int>(s.size()),wide.data(),needed)!=needed)
            throw std::invalid_argument("filename UTF-8");
        int count=LCMapStringEx(LOCALE_NAME_INVARIANT,LCMAP_UPPERCASE,wide.data(),needed,nullptr,0,nullptr,nullptr,0);
        if(count<=0)throw std::invalid_argument("filename case folding");
        std::wstring upper(static_cast<std::size_t>(count),L'\0');
        if(LCMapStringEx(LOCALE_NAME_INVARIANT,LCMAP_UPPERCASE,wide.data(),needed,upper.data(),count,nullptr,nullptr,0)!=count)
            throw std::invalid_argument("filename case folding");
        return std::string(reinterpret_cast<const char *>(upper.data()),upper.size()*sizeof(wchar_t));
#else
        // Non-Windows fixture builds preserve non-ASCII; deployed Windows uses
        // invariant UTF-16 case folding above, including Unicode aliases.
        std::string out(s);for(char &c:out)if(c>='a' && c<='z')c=static_cast<char>(c-'a'+'A');return out;
#endif
    }
    std::string ascii_lower(std::string_view s) {
        std::string out(s);for(char &c:out)if(c>='A' && c<='Z')c=static_cast<char>(c-'A'+'a');return out;
    }
    bool basename(std::string_view name) {
        if(name.empty() || name.size()>255 || name.front()=='.' || name.front()==' ' ||
           name.back()=='.' || name.back()==' ' || !utf8(name))return false;
        for(unsigned char c:name)if(c<32 || c==127 || std::string_view("\\/:*?\"<>|").find(static_cast<char>(c))!=name.npos)return false;
        auto stem=ascii_lower(name.substr(0,name.find('.')));
        while(!stem.empty() && (stem.back()==' ' || stem.back()=='.'))stem.pop_back();
        if(stem=="con" || stem=="prn" || stem=="aux" || stem=="nul" || stem=="clock$" || stem=="conin$" || stem=="conout$")return false;
        if(stem.size()==4 && (stem.compare(0,3,"com")==0 || stem.compare(0,3,"lpt")==0) && stem[3]>='0' && stem[3]<='9')return false;
        // Windows also recognizes superscript 1/2/3 as DOS device suffixes.
        if(stem.size()==5 && (stem.compare(0,3,"com")==0 || stem.compare(0,3,"lpt")==0) &&
           static_cast<unsigned char>(stem[3])==0xc2 &&
           (static_cast<unsigned char>(stem[4])==0xb9 || static_cast<unsigned char>(stem[4])==0xb2 || static_cast<unsigned char>(stem[4])==0xb3))return false;
        return true;
    }
    bool map_name(std::string_view name) {
        return basename(name) && name.size()>4 && ascii_lower(name.substr(name.size()-4))==".map";
    }
    bool resource_name(std::string_view name) {
        auto s=ascii_lower(name);return s=="bitmaps.map" || s=="sounds.map" || s=="loc.map";
    }
    std::vector<std::string_view> fields(std::string_view line) {
        std::vector<std::string_view> result;
        while(true) {
            auto tab=line.find('\t');result.push_back(line.substr(0,tab));
            if(result.size()>16)throw std::invalid_argument("too many catalog columns");
            if(tab==line.npos)break;
            line.remove_prefix(tab+1);
        }
        return result;
    }
    bool parse(std::string_view document, std::uint64_t floor, Catalog &out, std::string &error) {
        Catalog next;bool first=true,serial_seen=false,entries_seen=false;
        std::set<std::pair<std::string,std::uint32_t>> identities;
        std::set<std::string> hashes;
        while(!document.empty()) {
            auto end=document.find('\n');auto line=document.substr(0,end);
            if(end==document.npos)document={};else document.remove_prefix(end+1);
            if(line.size()>4096)return fail(error,"Catalog line exceeds 4096 bytes");
            if(!line.empty() && line.back()=='\r')line.remove_suffix(1);
            if(first) {
                first=false;if(line!="# halo map torrents v1")return fail(error,"Unsupported catalog format");
                continue;
            }
            if(line.empty())continue;
            if(line.front()=='#') {
                if(line.substr(0,9)=="# serial ") {
                    if(serial_seen || entries_seen || line.size()-9>19 || !integer(line.substr(9),10,UINT64_MAX,next.serial) || !next.serial)
                        return fail(error,"Invalid or duplicate catalog serial");
                    serial_seen=true;
                }
                continue;
            }
            if(!serial_seen || next.serial<floor)return fail(error,"Catalog serial missing or older than trusted floor");
            entries_seen=true;
            if(next.entries.size()>=MAX_CATALOG_ENTRIES)return fail(error,"Catalog entry limit exceeded");
            auto f=fields(line);if(f.size()<7)return fail(error,"Catalog entry lacks required identities");
            Entry e;std::uint64_t number=0;
            if(!map_name(f[0]))return fail(error,"Unsafe catalog map filename");
            e.filename=std::string(f[0]);e.family=resource_name(f[0])?Family::resource:Family::custom_edition;
            if(f[1].size()!=8 || !integer(f[1],16,UINT32_MAX,number))return fail(error,"Invalid map header checksum");
            e.version=static_cast<std::uint32_t>(number);
            if(!integer(f[2],10,1ULL<<30,e.byte_size) || !e.byte_size)return fail(error,"Invalid or oversized map size");
            if(!integer(f[3],10,8U<<20,number) || number<(256U<<10) || (number&(number-1)))return fail(error,"Invalid torrent piece length");
            e.piece_length=static_cast<std::uint32_t>(number);
            if((e.byte_size+e.piece_length-1)/e.piece_length>3072)return fail(error,"Torrent piece count exceeds client limit");
            if(!canonical_hash(f[4],20,e.info_hash))return fail(error,"Invalid torrent info hash");
            bool blake=false,share=false;
            for(std::size_t i=5;i<f.size();i++) {
                auto colon=f[i].find(':');if(colon==f[i].npos)return fail(error,"Invalid source column");
                auto tag=f[i].substr(0,colon),value=f[i].substr(colon+1);
                if(tag=="blake2b") {if(blake || !canonical_hash(value,32,e.blake2b))return fail(error,"Invalid or duplicate whole-file hash");blake=true;}
                else if(tag=="share") {if(share || !canonical_hash(value,32,e.share_hash))return fail(error,"Invalid or duplicate sharing hash");share=true;}
                else if(tag=="halonet") {
                    if(!basename(value))return fail(error,"Unsafe HaloNet archive");
                    auto dot=value.rfind('.');auto ext=dot==value.npos?std::string():ascii_lower(value.substr(dot));
                    if(ext!=".zip" && ext!=".rar" && ext!=".7z")return fail(error,"Unsupported HaloNet archive suffix");
                    if(std::any_of(e.halonet_zips.begin(),e.halonet_zips.end(),[&](const auto &v){return folded(v)==folded(value);}))
                        return fail(error,"Duplicate HaloNet archive alias");
                    e.halonet_zips.emplace_back(value);
                    if(e.halonet_zip.empty())e.halonet_zip=std::string(value);
                }
                else if(tag=="halomaps") {
                    if(!integer(value,10,UINT32_MAX,number) || !number)return fail(error,"Invalid HaloMaps id");
                    auto id=static_cast<std::uint32_t>(number);
                    if(std::find(e.halomaps_ids.begin(),e.halomaps_ids.end(),id)!=e.halomaps_ids.end())return fail(error,"Duplicate HaloMaps id");
                    e.halomaps_ids.push_back(id);if(!e.halomaps_id)e.halomaps_id=id;
                }
                else return fail(error,"Unknown catalog column requires explicit review");
            }
            if(!blake || !share)return fail(error,"Catalog entry lacks strong complete/share hashes");
            if(e.family==Family::resource && e.version!=0)return fail(error,"Resource catalog checksum must be zero");
            if(!identities.emplace(folded(e.filename),e.version).second)return fail(error,"Duplicate or aliased map/version");
            if(!hashes.emplace(e.info_hash).second)return fail(error,"Duplicate torrent identity");
            next.entries.emplace_back(std::move(e));
        }
        if(first || !serial_seen || next.serial<floor || next.entries.empty())return fail(error,"Empty or stale catalog");
        out=std::move(next);return true;
    }
}

std::vector<PublicKey> default_fractum_keys() {return {FRACTUM_RELEASE_KEY,FRACTUM_RECOVERY_KEY};}

bool verify_catalog(std::string_view document, std::string_view signature,
                    const std::vector<PublicKey> &keys, std::uint64_t minimum_serial,
                    Catalog &out, std::string &error) noexcept {
    try {
        error.clear();
        if(document.empty() || document.size()>MAX_CATALOG_BYTES)return fail(error,"Catalog size outside bounds");
        if(keys.empty() || keys.size()>8)return fail(error,"No bounded explicit catalog trust roots");
        if(signature.size()>256)return fail(error,"Signature text outside bounds");
        signature=trim(signature);std::array<std::uint8_t,64> sig{};
        if(!decode_hex(signature,sig.data(),sig.size()))return fail(error,"Invalid Ed25519 signature encoding");
        std::vector<std::uint8_t> message;message.reserve(CATALOG_CONTEXT.size()+document.size());
        message.insert(message.end(),CATALOG_CONTEXT.begin(),CATALOG_CONTEXT.end());
        message.insert(message.end(),document.begin(),document.end());
        unsigned signer=0;bool authentic=false;
        for(std::size_t i=0;i<keys.size();i++) {
            if(std::all_of(keys[i].begin(),keys[i].end(),[](auto x){return x==0;}))continue;
            if(crypto_ed25519_check(sig.data(),keys[i].data(),message.data(),message.size())==0) {signer=static_cast<unsigned>(i);authentic=true;break;}
        }
        if(!authentic)return fail(error,"Catalog signature does not match trusted keys/context");
        if(document.find('\0')!=document.npos || !utf8(document))return fail(error,"Catalog is not strict UTF-8 text");
        Catalog candidate;if(!parse(document,minimum_serial,candidate,error))return false;
        candidate.trusted_key_index=signer;out=std::move(candidate);return true;
    }catch(const std::exception &e) {try{error=std::string("Catalog rejected: ")+e.what();}catch(...){}return false;}
    catch(...) {try{error="Catalog rejected";}catch(...){}return false;}
}

const Entry *Catalog::find(std::string_view filename, std::optional<std::uint32_t> version,
                           std::string &error) const noexcept {
    try {
        error.clear();if(!map_name(filename)) {error="Unsafe map lookup name";return nullptr;}
        auto key=folded(filename);const Entry *found=nullptr;
        for(const auto &e:entries)if(folded(e.filename)==key && (!version || e.version==*version)) {
            if(found) {error="Several catalog versions match; an exact checksum is required";return nullptr;}
            found=&e;
        }
        if(!found)error="Exact map version is absent from authenticated catalog";
        return found;
    }catch(...) {try{error="Map lookup failed";}catch(...){}return nullptr;}
}

std::string blake2b256_hex(std::string_view bytes) {
    std::array<std::uint8_t,32> digest{};
    crypto_blake2b(digest.data(),digest.size(),reinterpret_cast<const std::uint8_t *>(bytes.data()),bytes.size());
    return encode_hex(digest.data(),digest.size());
}
}
