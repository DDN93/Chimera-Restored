// SPDX-License-Identifier: GPL-3.0-only
#include "server_cell_fit.hpp"
#include <cstdio>
#include <stdexcept>
using namespace Chimera::TextCalibration;
namespace {unsigned count=0;
void require(bool test,const char *name){++count;if(!test)throw std::runtime_error(name);}
constexpr std::string_view root="ui\\shell\\main_menu\\multiplayer_type_select\\join_game\\";
ServerCellRoleProof proof(){return {
 "ui\\shell\\main_menu\\multiplayer_type_select\\join_game\\server_item_server_name",
 "ui\\shell\\main_menu\\multiplayer_type_select\\join_game\\join_game_screen",
 "ui\\shell\\main_menu\\multiplayer_type_select\\join_game\\join_game_screen@0>ui\\shell\\main_menu\\multiplayer_type_select\\join_game\\join_game_items_list@0>ui\\shell\\main_menu\\multiplayer_type_select\\join_game\\server_item_15@0>ui\\shell\\main_menu\\multiplayer_type_select\\join_game\\server_item_server_name@0",
 true,true,false,1,1,1,Alignment::left};}
}
int main(){try{
 auto p=proof();require(verified_dynamic_server_cell(p)==DynamicServerCell::server_name,"exact active four-node server-name role");
 const std::array names{"server_item_server_name","server_item_map","server_item_type","server_item_players","server_item_ping"};
 const std::array kinds{DynamicServerCell::server_name,DynamicServerCell::map,DynamicServerCell::type,DynamicServerCell::players,DynamicServerCell::ping};
 for(unsigned i=0;i<names.size();++i){
  std::string path=std::string(root)+names[i];
  std::string chain=std::string(root)+"join_game_screen@0>"+std::string(root)+"join_game_items_list@0>"+std::string(root)+"server_item_1@0>"+path+"@0";
  p=proof();p.widget_path=path;p.ancestry=chain;
  require(verified_dynamic_server_cell(p)==kinds[i],"all five exact dynamic fields recognized");
  require(server_cell_ellipsis_allowed(kinds[i])==(i<2),"ellipsis limited to server name/map");
 }
 p=proof();auto fits=[](std::u16string_view s){return s.size()<=12;};
 auto r=fit_dynamic_server_cell(p,u"CE3 Reclaimers",fits);
 require(r.valid&&r.truncated&&r.displayed==u"CE3 Recla..."&&r.measurements<=12,"measured long server name fits checked prefix");
 std::string map_path=std::string(root)+"server_item_map";
 std::string map_chain=std::string(root)+"join_game_screen@0>"+std::string(root)+"join_game_items_list@0>"+std::string(root)+"server_item_2@0>"+map_path+"@0";
 p.widget_path=map_path;p.ancestry=map_chain;
 r=fit_dynamic_server_cell(p,u"contamination_publicbeta",fits);
 require(r.valid&&r.truncated&&r.kind==DynamicServerCell::map&&fits(r.displayed),"actual overflowing map field explicit ellipsis");
 p=proof();r=fit_dynamic_server_cell(p,u"CE3",fits);
 require(r.valid&&!r.truncated&&r.measurements==1&&r.displayed==u"CE3","complete fitting cell unchanged");
 p.active_instance_hierarchy_verified=false;
 require(verified_dynamic_server_cell(p)==DynamicServerCell::none,"path alone cannot prove live hierarchy");
 p=proof();p.original_cell_verified=false;
 require(verified_dynamic_server_cell(p)==DynamicServerCell::none,"actual cell geometry proof required");
 p=proof();p.editable=true;require(verified_dynamic_server_cell(p)==DynamicServerCell::none,"editable excluded");
 p=proof();p.alignment=Alignment::right;require(verified_dynamic_server_cell(p)==DynamicServerCell::none,"unknown alignment excluded");
 p=proof();p.menu="ui\\shell\\main_menu";require(verified_dynamic_server_cell(p)==DynamicServerCell::none,"inactive screen excluded");
 p=proof();p.draw_source=3;require(verified_dynamic_server_cell(p)==DynamicServerCell::none,"wrong draw adapter excluded");
 p=proof();p.widget_path="ui\\shell\\main_menu\\multiplayer_type_select\\join_game\\sort_header_server_name";
 require(verified_dynamic_server_cell(p)==DynamicServerCell::none,"static sort header never truncated");
 for(auto bad:{"server_item_0","server_item_16","server_item_01","server_item_1\\forged"}){
  p=proof();std::string bad_chain=std::string(root)+"join_game_screen@0>"+std::string(root)+"join_game_items_list@0>"+std::string(root)+bad+"@0>"+std::string(p.widget_path)+"@0";p.ancestry=bad_chain;
  require(verified_dynamic_server_cell(p)==DynamicServerCell::none,"forged row path rejected");
 }
 p=proof();std::string extra=std::string(p.ancestry)+">extra@0";p.ancestry=extra;
 require(verified_dynamic_server_cell(p)==DynamicServerCell::none,"extra nested node excluded");
 p=proof();std::string forged=std::string(p.ancestry);forged.replace(forged.find("join_game_items_list"),19,"different_listxxxxx");p.ancestry=forged;
 require(verified_dynamic_server_cell(p)==DynamicServerCell::none,"list ancestry must be exact");
 p=proof();std::string ordinal=std::string(p.ancestry);ordinal.replace(ordinal.size()-1,1,"9999");p.ancestry=ordinal;
 require(verified_dynamic_server_cell(p)==DynamicServerCell::none,"unbounded forged ordinal rejected");
 for(auto literal:{u"xLAx | Small Maps",u"A| p",u"A||p",u"A|x",u"A|"})require(plain_dynamic_cell_text(literal),"legacy literal pipes retained verbatim");
 for(auto control:{u"A|np",u"A|rp",u"A|lp",u"A|cp",u"A|tp",u"||n"})require(!plain_dynamic_cell_text(control),"known legacy controls need run adapter");
 p=proof();r=fit_dynamic_server_cell(p,u"xLAx | Small Maps",fits);
 require(r.valid&&r.truncated&&fits(r.displayed),"actual literal-pipe server name can fit");
 r=fit_dynamic_server_cell(p,u"Name|ncontrol",fits);require(!r.valid&&r.measurements==0,"run controls not guessed by dynamic fitter");
 r=fit_dynamic_server_cell(p,std::u16string(1,0xd800),fits);require(!r.valid&&r.measurements==0,"surrogate not split");
 r=fit_dynamic_server_cell(p,std::u16string(1025,u'A'),fits);require(!r.valid&&r.measurements==0,"string size bounded");
 r=fit_dynamic_server_cell(p,std::u16string(1024,u'A'),fits);require(r.valid&&r.truncated&&r.measurements<=12&&fits(r.displayed),"maximal text search bounded");
 r=fit_dynamic_server_cell(p,u"Long server name",[](std::u16string_view){return false;});require(!r.valid&&r.status==ServerCellFitStatus::no_fitting_ellipsis,"missing dots/tiny cell rejected");
 r=fit_dynamic_server_cell(p,u"Long server name",fits,1);require(!r.valid&&r.measurements==1&&r.status==ServerCellFitStatus::budget_exhausted,"small search budget explicit");
 r=fit_dynamic_server_cell(p,u"Long server name",fits,2);require(r.valid&&r.truncated&&r.displayed==u"...","only independently fitting suffix survives small budget");
 r=fit_dynamic_server_cell(p,u"Long server name",[](std::u16string_view s){return s==u"..."||s.size()==7;});require(r.valid&&r.truncated&&(r.displayed==u"..."||r.displayed.size()==7),"nonmonotone metrics still return checked fit");
 std::printf("PASS staged dynamic server cells: %u assertions; exact active ancestry, name/map ellipsis, five field metadata, literal pipe compatibility\n",count);return 0;
}catch(const std::exception &error){std::fprintf(stderr,"FAIL %s\n",error.what());return 1;}}
