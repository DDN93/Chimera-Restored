// SPDX-License-Identifier: GPL-3.0-only
#include "../source/chimera/src/chimera/font_categories/model.hpp"
#include "../source/chimera/src/chimera/font_categories/font_family_matches.hpp"
#include <fstream>
#include <iostream>
#include <iterator>
#include <stdexcept>

using namespace Chimera::FontCategories;
namespace {
    unsigned checks=0;
    void check(bool condition,const std::string &what) {
        ++checks;if(!condition)throw std::runtime_error(what);
    }
    Config parse(const std::string &text,std::vector<std::string> *messages=nullptr) {
        Config c;std::string error;std::vector<std::string> warnings;
        const auto ok=parse_config(text,c,error,warnings);check(ok,"Parse failed: "+error);
        if(messages)*messages=warnings;
        return c;
    }
    std::string patch(const std::string &text,const Config &c) {
        std::string output,error;const auto ok=patch_config(text,c,output,error);check(ok,"Patch failed: "+error);return output;
    }
    void rejected(const std::string &text) {
        Config before;before.mode=Mode::Manual;before.manual[2].family="Preserved family";
        auto c=before;std::vector<std::string> warnings{"preserve existing warnings"};std::string error;
        check(!parse_config(text,c,error,warnings),"Invalid config accepted");
        check(c==before,"Rejected parse mutated saved configuration");
        check(!error.empty(),"Rejected parse omitted error");
        check(warnings==std::vector<std::string>{"preserve existing warnings"},"Rejected parse mutated warning snapshot");
        std::string output="preserve output";
        check(!patch_config(text,before,output,error),"Invalid original INI patched");
        check(output=="preserve output","Rejected patch changed output");
    }
    void config_tests() {
        check(category_count==6,"Category count");
        check(std::string(category_name(Category::Large))=="Large","Category display order");
        check(std::string(category_key(Category::Ticker))=="ticker","Category INI identity");
        check(std::string(category_name(Category::Count))=="Unknown","Invalid category bounds");
        auto empty=parse("");check(!empty.enabled,"Missing global stock flag must remain disabled");
        check(!empty.initialized,"Legacy INI must request one-time language setup");
        rejected("[font_override]\nfont_ui_initialized=perhaps\n");
        rejected("[font_override]\nfont_ui_initialized=1\nfont_ui_initialized=0\n");
        check(empty.mode==Mode::Manual,"Existing INI without a mode must retain Manual semantics");
        for(const auto &s:empty.manual)check(!s.enabled,"Missing category stock flag must remain disabled");
        const std::string original="\xef\xbb\xbf[halo]\r\npath=My Games\\Halo CE\r\n; untouched custom settings\r\n[font_override]\r\nenabled=1\r\nfont_ui_mode=manual\r\n system_font_size = 20 ; size comment\r\nsystem_font_x_offset=3\r\nsystem_font_y_offset=1\r\nunknown_future_key=preserve exactly\r\n[map_fallback]\r\nenabled=1\r\ncustom_provider=untouched\r\n";
        std::vector<std::string> warnings;auto c=parse(original,&warnings);
        check(c.enabled && c.mode==Mode::Manual,"Mode/global stock fields");
        check(c.manual[0].size==20 && c.manual[0].offset_x==3 && c.manual[0].offset_y==1,"Legacy offset alias effective values");
        check(warnings.size()==2,"Legacy aliases explained");
        c.manual[0].enabled=true;c.manual[0].size=21;c.manual[0].width=8;c.manual[0].weight=0;c.manual[0].offset_x=-4;
        c.manual[0].family=reinterpret_cast<const char *>(u8"游ゴシック");
        const auto changed=patch(original,c);
        check(changed.starts_with("\xef\xbb\xbf[halo]\r\npath=My Games\\Halo CE\r\n; untouched custom settings\r\n"),"BOM/unrelated prefix altered");
        check(changed.find("[map_fallback]\r\nenabled=1\r\ncustom_provider=untouched\r\n")!=std::string::npos,"Downloader settings changed");
        check(changed.find("unknown_future_key=preserve exactly\r\n")!=std::string::npos,"Unknown font key lost");
        check(changed.find("; font_ui retired alias: system_font_x_offset=3\r\n")!=std::string::npos,"Legacy value not preserved as comment");
        check(changed.find("system_font_offset_x=-4\r\n")!=std::string::npos,"Canonical offset not emitted");
        check(changed.find("system_font_size = 21 ; size comment\r\n")!=std::string::npos,"Value/comment formatting not preserved");
        check(parse(changed)==c,"UTF-8/width/mode exact roundtrip");
        check(patch(changed,c)==changed,"Second save is not idempotent");
        auto native=c;
        auto &native_font=native.manual[static_cast<std::size_t>(Category::Large)];
        native_font.native_menu=true;native_font.native_size=125;native_font.native_width=80;
        native_font.native_offset_x=-8;native_font.native_offset_y=12;
        const auto saved_native=patch(original,native);
        check(parse(saved_native)==native,"Native menu transform settings did not roundtrip");
        check(parse(patch(saved_native,c))==c,"Preset export failed to clear native menu settings");
        native_font.native_menu=false;
        check(parse(patch(saved_native,native))==native,"Windows font selection did not preserve native adjustments");
        native_font.match_family=true;
        const auto matched=patch(saved_native,native);
        check(parse(matched)==native,"Outline matching lost manual size, width, or prior values");
        check(patch(matched,native)==matched,"Match font save is not idempotent");
        check(parse(patch(matched,c))==c,"Preset export failed to clear the match flag");
        rejected("[font_override]\nlarge_font_match_family=perhaps\n");
        rejected("[font_override]\nlarge_font_match_family=1\nlarge_font_native_menu=1\n");
        for(const auto &entry:font_family_matches) {
            check(match_r220_font_family(entry.pixels_sha256,entry.character_count,entry.pixel_bytes,
                                         entry.ascent,entry.descent)==&entry,"Audited font digest did not resolve");
            check(!match_r220_font_family(entry.pixels_sha256,entry.character_count,entry.pixel_bytes+1,
                                          entry.ascent,entry.descent),"Unexpected pixel size accepted");
            check(entry.keep_menu_clip_bottom==(entry.pixels_sha256.starts_with("222f7cf15ece")),
                  "Menu clip change must stay scoped to TW Ticker");
            check(std::string_view(entry.family).find("Interstate")==std::string_view::npos &&
                  (!entry.alternate_family || std::string_view(entry.alternate_family).find("Interstate")==std::string_view::npos),
                  "Automatic matching requires a font that ships with the release or Windows");
        }
        for(std::string_view digest:{"409538ee5415f062d44faa0c98c1de1d27aaf2af1c762cc7e20d4b33f5a0ef78",
                                     "e0655467395b61bc89e4a9dd34a2cec68d674f7121957e47dfce172703db3395"}) {
            const auto bytes=digest.starts_with("409538ee")?48048:27906;
            const auto *match=match_r220_font_family(digest,224,bytes,17,4);
            check(match && std::string_view(match->family)=="Overpass ExtraBold" && match->weight==400,
                  "System and English Large must select the bundled replacement");
        }
        const auto *gamespy=match_r220_font_family("c525c03cec9c96e007ab547712df415ab5ff819dd58eb79c460f279df3950b60",
                                                  1186,51231,11,3);
        check(gamespy && std::string_view(gamespy->family)=="Arial" && gamespy->weight==700,"Gamespy EN face");
        const auto *tw_small=match_r220_font_family("228037963bfb98b7aca3bb3f073645d0d7084226d8c2a0af8d68d1598bbd80ff",
                                                   1195,407160,15,4);
        const auto *tw_ticker=match_r220_font_family("222f7cf15ece213d8eb74c092a6b59b8e51c791928a5051957865252432f947c",
                                                    1195,271200,12,3);
        check(tw_small && tw_small->family && std::string_view(tw_small->family)=="LXGW WenKai Mono TC" &&
              tw_small->weight==700,"TW Small/Smaller match must select the audited outline");
        check(tw_ticker && tw_ticker->family && std::string_view(tw_ticker->family)=="Noto Sans Mono CJK TC" &&
              tw_ticker->weight==400,"TW Ticker match must select the audited outline");
        check(!match_r220_font_family("unknown",1186,51231,11,3),"Unknown font matched");
        rejected("[font_override]\nlarge_font_native_size=201\n");
        rejected("[font_override]\nlarge_font_native_width=12\n");
        rejected("[font_override]\nlarge_font_native_offset_y=-129\n");
        const auto conflict=parse("[font_override]\nsystem_font_offset_y=7\nsystem_font_y_offset=invalid_ignored_alias\n",&warnings);
        check(conflict.manual[0].offset_y==7 && warnings.size()==1,"Canonical key must win over alias");
        check(patch("[font_override]\nsystem_font_offset_y=7\nsystem_font_y_offset=invalid_ignored_alias\n",conflict).find("retired alias")!=std::string::npos,"Conflict alias not retired");
        const auto mixed=parse("[font_override]\nenabled=yes\nfont_ui_mode=optimized\nsmall_font_override=on\nsmall_font_width=auto\nsmall_font_offset_x=+12\n");
        check(mixed.enabled && mixed.mode==Mode::Automatic && mixed.manual[2].enabled && mixed.manual[2].width==0 && mixed.manual[2].offset_x==12,"Documented value aliases");
        auto fresh=Config{};fresh.mode=Mode::Manual;
        const auto appended=patch("[halo]\nvalue=unchanged",fresh);
        check(appended.starts_with("[halo]\nvalue=unchanged\n"),"Missing-section append damaged existing EOF");
        check(parse(appended)==fresh,"Missing-section patch config");
        check(parse(patch("",fresh))==fresh,"Empty document save");
        const auto split="[font_override]\nenabled=1\n[other]\nretain=1\n[font_override]\nsmall_font_size=15";
        const auto split_cfg=parse(split);check(parse(patch(split,split_cfg))==split_cfg,"Split sections exact roundtrip");
        for(const std::string key:{"system_font_size=0","system_font_size=97","system_font_width=-1","system_font_width=97","system_font_weight=-1","system_font_weight=1001","system_font_offset_x=129","system_font_offset_y=-129","system_font_shadow_offset_x=33","system_font_shadow_offset_y=-33","enabled=maybe","font_ui_mode=heuristic","small_font_size=99999999999999999999999999999999","small_font_size=15.5","small_font_size=","small_font_size=+","small_font_family="})rejected("[font_override]\n"+key+"\n");
        rejected("[font_override]\nsmall_font_size=13\nsmall_font_size=14\n");
        rejected("[font_override]\nsmall_font_size=13\nSMALL_FONT_SIZE=14\n");
        rejected("[font_override]\nmalformed active line\n");
        std::string nul="[font_override]\nenabled=1";nul.push_back('\0');nul+="small_font_size=13";rejected(nul);
        rejected(std::string(1024*1024+1,';'));
        rejected("[font_override]\nsmall_font_family="+std::string(129,'A')+"\n");
        rejected("[font_override]\nsmall_font_family="+std::string(32,'A')+"\n");
        rejected("[font_override]\nsmall_font_family=\xc0\xaf\n");
        rejected("[font_override]\nsmall_font_family=\xed\xa0\x80\n");
        rejected("[font_override]\nsmall_font_family=\xf4\x90\x80\x80\n");
        FontSpec lower_bound;lower_bound.size=1;lower_bound.width=0;lower_bound.weight=0;lower_bound.offset_x=-128;lower_bound.offset_y=128;lower_bound.shadow_x=-32;lower_bound.shadow_y=32;
        std::string error;check(validate_spec(lower_bound,error),"Inclusive parameter limits rejected");
        lower_bound.size=96;lower_bound.width=96;lower_bound.weight=1000;
        check(validate_spec(lower_bound,error),"Inclusive maximum limits rejected");
        FontSpec face;
        face.family=std::string(31,'A');check(validate_spec(face,error),"31 UTF-16 ASCII units rejected");
        face.family=std::string(32,'A');check(!validate_spec(face,error),"32 UTF-16 ASCII units accepted");
        const std::string cjk=reinterpret_cast<const char *>(u8"游");
        face.family.clear();for(int i=0;i<31;++i)face.family+=cjk;
        check(validate_spec(face,error),"31 CJK UTF-16 units rejected");
        face.family+=cjk;check(!validate_spec(face,error),"32 CJK UTF-16 units accepted");
        const std::string non_bmp=reinterpret_cast<const char *>(u8"\U0001F642");
        face.family.clear();for(int i=0;i<15;++i)face.family+=non_bmp;
        face.family+='A';check(validate_spec(face,error),"31 units containing surrogate pairs rejected");
        face.family+=non_bmp;check(!validate_spec(face,error),"33 units containing surrogate pairs accepted");
        Config bad;bad.mode=static_cast<Mode>(99);std::string out="unchanged";
        check(!patch_config("",bad,out,error) && out=="unchanged","Invalid mode patch mutated output");
    }
    void presets_tests() {
        constexpr auto console=static_cast<std::size_t>(Category::Console);
        Config baseline;baseline.mode=Mode::Manual;baseline.enabled=false;baseline.manual[0].size=35;
        baseline.manual[console].size=17;
        const auto saved=baseline;
        for(auto language:{"de","en","es","fr","it","jp","kr","tw"})for(auto aspect:{"4:3","16:9","21:9"}) {
            const auto r=resolve_preset(language,aspect,baseline);std::string error;
            check(r.found && validate_config(r.config,error),"Invalid eight-language/aspect preset");
            check(!r.config.enabled && r.config.mode==Mode::Automatic,"Preset ignored global enable or mode");
            check(!r.original_reference && !r.reference_authenticated,"Calibration marked as an original portable INI");
            check(!r.visually_verified,"Unobserved multi-aspect preset marked verified");
            check(r.config.manual[console].size==10,"Preset console size differs from common default");
            for(const auto &font:r.config.manual)
                check(font.family.find("Interstate")==std::string::npos,"Manual release preset depends on Interstate");
            auto exported=r.config;exported.mode=Mode::Manual;
            check(parse(patch("",exported))==exported,"Exported preset did not roundtrip as Manual");
            auto stale=baseline;stale.mode=Mode::Automatic;
            stale.manual[1].size=47;stale.manual[1].offset_y=-35;
            stale.manual[1].match_family=false;
            const auto before=stale;
            const auto editable=editable_config(stale,language,aspect);
            check(editable.mode==Mode::Manual && editable.manual==r.config.manual,
                  "Preset to Manual retained stale INI values instead of visible preset");
            check(editable.enabled==stale.enabled && stale==before,"Materialization mutated source/global enable");
            const auto ini=patch("[font_override]\nfont_ui_mode=auto\nlarge_font_size=47\n[other]\nkeep=yes\n",editable);
            const auto reloaded=parse(ini);
            check(reloaded==editable,"Save/Reload changed preset values or returned to Auto");
            check(ini.find("[other]\nkeep=yes\n")!=std::string::npos,"Preset Save altered unrelated INI section");
            auto tweaked=reloaded;tweaked.manual[1].offset_y+=1;tweaked.manual[1].size+=1;
            check(editable_config(tweaked,language,aspect)==tweaked,"Manual Save reset fine tuning to preset");
            check(parse(patch(ini,editable_config(tweaked,language,aspect)))==tweaked,"Fine tuning failed Save/Reload");
            check(patch(ini,reloaded)==ini,"Repeated preset Save is not idempotent");
        }
        check(baseline==saved,"Export preparation changed saved Manual values");
        for(auto aspect:{"4:3","16:9","21:9"}) {
            check(resolve_preset("JA",aspect,baseline).config==resolve_preset("jp",aspect,baseline).config,"Japanese alias");
            check(resolve_preset("KO",aspect,baseline).config==resolve_preset("kr",aspect,baseline).config,"Korean alias");
        }
        for(auto aspect:{"4:3","16:9","21:9"}) {
            const auto taiwanese=resolve_preset("tw",aspect,baseline);
            for(auto alias:{"zh","zh-tw","zh_tw"})
                check(resolve_preset(alias,aspect,baseline).config==taiwanese.config,"Taiwanese alias");
            for(const auto &font:taiwanese.config.manual)
                check(font.enabled && font.match_family,"Taiwanese preset must enable Match for all six categories");
        }
        auto unknown=resolve_preset("unknown","16:9",baseline);check(!unknown.found && unknown.config.manual==baseline.manual,"Unknown language applied unrelated preset");
        auto aspect=resolve_preset("it","32:9",baseline);check(!aspect.found && aspect.config.manual==baseline.manual,"Unsupported aspect applied unrelated preset");
        auto fallback=baseline;fallback.mode=Mode::Automatic;
        check(editable_config(fallback,"unknown","16:9")==baseline,"Unknown-language Manual transition changed fallback");
        check(editable_config(fallback,"it","32:9")==baseline,"Unsupported-aspect Manual transition changed fallback");
    }
    void user_files(char **args) {
        unsigned i=0;
        for(auto language:{"de","en","es","fr","it","jp","kr","tw"}) {
            std::ifstream file(args[i++],std::ios::binary);check(static_cast<bool>(file),"User calibration INI missing");
            const std::string text{std::istreambuf_iterator<char>(file),std::istreambuf_iterator<char>()};
            const auto c=parse(text);
            for(auto aspect:{"4:3","16:9","21:9"}) {
                const auto preset=resolve_preset(language,aspect,c);
                check(preset.found && preset.config.manual==c.manual && preset.config.enabled==c.enabled,
                      std::string("Imported font fields differ from user calibration: ")+language);
                auto exported=preset.config;exported.mode=Mode::Manual;
                check(parse(patch(text,exported))==c,std::string("User preset copy to Manual differs: ")+language);
            }
        }
    }
    void grouped_save_tests() {
        for(const std::string newline:{"\n","\r\n"}) {
            std::string raw="\xef\xbb\xbf[halo]"+newline+"keep=exact"+newline+"[font_override]"+newline+
                "; global choices"+newline+"enabled=1"+newline;
            for(unsigned i=0;i<category_count;++i) {
                const auto name=std::string(category_key(static_cast<Category>(i)));
                raw+=newline+";--- "+name+" ---"+newline+name+"_font_override=1"+newline+
                    "; manual font with UTF-8: 日本語"+newline+name+"_font_family=Arial"+newline+
                    name+"_font_size=17 ; keep size comment"+newline+
                    name+"_font_offset_y=-3"+newline+
                    name+"_font_shadow_offset_y=2"+newline;
            }
            const std::string tail="[custom_chat]"+newline+"enabled=1"+newline+"keep_this=unchanged";
            raw+=tail;
            auto c=parse(raw);
            auto saved=patch(raw,c);
            check(saved.starts_with("\xef\xbb\xbf[halo]"+newline+"keep=exact"+newline),"Prefix/BOM changed");
            check(saved.ends_with(tail),"Unrelated section or EOF changed");
            check(parse(saved)==c,"Grouping changed calibration");
            check(patch(saved,c)==saved,"Grouped save not idempotent");
            const auto first=saved.find(";--- system ---");
            check(saved.find("font_ui_mode=manual")<first && saved.find("font_ui_initialized=0")<first,"Global keys escaped global block");
            for(unsigned i=0;i<category_count;++i) {
                const auto name=std::string(category_key(static_cast<Category>(i)));
                const auto begin=saved.find(";--- "+name+" ---");
                const auto end=i+1<category_count?saved.find(";--- "+std::string(category_key(static_cast<Category>(i+1)))+" ---"):saved.find("[custom_chat]");
                for(const char *suffix:{"override","match_family","family","weight","size","width","offset_x","offset_y","shadow_offset_x","shadow_offset_y"}) {
                    const auto at=saved.find(name+"_font_"+suffix+"=");
                    check(at>begin && at<end,"Category setting outside its block: "+name+suffix);
                }
                check(saved.find(name+"_font_size=17 ; keep size comment"+newline+name+"_font_width=0")!=std::string::npos,"Width not inserted beside size");
                check(saved.find(name+"_font_override=1"+newline+name+"_font_match_family=0")!=std::string::npos,"Match not inserted beside override");
                for(bool match:{true,false,true,false}) {
                    c.manual[i].match_family=match;
                    const auto next=patch(saved,c);
                    auto expected=saved;
                    const auto key=name+"_font_match_family=";
                    const auto at=expected.find(key);
                    check(at!=std::string::npos,"Explicit Match key missing");
                    expected[at+key.size()]=match?'1':'0';
                    check(next==expected,"Match toggle moved settings or comments");
                    check(parse(next)==c,"Match toggle changed calibration");
                    check(patch(next,c)==next,"Repeated Match save not stable");
                    saved=next;
                }
            }
            check(saved.find("retired alias")==std::string::npos,"Match toggle emitted retired alias comment");
        }
        for(const std::string raw:{"", "\xef\xbb\xbf", "[halo]\nkeep=1", "[font_override]", "[font_override]\r\n; empty section\r\n[other]\r\nkeep=1"}) {
            auto c=parse(raw);const auto saved=patch(raw,c);
            check(parse(saved)==c,"Absent categories changed values");
            check(patch(saved,c)==saved,"Fresh category blocks are unstable");
            for(unsigned i=0;i<category_count;++i)
                check(saved.find(std::string(";--- ")+category_name(static_cast<Category>(i))+" ---")!=std::string::npos,"Absent category lacks named block");
        }
        const std::string split="[font_override]\nsystem_font_size=11\n[other]\nkeep=1\n[font_override]\nlarge_font_size=19\n";
        const auto c=parse(split);const auto saved=patch(split,c);
        check(parse(saved)==c && patch(saved,c)==saved,"Split sections changed settings");
        check(saved.find("system_font_width=0")<saved.find("[other]"),"Missing field escaped its section");
        check(saved.find("[other]\nkeep=1\n[font_override]")!=std::string::npos,"Split-section boundary changed");
    }
    void first_run_tests() {
        const std::string raw="[halo]\nkeep=yes\n[font_override]\nenabled=0\nfont_ui_mode=manual\nlarge_font_size=47\n[map_fallback]\nenabled=1\n";
        const auto legacy=parse(raw);
        for(auto lang:{"it","en","de","es","fr","jp","kr","tw"})for(auto aspect:{"4:3","16:9","21:9"}) {
            Config ready;
            check(first_run_config(legacy,lang,aspect,ready),"Supported language not initialized");
            const auto preset=resolve_preset(lang,aspect,legacy);
            check(ready.manual==preset.config.manual && ready.enabled && ready.mode==Mode::Manual && ready.initialized,
                  "One-time setup did not install enabled language preset in Manual");
            const auto written=patch(raw,ready);
            check(written.find("[map_fallback]\nenabled=1\n")!=std::string::npos,"Setup changed downloader config");
            const auto restarted=parse(written);
            check(restarted==ready,"Initialization marker or values lost on restart");
            Config unchanged;unchanged.manual[1].size=33;
            const auto sentinel=unchanged;
            check(!first_run_config(restarted,lang,aspect,unchanged) && unchanged==sentinel,"Restart repeated setup");
            auto manual=restarted;manual.manual[2].offset_y=5;manual.enabled=false;
            check(!first_run_config(manual,"kr","16:9",unchanged) && unchanged==sentinel,"Language change overwrote initialized manual settings");
            check(parse(patch(written,manual))==manual,"Manual edits lost initialization marker");
            auto already_correct=ready;already_correct.initialized=false;
            check(first_run_config(already_correct,lang,aspect,unchanged) && unchanged==ready,
                  "Matching legacy values were not marked initialized");
        }
        Config pending;const auto sentinel=pending;
        check(!first_run_config(legacy,"unknown","16:9",pending) && pending==sentinel,"Unknown language initialized too early");
        check(!first_run_config(legacy,"it","32:9",pending) && pending==sentinel,"Unsupported aspect silently installed preset");
        for(auto lang:{"ja","ko","zh-tw"})check(first_run_config(legacy,lang,"16:9",pending),"Runtime language alias not initialized");
    }
}
int main(int argc,char **argv) {
    try {
        if(argc!=1 && argc!=9)throw std::runtime_error("Usage: font_categories_config_tests [DE EN ES FR IT JP KR TW calibration INIs]");
        config_tests();presets_tests();first_run_tests();grouped_save_tests();if(argc==9)user_files(argv+1);
        std::cout<<"PASS font categories model/config/presets: "<<checks<<" assertions; user-files="<<(argc==9?8:0)<<"\n";
        return 0;
    } catch(const std::exception &e) {std::cerr<<"FAIL after "<<checks<<" assertions: "<<e.what()<<"\n";return 1;}
}
