// SPDX-License-Identifier: GPL-3.0-only
#include "model.hpp"

#include <algorithm>
#include <charconv>
#include <map>
#include <optional>
#include <utility>

namespace Chimera::FontCategories {
    namespace {
        constexpr std::size_t max_ini_bytes = 1024 * 1024;
        constexpr std::array<const char *, category_count> names = {
            "System", "Large", "Small", "Smaller", "Ticker", "Console"};
        constexpr std::array<const char *, category_count> keys = {
            "system", "large", "small", "smaller", "ticker", "console"};
        struct Line { std::string text, ending; };
        struct Entry { std::string value; std::size_t line = 0; };
        struct Document {
            std::string bom;
            std::vector<Line> lines;
            std::map<std::string, Entry> values;
            std::optional<std::size_t> first_section_line;
            std::optional<std::size_t> last_section_end;
            std::string newline = "\r\n";
        };
        std::string_view trim(std::string_view v) {
            while(!v.empty() && (v.front() == ' ' || v.front() == '\t')) v.remove_prefix(1);
            while(!v.empty() && (v.back() == ' ' || v.back() == '\t')) v.remove_suffix(1);
            return v;
        }
        std::string lower(std::string_view v) {
            std::string result(v);
            for(auto &c : result) if(c >= 'A' && c <= 'Z') c = static_cast<char>(c + ('a' - 'A'));
            return result;
        }
        bool valid_utf8(std::string_view v,std::size_t &utf16_units) {
            utf16_units=0;
            for(std::size_t i=0;i<v.size();) {
                auto b = static_cast<unsigned char>(v[i++]);
                if(b < 0x80) { if(b < 32 || b == 127) return false; ++utf16_units;continue; }
                unsigned count=0; unsigned value=0, minimum=0;
                if(b >= 0xc2 && b <= 0xdf) {count=1;value=b&31;minimum=0x80;}
                else if(b >= 0xe0 && b <= 0xef) {count=2;value=b&15;minimum=0x800;}
                else if(b >= 0xf0 && b <= 0xf4) {count=3;value=b&7;minimum=0x10000;}
                else return false;
                if(count > v.size()-i) return false;
                while(count--) {
                    auto c=static_cast<unsigned char>(v[i++]);
                    if((c&0xc0)!=0x80) return false;
                    value=(value<<6)|(c&63);
                }
                if(value<minimum || value>0x10ffff || (value>=0xd800 && value<=0xdfff))return false;
                utf16_units+=value>0xffff?2:1;
            }
            return true;
        }
        bool valid_family(std::string_view family) {
            if(family.empty() || family.size()>128 || family.find_first_of(";#")!=std::string_view::npos)return false;
            std::size_t utf16_units=0;
            return valid_utf8(family,utf16_units) && utf16_units<=31;
        }
        bool known_key(const std::string &key) {
            if(key == "enabled" || key == "font_ui_mode" || key == "font_ui_initialized") return true;
            for(auto prefix : keys) {
                const std::string p = std::string(prefix) + "_font_";
                for(auto suffix : {"override","family","weight","size","width","offset_x","offset_y",
                                   "native_menu","native_size","native_width","native_offset_x","native_offset_y","match_family",
                                   "shadow_offset_x","shadow_offset_y","x_offset","y_offset"})
                    if(key == p + suffix) return true;
            }
            return false;
        }
        std::pair<std::string_view,std::string_view> value_and_comment(std::string_view v) {
            auto pos=v.find_first_of(";#");
            if(pos==std::string_view::npos)return {trim(v),{}};
            std::size_t begin=pos;
            while(begin>0 && (v[begin-1]==' ' || v[begin-1]=='\t'))--begin;
            return {trim(v.substr(0,begin)),v.substr(begin)};
        }
        bool read_document(std::string_view raw, Document &doc, std::string &error) {
            if(raw.size()>max_ini_bytes || raw.find('\0')!=std::string_view::npos) {
                error="chimera.ini exceeds 1 MiB or contains NUL"; return false;
            }
            if(raw.starts_with("\xef\xbb\xbf")) {doc.bom="\xef\xbb\xbf";raw.remove_prefix(3);}
            bool newline_seen=false;
            for(std::size_t at=0;at<raw.size();) {
                const auto end=raw.find_first_of("\r\n",at);
                if(end==std::string_view::npos) {doc.lines.push_back({std::string(raw.substr(at)),""});break;}
                std::size_t next=end+1;
                if(raw[end]=='\r' && next<raw.size() && raw[next]=='\n')++next;
                std::string ending(raw.substr(end,next-end));
                if(!newline_seen) {doc.newline=ending;newline_seen=true;}
                doc.lines.push_back({std::string(raw.substr(at,end-at)),std::move(ending)});at=next;
            }
            bool in_fonts=false;
            for(std::size_t i=0;i<doc.lines.size();++i) {
                auto line=trim(doc.lines[i].text);
                if(line.empty() || line.front()==';' || line.front()=='#')continue;
                if(line.front()=='[') {
                    if(in_fonts)doc.last_section_end=i;
                    const auto close=line.find(']');
                    if(close==std::string_view::npos) {in_fonts=false;continue;}
                    in_fonts=lower(trim(line.substr(1,close-1)))=="font_override";
                    if(in_fonts) {
                        if(!doc.first_section_line)doc.first_section_line=i;
                        doc.last_section_end=doc.lines.size();
                    }
                    continue;
                }
                if(!in_fonts)continue;
                const auto eq=line.find('=');
                if(eq==std::string_view::npos) {error="Malformed font_override line "+std::to_string(i+1);return false;}
                const auto key=lower(trim(line.substr(0,eq)));
                if(!known_key(key))continue;
                if(doc.values.count(key)) {error="Duplicate font_override key: "+key;return false;}
                const auto parts=value_and_comment(line.substr(eq+1));
                doc.values.emplace(key,Entry{std::string(parts.first),i});
            }
            return true;
        }
        bool number(std::string_view text, int &result) {
            text=trim(text);
            if(!text.empty() && text.front()=='+')text.remove_prefix(1);
            if(text.empty())return false;
            int value=0;
            const auto r=std::from_chars(text.data(),text.data()+text.size(),value);
            if(r.ec!=std::errc{} || r.ptr!=text.data()+text.size())return false;
            result=value;return true;
        }
        bool boolean(std::string_view text, bool &result) {
            const auto value=lower(trim(text));
            if(value=="1" || value=="true" || value=="yes" || value=="on") {result=true;return true;}
            if(value=="0" || value=="false" || value=="no" || value=="off") {result=false;return true;}
            return false;
        }
        std::map<std::string,std::string> serialized_values(const Config &config) {
            std::map<std::string,std::string> values;
            values["enabled"]=config.enabled?"1":"0";
            values["font_ui_mode"]=config.mode==Mode::Automatic?"auto":"manual";
            values["font_ui_initialized"]=config.initialized?"1":"0";
            for(std::size_t i=0;i<category_count;++i) {
                const auto &s=config.manual[i];const auto prefix=std::string(keys[i])+"_font_";
                values[prefix+"override"]=s.enabled?"1":"0";
                values[prefix+"family"]=s.family;
                values[prefix+"match_family"]=s.match_family?"1":"0";
                if(s.native_menu || s.native_size!=100 || s.native_width!=0 || s.native_offset_x || s.native_offset_y) {
                    values[prefix+"native_menu"]=s.native_menu?"1":"0";
                    values[prefix+"native_size"]=std::to_string(s.native_size);
                    values[prefix+"native_width"]=std::to_string(s.native_width);
                    values[prefix+"native_offset_x"]=std::to_string(s.native_offset_x);
                    values[prefix+"native_offset_y"]=std::to_string(s.native_offset_y);
                }
                values[prefix+"size"]=std::to_string(s.size);values[prefix+"width"]=std::to_string(s.width);
                values[prefix+"weight"]=std::to_string(s.weight);
                values[prefix+"offset_x"]=std::to_string(s.offset_x);values[prefix+"offset_y"]=std::to_string(s.offset_y);
                values[prefix+"shadow_offset_x"]=std::to_string(s.shadow_x);values[prefix+"shadow_offset_y"]=std::to_string(s.shadow_y);
            }
            return values;
        }
    }

