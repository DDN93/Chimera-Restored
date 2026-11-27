// SPDX-License-Identifier: GPL-3.0-only
#include "model.hpp"
#include "focus_model.hpp"
#include "map_manager_config.hpp"
#include <charconv>
#include <map>
#include <utility>
#include <vector>

namespace Chimera::SettingsPanels {
namespace {
    struct Line {std::string text,eol;};
    std::string_view trim(std::string_view s) {
        const auto first=s.find_first_not_of(" \t\r\n");
        if(first==s.npos)return {};
        return s.substr(first,s.find_last_not_of(" \t\r\n")-first+1);
    }
    std::vector<Line> lines(std::string_view raw) {
        std::vector<Line> result;
        while(!raw.empty()) {
            auto end=raw.find('\n');
            auto part=raw.substr(0,end);
            std::string eol=end==raw.npos?"":"\n";
            if(!part.empty() && part.back()=='\r'){part.remove_suffix(1);eol="\r"+eol;}
            result.push_back({std::string(part),eol});
            if(end==raw.npos)break;
            raw.remove_prefix(end+1);
        }
        return result;
    }
    std::string_view uncomment(std::string_view s) {return trim(s.substr(0,s.find_first_of(";#")));}
    bool integer(std::string_view s,int &out) {
        s=uncomment(s);const auto result=std::from_chars(s.data(),s.data()+s.size(),out);
        return !s.empty() && result.ec==std::errc{} && result.ptr==s.data()+s.size();
    }
}
    bool parse_focus(std::string_view raw, FocusSettings &out, std::string &error) {
        if(raw.size() > 1024 * 1024 || raw.find('\0') != raw.npos) {
            error = "Invalid Focus INI";
            return false;
        }
        if(raw.starts_with("\xef\xbb\xbf")) raw.remove_prefix(3);
        FocusSettings result;
        bool active = false;
        bool section_seen = false;
        std::map<std::string, bool> seen;
        for(const auto &line : lines(raw)) {
            const auto text = uncomment(line.text);
            if(text.starts_with('[') && text.ends_with(']')) {
                active = text == "[focus]";
                if(active && std::exchange(section_seen, true)) {
                    error = "Duplicate [focus] section";
                    return false;
                }
                continue;
            }
            const auto eq = text.find('=');
            if(!active || eq == text.npos) continue;
            const auto key = trim(text.substr(0, eq));
            const auto value = text.substr(eq + 1);
            int parsed = 0;
            const bool boolean = key == "enabled" || key == "audio" || key == "vignette" || key == "world_audio";
            if(!boolean && key != "key_vk" && key != "duration_ms" && key != "speed_percent") continue;
            if(std::exchange(seen[std::string(key)], true) || !integer(value, parsed) ||
               (boolean && parsed != 0 && parsed != 1)) {
                error = "Invalid or duplicate Focus option: " + std::string(key);
                return false;
            }
            if(key == "enabled") result.enabled = parsed == 1;
            else if(key == "audio") result.audio = parsed == 1;
            else if(key == "vignette") result.vignette = parsed == 1;
            else if(key == "world_audio") result.world_audio = parsed == 1;
            else if(key == "key_vk") result.key = parsed;
            else if(key == "duration_ms") result.duration_ms = parsed;
            else result.speed_percent = parsed;
        }
        if(!valid_focus_settings(result)) {
            error = "Focus options outside supported key, duration or speed range";
            return false;
        }
        out = result;
        error.clear();
        return true;
    }

