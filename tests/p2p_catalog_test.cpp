// SPDX-License-Identifier: GPL-3.0-only
// Synthetic authenticated documents only: no game data, files or network.
#include "map_downloader/p2p/catalog.hpp"
#include "map_downloader/p2p/crypto/monocypher.h"
#include "map_downloader/p2p/crypto/monocypher-ed25519.h"
#include <array>
#include <cstdlib>
#include <iostream>
#include <iterator>
#include <string>
#include <utility>

using namespace ChimeraP2P;
namespace {
unsigned checks=0;
void require(bool value,const char *why) {++checks;if(!value){std::cerr<<"FAIL: "<<why<<'\n';std::exit(1);}}
std::string hex(const std::uint8_t *data,std::size_t size) {
    const char *digits="0123456789abcdef";std::string out(size*2,'0');
    for(std::size_t i=0;i<size;i++){out[i*2]=digits[data[i]>>4];out[i*2+1]=digits[data[i]&15];}return out;
}
struct Key {
    std::array<std::uint8_t,64> secret{};PublicKey public_key{};
    explicit Key(unsigned n) {std::array<std::uint8_t,32> seed{};for(unsigned i=0;i<32;i++)seed[i]=static_cast<std::uint8_t>(i+n);crypto_ed25519_key_pair(secret.data(),public_key.data(),seed.data());}
    std::string sign(std::string_view document,std::string_view context=CATALOG_CONTEXT) const {
        std::string message(context);message.append(document);std::array<std::uint8_t,64> signature{};
        crypto_ed25519_sign(signature.data(),secret.data(),reinterpret_cast<const std::uint8_t *>(message.data()),message.size());return hex(signature.data(),signature.size());
    }
};
std::string line(std::string name="fixture.map",std::string version="1234ABCD",std::string size="16",std::string piece="262144",std::string extra="") {
    auto content=blake2b256_hex("Synthetic fixture, not a Halo map");
    auto identity=blake2b256_hex(name+version);
    return name+'\t'+version+'\t'+size+'\t'+piece+'\t'+identity.substr(0,40)+"\tblake2b:"+content+"\tshare:"+identity+extra+'\n';
}
std::string document(std::string body=line(),std::string serial="100") {return "# halo map torrents v1\n# serial "+serial+"\n"+body;}
void denied(const Key &key,const std::string &doc,const char *label,std::uint64_t floor=100) {
    Catalog out;out.serial=777;Entry original;original.filename="unchanged.map";out.entries.push_back(original);std::string error;
    require(!verify_catalog(doc,key.sign(doc),{key.public_key},floor,out,error),label);
    require(out.serial==777 && out.entries.size()==1 && out.entries[0].filename=="unchanged.map","failed verification is atomic");
    require(!error.empty(),"failure has diagnostic");
}
}