    const char *category_name(Category c) noexcept {const auto i=static_cast<std::size_t>(c);return i<category_count?names[i]:"Unknown";}
    const char *category_key(Category c) noexcept {const auto i=static_cast<std::size_t>(c);return i<category_count?keys[i]:"unknown";}

    bool validate_spec(const FontSpec &s, std::string &error) {
        if(s.native_size<25 || s.native_size>200 || (s.native_width!=0 && (s.native_width<25 || s.native_width>200)))
            error="native size must be 25..200%; width 0 or 25..200%";
        else if(s.native_menu && s.match_family)error="native menu transform and outline matching cannot be enabled together";
        else if(s.size<1 || s.size>96)error="font size must be 1..96 virtual units";
        else if(s.width<0 || s.width>96)error="font width must be 0(auto)..96 virtual units";
        else if(s.weight<0 || s.weight>1000)error="font weight must be 0..1000";
        else if(s.offset_x < -128 || s.offset_x>128 || s.offset_y < -128 || s.offset_y>128 ||
                s.native_offset_x < -128 || s.native_offset_x>128 || s.native_offset_y < -128 || s.native_offset_y>128)
            error="font offsets must be -128..128 stock INI units";
        else if(s.shadow_x < -32 || s.shadow_x>32 || s.shadow_y < -32 || s.shadow_y>32)error="shadow offsets must be -32..32 stock INI units";
        else if(!valid_family(s.family))error="font family must be valid UTF-8 fitting GDI's 31 UTF-16 units, without controls or comment delimiters";
        else {error.clear();return true;}
        return false;
    }
    bool validate_config(const Config &config, std::string &error) {
        if(config.mode!=Mode::Automatic && config.mode!=Mode::Manual) {error="Invalid font UI mode";return false;}
        for(std::size_t i=0;i<category_count;++i)if(!validate_spec(config.manual[i],error)) {error=std::string(names[i])+": "+error;return false;}
        error.clear();return true;
    }