    bool patch_focus(std::string_view raw, const FocusSettings &settings, std::string &out, std::string &error) {
        FocusSettings previous;
        if(!parse_focus(raw, previous, error)) return false;
        if(!valid_focus_settings(settings)) {
            error = "Focus options outside supported key, duration or speed range";
            return false;
        }
        const std::string bounds_comment = "; duration_ms: " + std::to_string(focus_min_duration_ms) + ".." +
            std::to_string(focus_max_duration_ms) + ". speed_percent: " + std::to_string(focus_min_speed_percent) +
            ".." + std::to_string(focus_max_speed_percent) + ".";
        std::map<std::string, std::string> pending{
            {"audio", settings.audio ? "1" : "0"},
            {"duration_ms", std::to_string(settings.duration_ms)},
            {"enabled", settings.enabled ? "1" : "0"},
            {"key_vk", std::to_string(settings.key)},
            {"speed_percent", std::to_string(settings.speed_percent)},
            {"vignette", settings.vignette ? "1" : "0"},
            {"world_audio", settings.world_audio ? "1" : "0"}
        };
        const std::string eol = raw.find("\r\n") != raw.npos ? "\r\n" : "\n";
        out.clear();
        auto append_pending = [&]() {
            if(pending.empty()) return;
            if(!out.empty() && out.back() != '\n') out += eol;
            for(const auto &[key, value] : pending) out += key + "=" + value + eol;
            pending.clear();
        };
        bool active = false;
        bool present = false;
        for(auto &line : lines(raw)) {
            auto text = uncomment(line.text);
            if(text.starts_with("\xef\xbb\xbf")) text.remove_prefix(3);
            if(text.starts_with('[') && text.ends_with(']')) {
                if(active) append_pending();
                active = text == "[focus]";
                present |= active;
            }
            if(active) {
                if(line.text == "; duration_ms: 2500..5000. speed_percent: 50..95.") line.text = bounds_comment;
                const auto eq = line.text.find('=');
                if(eq != line.text.npos) {
                    auto key = pending.find(std::string(trim(std::string_view(line.text).substr(0, eq))));
                    if(key != pending.end()) {
                        auto start = line.text.find_first_not_of(" \t", eq + 1);
                        if(start == line.text.npos) start = line.text.size();
                        auto end = line.text.find_first_of(";#", start);
                        if(end == line.text.npos) end = line.text.size();
                        while(end > start && (line.text[end - 1] == ' ' || line.text[end - 1] == '\t')) --end;
                        line.text.replace(start, end - start, key->second);
                        pending.erase(key);
                    }
                }
            }
            out += line.text + line.eol;
        }
        if(!present) {
            if(!out.empty() && out.back() != '\n') out += eol;
            out += eol + "[focus]" + eol + "; Campaign Focus. key_vk is a Windows virtual key (0 = unbound)." + eol;
            out += bounds_comment + eol;
        }
        if(active || !present) append_pending();
        FocusSettings verified;
        if(parse_focus(out, verified, error) && verified == settings) return true;
        error = "Focus INI verification failed";
        return false;
    }

