// SPDX-License-Identifier: GPL-3.0-only
#include "../../source/chimera/src/chimera/font_categories/font_policy.hpp"
#include "../../source/chimera/src/chimera/halo_data/map.hpp"
#include <cstdio>
#include <cstdlib>
#include <string>

using namespace Chimera;
using namespace Chimera::FontCategories::FontPolicy;
namespace {
unsigned checks=0;
void check(bool value,const char *reason){++checks;if(!value){std::fprintf(stderr,"FAIL %s\n",reason);std::exit(1);}}
}
int main(){
    State s;
    check(!s.allowed(),"startup is not implicitly trusted");
    s.opt_in(true);check(!s.requested && !s.allowed(),"load-pending opt-in rejected");
    s.identify(false);check(!s.allowed(),"unknown custom UI preserves fonts");
    s.opt_in(true);check(s.requested && s.allowed(),"explicit unknown-context opt-in works");
    s.opt_in(false);check(!s.allowed(),"opt-out immediately native");
    s.opt_in(true);s.new_map();check(!s.requested && !s.allowed(),"opt-in never leaks into next map");
    s.identify(true);check(s.trusted && s.allowed(),"authenticated r220 context preserves configured fonts");
    s.opt_in(true);check(!s.requested && s.allowed(),"known-context automatic permission is separate from manual opt-in");
    s.new_map();check(!s.trusted && s.pending && !s.allowed(),"known-to-custom load starts untrusted");

    for(unsigned trusted=0;trusted<2;++trusted)for(unsigned opt=0;opt<2;++opt)
    for(unsigned signature=0;signature<2;++signature)for(unsigned own=0;own<2;++own) {
        const bool result=font_allowed(trusted,opt,signature,own);
        if(own)check(result,"own panel/console remains usable");
        else if(opt)check(result,"manual opt-in deliberately permits preview");
        else if(!trusted)check(!result,"stock-looking font in custom layout is protected");
        else check(result==bool(signature),"unknown native-font pixels refused even on known map");
    }
    Reference ref{"header123","tag456","ui",2048,4096};
    check(same_reference(ref,"header123","tag456","ui",2048,4096),"exact context accepted");
    check(!same_reference(ref,"header123","changed-tag-geometry","ui",2048,4096),"copied header with edited widget geometry refused");
    check(!same_reference(ref,"changed-header","tag456","ui",2048,4096),"new UI header refused");
    check(!same_reference(ref,"header123","tag456","a10",2048,4096),"name-only substitution refused");
    check(!same_reference(ref,"header123","tag456","ui",4096,4096),"wrong region refused");
    check(!same_reference(ref,"header123","tag456","ui",2048,8192),"wrong region length refused");

    MapHeader compressed{};compressed.head=MapHeader::HEAD_LITERAL;compressed.foot=MapHeader::FOOT_LITERAL;
    compressed.engine_type=CACHE_FILE_CUSTOM_EDITION_COMPRESSED;compressed.file_size=12345678;
    std::strcpy(compressed.name,"ui");compressed.tag_data_offset=0x3000;compressed.tag_data_size=0x4000;compressed.crc32=0x73ee7229;
    auto decompressed=compressed;decompressed.engine_type=CACHE_FILE_CUSTOM_EDITION;decompressed.file_size=0;
    check(normalize_header(compressed),"individual compressed header supported");
    check(normalize_header(decompressed),"shared uncompressed header supported");
    check(std::memcmp(&compressed,&decompressed,sizeof(compressed))==0,"compression normalization matches immutable decompressed header exactly");
    check(compressed.crc32==0x73ee7229 && compressed.tag_data_offset==0x3000 && compressed.tag_data_size==0x4000,"CRC and layout not rewritten");
    auto invalid=compressed;invalid.head=0;check(!normalize_header(invalid),"bad header magic refused");
    invalid=compressed;invalid.foot=0;check(!normalize_header(invalid),"bad trailer magic refused");
    invalid=compressed;invalid.engine_type=CACHE_FILE_RETAIL;check(!normalize_header(invalid),"unreviewed engine refused");
    invalid=compressed;std::memset(invalid.name,'u',32);check(!normalize_header(invalid),"unterminated name refused");
    std::printf("PASS %u custom-font safety checks\n",checks);
}