    bool parse_config(std::string_view raw, Config &config, std::string &error, std::vector<std::string> &warnings) {
        Document doc;
        if(!read_document(raw,doc,error))return false;
        Config candidate;candidate.enabled=false;
        for(auto &s:candidate.manual)s.enabled=false;
        std::vector<std::string> issues;
        auto bool_value=[&](const std::string &key,bool &field) {
            const auto it=doc.values.find(key);if(it==doc.values.end())return true;
            if(!boolean(it->second.value,field)) {error="Invalid boolean for font_override."+key;return false;}return true;
        };
        auto int_value=[&](const std::string &key,int &field) {
            const auto it=doc.values.find(key);if(it==doc.values.end())return true;
            if(key.ends_with("_font_width") && lower(trim(it->second.value))=="auto") {field=0;return true;}
            if(!number(it->second.value,field)) {error="Invalid integer for font_override."+key;return false;}return true;
        };
        if(!bool_value("enabled",candidate.enabled) || !bool_value("font_ui_initialized",candidate.initialized))return false;
        if(const auto it=doc.values.find("font_ui_mode");it!=doc.values.end()) {
            const auto mode=lower(trim(it->second.value));
            if(mode=="auto" || mode=="automatic" || mode=="optimized")candidate.mode=Mode::Automatic;
            else if(mode=="manual")candidate.mode=Mode::Manual;
            else {error="font_override.font_ui_mode must be auto or manual";return false;}
        }
        for(std::size_t i=0;i<category_count;++i) {
            auto &s=candidate.manual[i];const auto prefix=std::string(keys[i])+"_font_";
            if(!bool_value(prefix+"override",s.enabled) || !bool_value(prefix+"native_menu",s.native_menu) ||
               !bool_value(prefix+"match_family",s.match_family) || !int_value(prefix+"size",s.size) ||
               !int_value(prefix+"width",s.width) || !int_value(prefix+"weight",s.weight) ||
               !int_value(prefix+"native_size",s.native_size) || !int_value(prefix+"native_width",s.native_width) ||
               !int_value(prefix+"native_offset_x",s.native_offset_x) || !int_value(prefix+"native_offset_y",s.native_offset_y) ||
               !int_value(prefix+"shadow_offset_x",s.shadow_x) || !int_value(prefix+"shadow_offset_y",s.shadow_y))return false;
            if(const auto it=doc.values.find(prefix+"family");it!=doc.values.end())s.family=it->second.value;
            for(auto axis:{'x','y'}) {
                const auto canonical=prefix+"offset_"+axis;const auto alias=prefix+axis+"_offset";
                int &field=axis=='x'?s.offset_x:s.offset_y;
                if(doc.values.count(canonical)) {
                    if(!int_value(canonical,field))return false;
                    if(doc.values.count(alias))issues.push_back("Canonical "+canonical+" takes precedence over legacy alias "+alias);
                } else if(doc.values.count(alias)) {
                    if(!int_value(alias,field))return false;
                    issues.push_back("Legacy alias "+alias+" read as "+canonical);
                }
            }
        }
        if(!validate_config(candidate,error))return false;
        config=std::move(candidate);warnings=std::move(issues);error.clear();return true;
    }