    bool parse_map_transfer_settings(std::string_view raw, MapTransferSettings &settings, std::string &error) {
        if(raw.size()>1024*1024 || raw.find('\0')!=raw.npos){error="Invalid map P2P INI";return false;}
        if(raw.starts_with("\xef\xbb\xbf"))raw.remove_prefix(3);
        bool active=false, section_seen=false;
        std::map<std::string,bool> seen;
        MapTransferSettings result;
        for(const auto &line:lines(raw)) {
            const auto text=uncomment(line.text);
            if(text.starts_with('[') && text.ends_with(']')) {
                active=text=="[map_p2p]";
                if(active && std::exchange(section_seen,true)){error="Duplicate [map_p2p] section";return false;}
                continue;
            }
            const auto eq=text.find('=');
            if(!active || eq==text.npos)continue;
            const auto key=trim(text.substr(0,eq)), value=trim(text.substr(eq+1));
            const bool rate=key=="upload_idle_kib" || key=="upload_multiplayer_kib";
            if(!rate && key!="enabled" && key!="sharing_enabled" && key!="share_all")continue;
            if(std::exchange(seen[std::string(key)],true)){error="Duplicate map P2P option: "+std::string(key);return false;}
            if(rate) {
                int limit;
                if(!integer(value,limit) || limit<static_cast<int>(Maps::min_upload_kib) || limit>static_cast<int>(Maps::max_upload_kib)) {
                    error="Invalid map upload limit: "+std::string(key);return false;
                }
                (key=="upload_idle_kib"?result.policy.idle_kib:result.policy.multiplayer_kib)=static_cast<unsigned>(limit);
            }else {
                const bool on=value=="1" || value=="true";
                if(!on && value!="0" && value!="false"){error="Invalid map P2P flag: "+std::string(key);return false;}
                if(key=="enabled")result.p2p=on;
                else if(key=="sharing_enabled")result.sharing=on;
                else result.policy.share_all=on;
            }
        }
        // Older INIs with an explicit sharing choice selected maps individually.
        if(seen.count("sharing_enabled") && !seen.count("share_all"))result.policy.share_all=false;
        settings=result;error.clear();return true;
    }
    static bool patch_map_p2p_option(std::string_view raw,std::string_view option,std::string_view value,std::string &out,std::string &error) {
        if(raw.size()>1024*1024 || raw.find('\0')!=raw.npos){error="Invalid map P2P INI";return false;}
        const std::string eol=raw.find("\r\n")!=raw.npos?"\r\n":"\n";
        std::string output;bool active=false,section=false,found=false,inserted=false;
        auto append=[&]() {
            if(found || inserted)return;
            if(!output.empty() && output.back()!='\n')output+=eol;
            output+=std::string(option)+"="+std::string(value)+eol;inserted=true;
        };
        for(auto line:lines(raw)) {
            auto text=uncomment(line.text);
            if(text.starts_with("\xef\xbb\xbf"))text.remove_prefix(3);
            if(text.starts_with('[') && text.ends_with(']')) {
                if(active)append();
                active=text=="[map_p2p]";
                if(active && std::exchange(section,true)){error="Duplicate [map_p2p] section";return false;}
            } else if(active) {
                const auto eq=text.find('=');
                if(eq!=text.npos && trim(text.substr(0,eq))==option) {
                    if(std::exchange(found,true)){error="Duplicate map P2P option: "+std::string(option);return false;}
                    const auto raw_eq=line.text.find('=');
                    auto start=line.text.find_first_not_of(" \t",raw_eq+1);
                    if(start==line.text.npos)start=line.text.size();
                    auto end=line.text.find_first_of(";#",start);
                    if(end==line.text.npos)end=line.text.size();
                    while(end>start && (line.text[end-1]==' ' || line.text[end-1]=='\t'))--end;
                    line.text.replace(start,end-start,value);
                }
            }
            output+=line.text+line.eol;
        }
        if(!section) {
            if(!output.empty() && output.back()!='\n')output+=eol;
            if(!output.empty())output+=eol;
            output+="[map_p2p]"+eol;
        }
        if(active || !section)append();
        out=std::move(output);error.clear();return true;
    }
    bool patch_map_p2p_enabled(std::string_view raw,bool enabled,std::string &out,std::string &error) {
        return patch_map_p2p_option(raw,"enabled",enabled?"1":"0",out,error);
    }
    bool patch_map_sharing_enabled(std::string_view raw,bool enabled,std::string &out,std::string &error) {
        return patch_map_p2p_option(raw,"sharing_enabled",enabled?"1":"0",out,error);
    }
    bool patch_map_sharing_policy(std::string_view raw,Maps::SharingPolicy policy,std::string &out,std::string &error) {
        if(policy.idle_kib<Maps::min_upload_kib || policy.idle_kib>Maps::max_upload_kib ||
            policy.multiplayer_kib<Maps::min_upload_kib || policy.multiplayer_kib>Maps::max_upload_kib) {
            error="Map upload limits must be 8-16384 KiB/s";return false;
        }
        std::string scoped,idle;
        return patch_map_p2p_option(raw,"share_all",policy.share_all?"1":"0",scoped,error) &&
            patch_map_p2p_option(scoped,"upload_idle_kib",std::to_string(policy.idle_kib),idle,error) &&
            patch_map_p2p_option(idle,"upload_multiplayer_kib",std::to_string(policy.multiplayer_kib),out,error);
    }