int main(int argc,char **argv) {
    // Explicit offline audit mode. A caller may pipe an already fetched public
    // signature + LF + raw index. This program itself performs no network I/O.
    if(argc==2 && std::string(argv[1])=="--verify-stdin") {
        std::string signature;std::getline(std::cin,signature);
        std::string bytes((std::istreambuf_iterator<char>(std::cin)),{}),error;Catalog result;
        if(!verify_catalog(bytes,signature,default_fractum_keys(),0,result,error)) {
            std::cerr<<"REJECTED "<<error<<'\n';return 2;
        }
        std::cout<<"VERIFIED public index: serial="<<result.serial<<" entries="<<result.entries.size()
                 <<" signer="<<result.trusted_key_index<<" blake2b256="<<blake2b256_hex(bytes)<<'\n';return 0;
    }
    if(argc!=1){std::cerr<<"Unexpected test arguments\n";return 2;}
    Key trusted(1),other(80);std::string error;Catalog catalog;
    auto valid=document(line("fixture.map","1234ABCD","16","262144","\thalonet:fixture.zip\thalomaps:123"));
    require(verify_catalog(valid,trusted.sign(valid),{trusted.public_key},100,catalog,error),"signed synthetic catalog accepted");
    require(error.empty() && catalog.serial==100 && catalog.entries.size()==1,"verified catalog fields");
    auto &e=catalog.entries[0];
    require(e.byte_size==16 && e.piece_length==262144 && e.version==0x1234ABCD && e.filename=="fixture.map","identity values preserved");
    require(e.halonet_zip=="fixture.zip" && e.halomaps_id==123 && e.family==Family::custom_edition,"source metadata preserved");
    require(e.info_hash.size()==40 && e.blake2b.size()==64 && e.share_hash.size()==64,"strong hash fields present");
    require(catalog.find("FIXTURE.MAP",std::nullopt,error)==&catalog.entries[0],"case-insensitive exact unique lookup");
    require(catalog.find("fixture.map",0x1234ABCD,error)!=nullptr,"checksum-specific lookup");
    require(catalog.find("fixture.map",0x1234ABCE,error)==nullptr,"different version never substituted");
    require(catalog.find("../fixture.map",std::nullopt,error)==nullptr,"unsafe lookup rejected");

    Catalog keep=catalog;
    require(!verify_catalog(valid,trusted.sign(valid),{other.public_key},100,catalog,error),"wrong key rejected");
    require(catalog.serial==keep.serial && catalog.entries[0].info_hash==keep.entries[0].info_hash,"wrong key preserves result");
    auto changed=valid;changed.back()=' ';
    require(!verify_catalog(changed,trusted.sign(valid),{trusted.public_key},100,catalog,error),"tampered exact bytes rejected");
    require(!verify_catalog(valid,trusted.sign(valid,""),{trusted.public_key},100,catalog,error),"unscoped signature rejected");
    require(!verify_catalog(valid,trusted.sign(valid,"chupathingy-map-index 1\n"),{trusted.public_key},100,catalog,error),"other ecosystem context rejected");
    require(!verify_catalog(valid,trusted.sign(valid),{},100,catalog,error),"empty roots rejected");
    require(!verify_catalog(valid,trusted.sign(valid),{PublicKey{}},100,catalog,error),"zero trust key rejected");
    require(!verify_catalog(valid,"not a signature",{trusted.public_key},100,catalog,error),"malformed signature rejected");
    require(!verify_catalog(valid,std::string(257,' '),{trusted.public_key},100,catalog,error),"signature text bounded");
    auto signature=trusted.sign(valid);signature[127]='f';
    require(!verify_catalog(valid,signature,{trusted.public_key},100,catalog,error),"noncanonical signature scalar rejected");
    require(verify_catalog(valid," \r\n"+trusted.sign(valid)+"\t\r\n",{other.public_key,trusted.public_key},100,catalog,error) && catalog.trusted_key_index==1,"explicit rotated key and surrounding whitespace");
    require(!verify_catalog("invalid-format",trusted.sign(valid),{trusted.public_key},100,catalog,error) && error.find("signature")!=std::string::npos,"authentication precedes field parsing");
    require(!verify_catalog(std::string(MAX_CATALOG_BYTES+1,'x'),std::string(128,'a'),{trusted.public_key},100,catalog,error),"document allocation bounded");

    denied(trusted,document(line(),"99"),"rollback serial rejected");
    require(verify_catalog(valid,trusted.sign(valid),{trusted.public_key},99,catalog,error),"newer-than-floor accepted");
    denied(trusted,document(line(),"18446744073709551616"),"serial overflow rejected");
    denied(trusted,document(line(),"10000000000000000000"),"serial follows upstream 19-digit bound");
    denied(trusted,document(line(),"0"),"zero serial rejected");
    denied(trusted,document("# serial 101\n"+line()),"duplicate serial rejected");
    denied(trusted,"# halo map torrents v1\n"+line(),"missing serial rejected");
    denied(trusted,"# halo map torrents v2\n# serial 100\n"+line(),"unknown format rejected");
    denied(trusted,document("#"+std::string(4096,'x')+'\n'+line()),"oversized comment bounded");
    auto nul=valid;nul.insert(nul.size()-1,1,'\0');denied(trusted,nul,"signed NUL rejected");
    auto invalid_utf=valid;invalid_utf.insert(invalid_utf.size()-1,1,static_cast<char>(0xff));denied(trusted,invalid_utf,"signed invalid UTF-8 rejected");
    for(const auto &name:{"../evil.map","C:evil.map","a/b.map","a\\b.map","CON.map","LPT1.map","com0.map","NUL.foo.map",".hidden.map"," leading.map","trailing.map ","name?.map","name.map:stream","not-map.exe"})
        denied(trusted,document(line(name)),"unsafe map basename rejected");
    auto dotted=document(line("literal..map"));
    require(verify_catalog(dotted,trusted.sign(dotted),{trusted.public_key},100,catalog,error),"interior dots are literal basename characters, not path traversal");
    denied(trusted,document(line("COM\xc2\xb9.map")),"Windows superscript device alias rejected");
    denied(trusted,document(line("long"+std::string(255,'x')+".map")),"oversized filename rejected");
    for(const auto &size:{"0","-1","+16","1073741825","18446744073709551616","16junk"})
        denied(trusted,document(line("fixture.map","1234ABCD",size)),"invalid/oversized size rejected");
    for(const auto &piece:{"0","131072","262145","16777216","-1","262144junk"})
        denied(trusted,document(line("fixture.map","1234ABCD","16",piece)),"invalid piece length rejected");
    denied(trusted,document(line("fixture.map","1234ABCD","1073741824")),"piece count bound");
    denied(trusted,document(line("fixture.map","123456789")),"header checksum length bounded");
    denied(trusted,document(line("fixture.map","1234ZZZZ")),"header checksum alphabet validated");
    auto bad_info=line();auto info_position=bad_info.find('\t',bad_info.find("262144"))+1;
    bad_info[info_position]='z';denied(trusted,document(bad_info),"malformed torrent identity rejected");
    auto no_whole=line();auto whole_at=no_whole.find("\tblake2b:");no_whole.erase(whole_at,9+64);
    denied(trusted,document(no_whole),"missing complete-file hash rejected");
    auto bad_whole=line();bad_whole[bad_whole.find("blake2b:")+8]='z';denied(trusted,document(bad_whole),"malformed complete-file hash rejected");
    denied(trusted,document(line("fixture.map","1234ABCD","16","262144","\tblake2b:"+blake2b256_hex("duplicate"))),"duplicate complete-file identity rejected");
    denied(trusted,document(line("fixture.map","1234ABCD","16","262144","\tshare:"+blake2b256_hex("duplicate"))),"duplicate sharing identity rejected");
    denied(trusted,document(line("fixture.map","1234ABCD","16","262144","\thalonet:../fixture.zip")),"archive traversal rejected");
    denied(trusted,document(line("fixture.map","1234ABCD","16","262144","\thalonet:https://evil/fixture.zip")),"archive URL injection rejected");
    denied(trusted,document(line("fixture.map","1234ABCD","16","262144","\thalonet:fixture.exe")),"archive suffix rejected");
    denied(trusted,document(line("fixture.map","1234ABCD","16","262144","\thalonet:fixture.zip\thalonet:FIXTURE.ZIP")),"case-folded archive aliases rejected");
    denied(trusted,document(line("fixture.map","1234ABCD","16","262144","\thalomaps:0")),"invalid provider id rejected");
    denied(trusted,document(line("fixture.map","1234ABCD","16","262144","\thalomaps:1\thalomaps:1")),"duplicate provider identity rejected");
    auto multi_source=document(line("fixture.map","1234ABCD","16","262144","\thalomaps:1\thalomaps:2\thalonet:first.zip\thalonet:second.zip"));
    require(verify_catalog(multi_source,trusted.sign(multi_source),{trusted.public_key},100,catalog,error) &&
        catalog.entries[0].halomaps_ids.size()==2 && catalog.entries[0].halonet_zips.size()==2 &&
        catalog.entries[0].halomaps_id==1 && catalog.entries[0].halonet_zip=="first.zip","distinct archive mirrors preserved");
    denied(trusted,document(line("fixture.map","1234ABCD","16","262144","\tunknown:new")),"new unaudited column rejected");
    denied(trusted,document(line()+line()),"duplicate identity rejected");
    denied(trusted,document(line("Alias.map")+line("alias.MAP")),"case aliases rejected");
#ifdef _WIN32
    denied(trusted,document(line("\xc3\x85.map")+line("\xc3\xa5.map")),"Unicode Windows case aliases rejected");
#endif
    auto versions=document(line("multi.map","11111111")+line("multi.map","22222222"));
    require(verify_catalog(versions,trusted.sign(versions),{trusted.public_key},100,catalog,error),"distinct map versions retained");
    require(catalog.find("multi.map",std::nullopt,error)==nullptr && error.find("Several")!=std::string::npos,"ambiguous name has no arbitrary first result");
    auto exact=catalog.find("multi.map",0x22222222,error);require(exact && exact->version==0x22222222,"exact second version selected");
    auto resource=document(line("bitmaps.map","00000000"));
    require(verify_catalog(resource,trusted.sign(resource),{trusted.public_key},100,catalog,error) && catalog.entries[0].family==Family::resource,"resource recognized for caller's sharing exclusion");
    denied(trusted,document(line("bitmaps.map","1234ABCD")),"resource identity checksum convention checked");
    require(default_fractum_keys().size()==2 && default_fractum_keys()[0]==FRACTUM_RELEASE_KEY && default_fractum_keys()[1]==FRACTUM_RECOVERY_KEY,"documented default public trust anchors");
    auto windows_lines=valid;std::size_t offset=0;while((offset=windows_lines.find('\n',offset))!=std::string::npos){windows_lines.insert(offset,1,'\r');offset+=2;}
    require(!verify_catalog(windows_lines,trusted.sign(valid),{trusted.public_key},100,catalog,error),"line-ending normalization cannot bypass exact-byte signature");
    require(verify_catalog(windows_lines,trusted.sign(windows_lines),{trusted.public_key},100,catalog,error),"properly signed CRLF document parses without normalization");
    auto no_final_lf=valid;no_final_lf.pop_back();
    require(verify_catalog(no_final_lf,trusted.sign(no_final_lf),{trusted.public_key},100,catalog,error),"properly signed final line needs no LF");
    auto partial=document(line()+line("broken.map","NOT_HEX"));
    denied(trusted,partial,"later malformed row cannot partially install earlier rows");
    require(blake2b256_hex("")=="0e5751c026e543b2e8ab2eb06099daa1d1e5df47778f7787faab45cdf12fe3a8","BLAKE2b-256 empty standard vector");
    require(blake2b256_hex("abc")=="bddd813c634239723171ef3fee98579b94964e3bb1cb3e427262c8c068d52319","BLAKE2b-256 abc standard vector");
    std::cout<<"PASS "<<checks<<" authenticated catalog checks (synthetic only)\n";
}