    bool patch_config(std::string_view raw,const Config &config,std::string &output,std::string &error) {
        if(!validate_config(config,error))return false;
        Config before;std::vector<std::string> ignored;
        if(!parse_config(raw,before,error,ignored))return false;
        Document doc;if(!read_document(raw,doc,error))return false;
        auto pending=serialized_values(config);
        for(const auto &[key,entry]:doc.values) {
            auto &line=doc.lines[entry.line];
            const auto value=pending.find(key);
            if(value==pending.end()) {
                // Preserve the spelling and old value as a comment, avoiding
                // future canonical/alias ambiguity or double offset addition.
                line.text="; font_ui retired alias: "+line.text;
                continue;
            }
            const auto eq=line.text.find('=');
            std::size_t begin=0;while(begin<line.text.size() && (line.text[begin]==' ' || line.text[begin]=='\t'))++begin;
            std::size_t key_end=eq;while(key_end>begin && (line.text[key_end-1]==' ' || line.text[key_end-1]=='\t'))--key_end;
            std::size_t value_begin=eq+1;while(value_begin<line.text.size() && (line.text[value_begin]==' ' || line.text[value_begin]=='\t'))++value_begin;
            const auto comment=value_and_comment(std::string_view(line.text).substr(value_begin)).second;
            const std::string suffix(comment);
            line.text=line.text.substr(0,begin)+key+line.text.substr(key_end,value_begin-key_end)+value->second+suffix;
            pending.erase(value);
        }
        // Keep existing keys/comments in place. Insert missing settings beside
        // their category, rather than collecting every new key at section end.
        std::map<std::size_t,std::string> insertions;
        const auto section_end=doc.last_section_end.value_or(doc.lines.size());
        auto emit=[&](const std::string &key,std::size_t at) {
            const auto it=pending.find(key);
            if(it!=pending.end()) {
                insertions[at]+=key+"="+it->second+doc.newline;
                pending.erase(it);
            }
        };
        const std::array<const char *,3> global_keys{"enabled","font_ui_mode","font_ui_initialized"};
        auto global_at=doc.first_section_line?*doc.first_section_line+1:section_end;
        if(!doc.first_section_line)insertions[section_end]+="[font_override]"+doc.newline;
        for(const auto *key:global_keys) {
            if(const auto it=doc.values.find(key);it!=doc.values.end())global_at=it->second.line+1;
            else emit(key,global_at);
        }
        const std::array<const char *,15> suffixes{
            "override","match_family","family","weight","size","width",
            "offset_x","offset_y","shadow_offset_x","shadow_offset_y",
            "native_menu","native_size","native_width","native_offset_x","native_offset_y"};
        for(std::size_t category=0;category<category_count;++category) {
            const std::string prefix=std::string(keys[category])+"_font_";
            std::optional<std::size_t> first;
            for(const auto &[key,entry]:doc.values)if(key.starts_with(prefix))
                first=first?std::min(*first,entry.line):entry.line;
            if(!first)insertions[section_end]+=doc.newline+";--- "+names[category]+" ---"+doc.newline;
            auto at=first?*first+1:section_end;
            for(const auto *suffix:suffixes) {
                const auto key=prefix+suffix;
                if(const auto it=doc.values.find(key);it!=doc.values.end())at=it->second.line+1;
                else {
                    // Canonical offsets stay beside the retired legacy spelling.
                    if(std::string_view(suffix)=="offset_x" || std::string_view(suffix)=="offset_y") {
                        const auto alias=prefix+suffix[7]+"_offset";
                        if(const auto it=doc.values.find(alias);it!=doc.values.end())at=it->second.line+1;
                    }
                    emit(key,at);
                }
            }
        }
        if(!pending.empty()) {error="Unplaced font settings; INI unchanged";return false;}
        std::string candidate=doc.bom;
        for(std::size_t i=0;i<=doc.lines.size();++i) {
            if(const auto it=insertions.find(i);it!=insertions.end()) {
                if(!candidate.empty() && candidate!=doc.bom && candidate.back()!='\r' && candidate.back()!='\n')candidate+=doc.newline;
                candidate+=it->second;
            }
            if(i<doc.lines.size())candidate+=doc.lines[i].text+doc.lines[i].ending;
        }
        Config roundtrip;std::vector<std::string> warnings;
        if(candidate.size()>max_ini_bytes || !parse_config(candidate,roundtrip,error,warnings) || roundtrip!=config) {
            if(error.empty())error="Font INI patch failed exact configuration roundtrip";
            return false;
        }
        output=std::move(candidate);error.clear();return true;
    }
}