    const char *mode_name(HudMode mode) noexcept {
        switch(mode){case HudMode::Restored:return "restored";case HudMode::Xbox:return "xbox";
            case HudMode::PC:return "pc";default:return "manual";}
    }
    bool parse_hud(std::string_view raw,HudConfig &out,std::string &error) {
        if(raw.size()>1024*1024 || raw.find('\0')!=raw.npos){error="Invalid chimera.ini size or encoding";return false;}
        if(raw.starts_with("\xef\xbb\xbf"))raw.remove_prefix(3);
        HudConfig next;bool section=false;std::map<std::string,bool> seen;
        for(const auto &line:lines(raw)) {
            auto text=uncomment(line.text);
            if(text.starts_with('[') && text.ends_with(']')) {
                section=text=="[hud_layout]";
                if(section && next.present){error="Duplicate [hud_layout] section";return false;}
                if(section)next.present=true;
                continue;
            }
            if(!section || text.empty())continue;
            auto at=text.find('=');if(at==text.npos)continue;
            auto key=trim(text.substr(0,at)),value=trim(text.substr(at+1));
            if(key!="mode" && key!="margin_x" && key!="margin_y")continue;
            if(seen[std::string(key)]){error="Duplicate HUD key: "+std::string(key);return false;}
            seen[std::string(key)]=true;
            if(key=="mode") {
                if(value=="manual")next.mode=HudMode::Manual;
                else if(value=="restored")next.mode=HudMode::Restored;
                else if(value=="xbox")next.mode=HudMode::Xbox;
                else if(value=="pc")next.mode=HudMode::PC;
                else {error="HUD mode must be manual/restored/xbox/pc";return false;}
            } else if(!integer(value,key=="margin_x"?next.manual.x:next.manual.y)) {
                error="HUD margin must be an integer";return false;
            }
        }
        if(next.present && (!seen["mode"] || !seen["margin_x"] || !seen["margin_y"])) {
            error="Incomplete [hud_layout]: mode, margin_x and margin_y are required";return false;
        }
        if(!valid(next.manual)){error="HUD range: X 8..48, Y 8..36 (640x480 units)";return false;}
        out=next;error.clear();return true;
    }
    bool patch_hud(std::string_view raw,const HudConfig &config,std::string &out,std::string &error) {
        HudConfig previous;
        if(!parse_hud(raw,previous,error) || !valid(config.manual))return false;
        std::map<std::string,std::string> values{{"mode",mode_name(config.mode)},
            {"margin_x",std::to_string(config.manual.x)},{"margin_y",std::to_string(config.manual.y)}};
        const std::string eol=raw.find("\r\n")!=raw.npos?"\r\n":"\n";
        auto parts=lines(raw);bool active=false;out.clear();
        for(auto &line:parts) {
            auto text=uncomment(line.text);
            if(text.starts_with("\xef\xbb\xbf"))text.remove_prefix(3);
            if(text.starts_with('[') && text.ends_with(']'))active=text=="[hud_layout]";
            if(active) {
                auto equal=line.text.find('=');
                if(equal!=std::string::npos) {
                    std::string key(trim(std::string_view(line.text).substr(0,equal)));
                    if(values.contains(key)) {
                        auto start=line.text.find_first_not_of(" \t",equal+1);
                        if(start==std::string::npos)start=line.text.size();
                        auto end=line.text.find_first_of(";#",start);
                        if(end==std::string::npos)end=line.text.size();
                        while(end>start && (line.text[end-1]==' ' || line.text[end-1]=='\t'))--end;
                        line.text.replace(start,end-start,values.at(key));
                    }
                }
            }
            out+=line.text+line.eol;
        }
        if(!previous.present) {
            if(!out.empty() && out.back()!='\n')out+=eol;
            out+=eol+"[hud_layout]"+eol;
            out+="; Live HUD panel. Saved values take priority over legacy preferences.txt."+eol;
            out+="; mode: restored=32x24, xbox=48x36, pc=8x8, manual=margin_x/margin_y."+eol;
            out+="; Margins use Halo's 640x480 HUD units. X 8..48, Y 8..36."+eol;
            for(const auto &key:{"mode","margin_x","margin_y"})out+=std::string(key)+"="+values.at(key)+eol;
        }
        auto expected=config;expected.present=true;HudConfig verified;
        if(!parse_hud(out,verified,error) || verified!=expected){error="HUD save verification failed";return false;}
        return true;
    }
    namespace {
        auto spartan_numbers(SpartanConfig &c) {
            return std::map<std::string,float *>{{"speed",&c.speed},{"melee",&c.melee},{"incoming",&c.incoming},{"jump",&c.jump},{"push_amount",&c.push_amount},
                {"os_speed",&c.overshield.speed},{"os_melee",&c.overshield.melee},{"os_incoming",&c.overshield.incoming},{"os_jump",&c.overshield.jump},{"os_push_amount",&c.overshield.push_amount}};
        }
        auto spartan_flags(SpartanConfig &c) {
            return std::map<std::string,bool *>{{"shield_melee",&c.shield_melee},{"melee_push",&c.melee_push},{"launch_on_kill",&c.launch_on_kill},{"launch_always",&c.launch_always},{"instant_kill",&c.instant_kill},
                {"os_enabled",&c.overshield.enabled},{"os_speed_on",&c.overshield.speed_on},{"os_melee_on",&c.overshield.melee_on},{"os_incoming_on",&c.overshield.incoming_on},
                {"os_jump_on",&c.overshield.jump_on},{"os_push_on",&c.overshield.push_on},{"os_melee_push",&c.overshield.melee_push},
                {"os_launch_on_kill",&c.overshield.launch_on_kill},{"os_launch_always",&c.overshield.launch_always},{"os_instant_kill",&c.overshield.instant_kill}};
        }
    }
    bool parse_spartan_custom(std::string_view raw,SpartanConfig &out,std::string &error) {
        if(raw.size()>1024*1024 || raw.find('\0')!=raw.npos){error="Invalid INI size or NUL";return false;}
        if(raw.starts_with("\xef\xbb\xbf"))raw.remove_prefix(3);
        auto next=custom_spartan();auto numbers=spartan_numbers(next);auto flags=spartan_flags(next);
        bool legacy_hulk=false,legacy_auto=false;float legacy_damage=3,legacy_push=2;
        flags["hulk"]=&legacy_hulk;flags["hulk_overshield"]=&legacy_auto;
        numbers["hulk_melee"]=&legacy_damage;numbers["hulk_push"]=&legacy_push;
        bool active=false,present=false;std::map<std::string,bool> seen;
        for(const auto &line:lines(raw)) {
            auto text=uncomment(line.text);
            if(text.starts_with('[') && text.ends_with(']')) {
                active=text=="[spartan_custom]";
                if(active && present){error="Duplicate [spartan_custom]";return false;}
                present|=active;continue;
            }
            if(!active)continue;
            auto at=text.find('=');if(at==text.npos)continue;
            const std::string key(trim(text.substr(0,at)));const auto value=trim(text.substr(at+1));
            if(key!="effects_version" && !numbers.contains(key) && !flags.contains(key))continue;
            if(seen[key]){error="Duplicate Spartan key: "+key;return false;}seen[key]=true;
            if(key=="effects_version") {if(value!="2"){error="Unsupported Spartan effects version";return false;}continue;}
            if(flags.contains(key)) {
                if(value!="0" && value!="1"){error=key+" must be 0 or 1";return false;}*flags.at(key)=value=="1";
            } else {
                auto &field=*numbers.at(key);const auto result=std::from_chars(value.data(),value.data()+value.size(),field);
                if(value.empty() || result.ec!=std::errc{} || result.ptr!=value.data()+value.size()){error="Invalid Spartan number";return false;}
            }
        }
        // Previous releases allowed .25..1; migrate only that known range.
        // Zero, negatives, NaN and out-of-range values remain validation errors.
        for(auto *amount:{&next.push_amount,&next.overshield.push_amount,&legacy_push})
            if(std::isfinite(*amount) && *amount>=.25F && *amount<1)*amount=1;
        if(!valid_spartan_values(1,legacy_damage,1,1,legacy_push)){error="Invalid legacy Hulk values";return false;}
        if(!seen["effects_version"]) {
            // Legacy melee_push was a master switch. Its OFF must stay OFF.
            if(!seen["launch_on_kill"])next.launch_on_kill=next.melee_push;
            if(legacy_auto && !seen["os_enabled"]) {
                auto &o=next.overshield;o.enabled=true;o.melee_on=o.push_on=true;
                o.melee=legacy_damage;o.push_amount=legacy_push;o.launch_always=next.melee_push;
            } else if(legacy_hulk && !legacy_auto) {
                next.melee=legacy_damage;next.push_amount=legacy_push;next.launch_always=next.melee_push;
            }
        }
        if(present && !seen["shield_melee"])next.shield_melee=false; // old Custom stays unchanged
        if(!valid_spartan(next)){error="Spartan values outside supported range";return false;}
        out=next;error.clear();return true;
    }
    bool patch_spartan_custom(std::string_view raw,const SpartanConfig &config,std::string &out,std::string &error) {
        SpartanConfig previous;if(!valid_spartan(config) || !parse_spartan_custom(raw,previous,error))return false;
        auto copy=config;std::map<std::string,std::string> values{{"effects_version","2"}};
        for(const auto &[key,field]:spartan_numbers(copy)) {char b[32];auto result=std::to_chars(b,b+sizeof(b),*field);values[key]=std::string(b,result.ptr);}
        for(const auto &[key,field]:spartan_flags(copy))values[key]=*field?"1":"0";
        const std::string eol=raw.find("\r\n")!=raw.npos?"\r\n":"\n";
        bool active=false,present=false;out.clear();
        auto remaining=[&](){if(!out.empty() && out.back()!='\n')out+=eol;for(const auto &[key,value]:values)out+=key+"="+value+eol;values.clear();};
        for(auto line:lines(raw)) {
            auto text=uncomment(line.text);if(text.starts_with("\xef\xbb\xbf"))text.remove_prefix(3);
            if(text.starts_with('[') && text.ends_with(']')) {
                if(active)remaining();
                active=text=="[spartan_custom]";present|=active;
            }
            if(active) {
                if(line.text=="; Books resets all values, including melee_push=1 and push_amount=1.00.")
                    line.text="; Books: Gentle + Launch on kill, push 1x, shield melee ON; overshield OFF.";
                if(line.text=="; speed .80-1.50; melee 1-2; incoming .50-1; jump 1-1.10; push_amount .25-2." ||
                   line.text=="; speed .8-1.5; melee 1-3; incoming .5-1; jump 1-1.1; push_amount .25-2." ||
                   line.text=="; speed .80-1.50; melee 1-3; incoming .50-1; jump 1-1.10; push_amount .25-2." ||
                   line.text=="; speed .8-1.5; melee 1-3; incoming .5-1; jump 1-1.1; push_amount 1-2." ||
                   line.text=="; speed .80-1.50; melee 1-3; incoming .50-1; jump 1-1.10; push_amount 1-2.")
                    line.text="; speed .8-1.5; melee 1-3; incoming .5-1; jump 1-1.3; push_amount 1-2.";
                const auto eq=line.text.find('=');
                if(eq!=line.text.npos) {
                    const std::string key(trim(std::string_view(line.text).substr(0,eq)));
                    if(key=="hulk" || key=="hulk_overshield" || key=="hulk_melee" || key=="hulk_push") {
                        line.text="; migrated to effects_version=2: "+line.text;
                    } else if(values.contains(key)) {
                        auto start=line.text.find_first_not_of(" \t",eq+1);if(start==line.text.npos)start=line.text.size();
                        auto end=line.text.find_first_of(";#",start);if(end==line.text.npos)end=line.text.size();
                        while(end>start && (line.text[end-1]==' ' || line.text[end-1]=='\t'))--end;
                        line.text.replace(start,end-start,values.at(key));values.erase(key);
                    }
                }
            }
            out+=line.text+line.eol;
        }
        if(!present) {
            if(!out.empty() && out.back()!='\n')out+=eol;
            out+=eol+"[spartan_custom]"+eol+"; Saved Custom only. Every launch starts in Original; select Custom to apply."+eol+
                "; Independent effects: melee_push, launch_on_kill, launch_always, instant_kill, shield_melee."+eol+
                "; os_* choices add temporary overshield effects; unchecked means inherit base."+eol+
                "; Strongest value wins (incoming: lowest). No multiplication; base restored on loss."+eol+
                "; speed .8-1.5; melee 1-3; incoming .5-1; jump 1-1.3; push_amount 1-2."+eol;
        }
        if(active || !present)remaining();
        SpartanConfig verified;copy.mode=SpartanMode::Custom;
        if(!parse_spartan_custom(out,verified,error) || verified!=copy){error="Spartan INI verification failed";return false;}
        return true;
    }
}

#include "visual_model.hpp"
namespace Chimera::SettingsPanels {
    bool parse_visual(std::string_view raw,VisualConfig &out,std::string &error) {
        if(raw.size()>1024*1024 || raw.find('\0')!=raw.npos){error="Invalid visual INI";return false;}
        if(raw.starts_with("\xef\xbb\xbf"))raw.remove_prefix(3);
        VisualConfig next;bool active=false;std::map<std::string,bool> seen;
        for(const auto &line:lines(raw)) {
            auto t=uncomment(line.text);
            if(t.starts_with('[') && t.ends_with(']')) {
                active=t=="[visual]";
                if(active && next.present){error="Duplicate [visual]";return false;}
                if(active)next.present=true;
                continue;
            }
            if(!active)continue;
            auto eq=t.find('=');if(eq==t.npos)continue;
            auto key=trim(t.substr(0,eq)),val=trim(t.substr(eq+1));
            if(key!="fov_mode" && key!="fov" && key!="widescreen" && key!="weapon_fov" && key!="show_fps" && key!="limit_fps" && key!="fps")continue;
            if(seen[std::string(key)]){error="Duplicate visual key";return false;}seen[std::string(key)]=true;
            int n=0;
            if(key=="fov") {
                auto v=std::from_chars(val.data(),val.data()+val.size(),next.fov);
                if(v.ec!=std::errc{} || v.ptr!=val.data()+val.size()){error="Invalid FOV";return false;}
            } else {
                if(!integer(val,n)){error="Invalid visual integer";return false;}
                if(key=="fov_mode")next.fov_mode=n;
                else if(key=="widescreen")next.widescreen=n;
                else if(key=="fps")next.fps=n;
                else {
                    if(n!=0 && n!=1){error="Visual flags require 0/1";return false;}
                    if(key=="weapon_fov")next.weapon_fov=n;
                    if(key=="show_fps")next.show_fps=n;
                    if(key=="limit_fps")next.limit_fps=n;
                }
            }
        }
        if(next.present && seen.size()!=7){error="Incomplete [visual]";return false;}
        if(!valid(next)){error="Visual values out of range";return false;}
        out=next;error.clear();return true;
    }
    bool patch_visual(std::string_view raw,const VisualConfig &c,std::string &out,std::string &error) {
        VisualConfig old;if(!parse_visual(raw,old,error) || !valid(c))return false;
        char number[48];auto encoded=std::to_chars(number,number+sizeof(number),c.fov);
        std::map<std::string,std::string> values{{"fov_mode",std::to_string(c.fov_mode)},{"fov",std::string(number,encoded.ptr)},
            {"widescreen",std::to_string(c.widescreen)},{"weapon_fov",c.weapon_fov?"1":"0"},{"show_fps",c.show_fps?"1":"0"},
            {"limit_fps",c.limit_fps?"1":"0"},{"fps",std::to_string(c.fps)}};
        auto parts=lines(raw);const std::string eol=raw.find("\r\n")!=raw.npos?"\r\n":"\n";bool active=false;out.clear();
        for(auto &line:parts) {
            auto t=uncomment(line.text);if(t.starts_with("\xef\xbb\xbf"))t.remove_prefix(3);
            if(t.starts_with('[') && t.ends_with(']'))active=t=="[visual]";
            if(active) {
                auto eq=line.text.find('=');if(eq!=line.text.npos) {
                    std::string k(trim(std::string_view(line.text).substr(0,eq)));
                    if(values.contains(k)) {
                        auto start=line.text.find_first_not_of(" \t",eq+1);if(start==line.text.npos)start=line.text.size();
                        auto end=line.text.find_first_of(";#",start);if(end==line.text.npos)end=line.text.size();
                        while(end>start && (line.text[end-1]==' ' || line.text[end-1]=='\t'))--end;
                        line.text.replace(start,end-start,values[k]);
                    }
                }
            }
            out+=line.text+line.eol;
        }
        if(!old.present) {
            if(!out.empty() && out.back()!='\n')out+=eol;
            out+=eol+"[visual]"+eol+"; Saved Visual panel settings override legacy preferences after startup."+eol;
            out+="; fov_mode: 0=auto, 1=horizontal degrees, 2=vertical degrees, 3=original."+eol;
            out+="; widescreen: 0=off (requires native fonts), 1=normal, 2=center HUD, 3=16:9 HUD."+eol;
            out+="; weapon_fov/show_fps/limit_fps: 0=off, 1=on. fps: 30..1000; fov: 30..150."+eol;
            for(const auto &[k,v]:values)out+=k+"="+v+eol;
        }
        auto expected=c;expected.present=true;VisualConfig verify;
        if(!parse_visual(out,verify,error) || verify!=expected){error="Visual verification failed";return false;}
        return true;
    }
}
