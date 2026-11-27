// SPDX-License-Identifier: GPL-3.0-only
#include "reference_fit_envelope.hpp"
#include <cstdio>
#include <limits>
#include <stdexcept>
using namespace Chimera::TextCalibration;
namespace { unsigned count=0;
void require(bool test,const char *name){++count;if(!test)throw std::runtime_error(name);}
bool near(double a,double b){return std::abs(a-b)<1e-8;}
}
int main(){try{
 const Rect en_content{399.6666666667,375,799,397}, en_native{399,375,799,397};
 const InkMetrics en_metrics{{84,12,2,0},{-1,4,83,17}};
 const Rect en_ink{398,382.6666666667,457.3333333333,392.6666666667};
 const Rect clip{390,370,810,410};
 auto e=reference_fit_envelope(en_content,en_native,en_metrics,Alignment::left,clip,true);
 require(e.valid&&e.left_extended,"verified clip permits native left envelope");
 require(near(e.bounds.left,398)&&near(e.bounds.right,en_content.right),"EN measured bearing plus truncation, right unchanged");
 require(near(e.coordinate_loss,2.0/3)&&near(e.native_left_bearing,-1),"coordinate and bearing diagnostics separate");
 require(reference_envelope_contains(e,en_ink,1.5),"EN measured candidate fits");
 require(near(en_content.top,375)&&near(en_content.bottom,397),"actual Y centring content remains unchanged");
 auto missing=reference_fit_envelope(en_content,en_native,en_metrics,Alignment::left,clip,false);
 require(!missing.left_extended&&!reference_envelope_contains(missing,en_ink,1.5),"unverified clip cannot justify measured overhang");
 e=reference_fit_envelope(en_content,en_native,en_metrics,Alignment::left,{399,370,810,410},true);
 require(!reference_envelope_contains(e,en_ink,1.5),"actual hard clip forbids native bearing crop");
 const Rect es_content{442.8888888889,247,698.8888888889,280}, es_native{442,247,698,280};
 const InkMetrics es_metrics{{119,12,2,0},{0,2,119,15}};
 e=reference_fit_envelope(es_content,es_native,es_metrics,Alignment::left,{440,240,700,290},true);
 require(near(e.bounds.left,442)&&near(e.bounds.right,es_content.right),"ES two-physical-pixel truncation admitted without widening right");
 require(reference_envelope_contains(e,{442,257.944444,555.333333,269.055556},2.25),"ES measured candidate fits");
 e=reference_fit_envelope(en_content,en_native,en_metrics,Alignment::left,clip,true);
 require(!reference_envelope_contains(e,{398,380,800,390},1.5),"wide hard clip does not donate sibling space");
 require(reference_envelope_contains(e,{398,380,799.5,390},1.5),"one physical pixel soft rounding allowed inside hard clip");
 require(!reference_envelope_contains(e,{398,380,799.7,390},1.5),"beyond one physical pixel right overflow rejected");
 e=reference_fit_envelope(en_content,{398,375,799,397},en_metrics,Alignment::left,clip,true);
 require(!e.left_extended,"more than one virtual coordinate loss rejected");
 e=reference_fit_envelope(en_content,en_native,en_metrics,Alignment::right,clip,true);
 require(!e.left_extended,"right-aligned roles receive no left allowance");
 e=reference_fit_envelope(en_content,en_native,en_metrics,Alignment::center,clip,true);
 require(!e.left_extended,"centred roles receive no left allowance");
 auto huge=en_metrics;huge.ink.left=-1025;
 e=reference_fit_envelope(en_content,en_native,huge,Alignment::left,clip,true);
 require(!e.left_extended,"malformed native bearing cannot broaden envelope");
 e=reference_fit_envelope(en_content,en_native,en_metrics,Alignment::left,{},true);
 require(!e.valid,"verified invalid clip is rejected");
 e=reference_fit_envelope(en_content,en_native,en_metrics,Alignment::left,{0,0,10,10},true);
 require(!e.valid,"disjoint verified clip is rejected");
 e=reference_fit_envelope(en_content,en_native,en_metrics,Alignment::left,{390,370,799,410},true);
 require(!reference_envelope_contains(e,{398,380,799.2,390},1.5),"rounding never certifies ink beyond actual hard clip");
 require(!reference_envelope_contains(e,en_ink,std::numeric_limits<double>::quiet_NaN()),"invalid scale rejected");
 require(!reference_envelope_contains(e,en_ink,1.5,1.01),"rounding allowance cannot exceed one physical pixel");
 const Rect actual_dispatch{106.6666666667,0,746.6666666667,480};
 const Rect server_type_content{536.6666666667,120,623,137};
 const Rect server_type_native{536,120,623,137};
 const InkMetrics server_type_metrics{{22,12,2,0},{0,4,22,14}};
 const Rect server_type_candidate{536,124.6666666667,554,132.6666666667};
 e=reference_fit_envelope(server_type_content,server_type_native,server_type_metrics,Alignment::left,actual_dispatch,true);
 require(e.valid&&near(e.bounds.left,536)&&near(e.bounds.right,623),"V4 actual server-type envelope preserves right edge");
 require(reference_envelope_contains(e,server_type_candidate,1.5),"V4 actual server-type fallback resolved without moving ink");
 const Rect server_name_content{156.6666666667,137,403,154};
 const Rect server_name_native{156,137,403,154};
 const InkMetrics server_name_metrics{{214,12,2,0},{0,4,214,15}};
 const Rect server_name_candidate{156,141,330.6666666667,151};
 e=reference_fit_envelope(server_name_content,server_name_native,server_name_metrics,Alignment::left,actual_dispatch,true);
 require(e.valid&&near(e.bounds.left,156)&&near(e.bounds.right,403),"V4 actual CE3 name envelope preserves neighbouring column");
 require(reference_envelope_contains(e,server_name_candidate,1.5),"V4 actual CE3 fallback resolved without moving ink");

 // Real V7 observations: nine Korean labels at each of three actual engine
 // viewports. These ink records were rejected; they were NOT drawn as shown.
 struct KrFixture{Rect source,widget,clip,ink;double scale;};
 const KrFixture kr_cases[]={
  {{67,77,354,95},{54,73,354,95},{0,0,640,480},{67,75.125,128.875,93.875},1.6000000000000001},
  {{67,103,354,121},{54,99,354,121},{0,0,640,480},{67,101.125,175.75,119.875},1.6000000000000001},
  {{67,129,354,147},{54,125,354,147},{0,0,640,480},{68,127.125,176.75,145.875},1.6000000000000001},
  {{67,155,354,173},{54,151,354,173},{0,0,640,480},{68,153.125,108.625,171.875},1.6000000000000001},
  {{67,181,354,199},{54,177,354,199},{0,0,640,480},{68,179.125,129.875,197.875},1.6000000000000001},
  {{67,207,354,225},{54,203,354,225},{0,0,640,480},{69,205.125,109,223.875},1.6000000000000001},
  {{67,233,354,251},{54,229,354,251},{0,0,640,480},{68,231.125,108.625,249.875},1.6000000000000001},
  {{67,259,354,277},{54,255,354,277},{0,0,640,480},{67,257.125,155.75,275.875},1.6000000000000001},
  {{67,285,354,303},{54,281,354,303},{0,0,640,480},{67,283.125,108.875,301.875},1.6000000000000001},
  {{173,77,460,95},{160.66666666666669,73,460.66666666666669,95},{106.66666666666669,0,746.66666666666674,480},{173,74.666666666666657,235,94},1.5},
  {{173,103,460,121},{160.66666666666669,99,460.66666666666669,121},{106.66666666666669,0,746.66666666666674,480},{173,100.66666666666666,283,120},1.5},
  {{173,129,460,147},{160.66666666666669,125,460.66666666666669,147},{106.66666666666669,0,746.66666666666674,480},{174,126.66666666666666,283.33333333333331,146},1.5},
  {{173,155,460,173},{160.66666666666669,151,460.66666666666669,173},{106.66666666666669,0,746.66666666666674,480},{174,152.66666666666669,214.66666666666669,172},1.5},
  {{173,181,460,199},{160.66666666666669,177,460.66666666666669,199},{106.66666666666669,0,746.66666666666674,480},{174,178.66666666666669,236,198},1.5},
  {{173,207,460,225},{160.66666666666669,203,460.66666666666669,225},{106.66666666666669,0,746.66666666666674,480},{175,204.66666666666669,215,224},1.5},
  {{173,233,460,251},{160.66666666666669,229,460.66666666666669,251},{106.66666666666669,0,746.66666666666674,480},{174,230.66666666666669,214.66666666666669,250},1.5},
  {{173,259,460,277},{160.66666666666669,255,460.66666666666669,277},{106.66666666666669,0,746.66666666666674,480},{173,256.66666666666669,263,276},1.5},
  {{173,285,460,303},{160.66666666666669,281,460.66666666666669,303},{106.66666666666669,0,746.66666666666674,480},{173,282.66666666666663,215,302},1.5},
  {{315,77,602,95},{302.88888888888891,73,602.88888888888891,95},{248.88888888888891,0,888.88888888888891,480},{315,75.1111111111111,377.22222222222223,93.777777777777771},2.25},
  {{315,103,602,121},{302.88888888888891,99,602.88888888888891,121},{248.88888888888891,0,888.88888888888891,480},{315,101.1111111111111,424.77777777777777,119.77777777777777},2.25},
  {{315,129,602,147},{302.88888888888891,125,602.88888888888891,147},{248.88888888888891,0,888.88888888888891,480},{316,127.1111111111111,425.33333333333337,145.77777777777777},2.25},
  {{315,155,602,173},{302.88888888888891,151,602.88888888888891,173},{248.88888888888891,0,888.88888888888891,480},{316,153.11111111111111,357.33333333333331,171.77777777777777},2.25},
  {{315,181,602,199},{302.88888888888891,177,602.88888888888891,199},{248.88888888888891,0,888.88888888888891,480},{316,179.11111111111111,378.22222222222223,197.77777777777777},2.25},
  {{315,207,602,225},{302.88888888888891,203,602.88888888888891,225},{248.88888888888891,0,888.88888888888891,480},{317,205.11111111111111,357.44444444444446,223.77777777777777},2.25},
  {{315,233,602,251},{302.88888888888891,229,602.88888888888891,251},{248.88888888888891,0,888.88888888888891,480},{316,231.11111111111111,356.88888888888886,249.77777777777777},2.25},
  {{315,259,602,277},{302.88888888888891,255,602.88888888888891,277},{248.88888888888891,0,888.88888888888891,480},{315,257.11111111111109,404.77777777777777,275.77777777777777},2.25},
  {{315,285,602,303},{302.88888888888891,281,602.88888888888891,303},{248.88888888888891,0,888.88888888888891,480},{315,283.11111111111109,357.22222222222223,301.77777777777777},2.25}
 };
 ReferenceLeafLabelProof label_proof;
 label_proof.exact_instance=label_proof.active_hierarchy=label_proof.current_generation=true;
 label_proof.matching_definition=label_proof.leaf=label_proof.static_parent=true;
 label_proof.draw_source=label_proof.scope_source=1;label_proof.widget_type=1;
 require(verified_leaf_label(label_proof),"verified plain leaf label eligible under static direct parent");
 require(!verified_leaf_label({}),"default leaf/generation proof is fail-closed");
 const InkMetrics kr_native{{55,15,7,0},{0,0,54,18}};
 for(const auto &f:kr_cases){
  auto old=reference_fit_envelope(f.source,f.source,kr_native,Alignment::left,f.clip,true);
  require(old.valid&&!reference_envelope_contains(old,f.ink,f.scale),"actual V7 label candidate fails origin-rectangle vertical fit");
  auto fixed=reference_fit_envelope(f.source,f.source,kr_native,Alignment::left,f.clip,true,f.widget,verified_leaf_label(label_proof));
  require(fixed.valid&&fixed.label_component_verified&&fixed.vertical_extended,"actual containing leaf component verified and vertically admitted");
  require(reference_envelope_contains(fixed,f.ink,f.scale),"all27actual rejected candidates fit real component without movement or resizing");
  require(near(fixed.bounds.left,f.source.left)&&near(fixed.bounds.right,f.source.right),"KR source horizontal limits never extend to widget edges");
  require(near(fixed.bounds.top,f.widget.top)&&near(fixed.bounds.bottom,f.widget.bottom),"vertical envelope uses exact component extent only");
  require(near(f.source.top+kr_native.line.ascent,f.source.top+15),"native origin and baseline remain source-derived");
 }
 const auto &k=kr_cases[0];
 e=reference_fit_envelope(k.source,k.source,kr_native,Alignment::left,k.clip,true,k.widget);
 require(!e.vertical_extended&&!e.label_component_verified,"omitted leaf proof keeps original fit contract");
 e=reference_fit_envelope(k.source,k.source,kr_native,Alignment::left,k.clip,false,k.widget,true);
 require(!e.vertical_extended&&!e.label_component_verified,"unverified dispatch clip cannot enable vertical component");
 e=reference_fit_envelope(k.source,k.source,kr_native,Alignment::left,{},true,k.widget,true);
 require(!e.valid&&!e.label_component_verified,"invalid hardclip prevents verification");
 Rect narrow=k.clip;narrow.top=77;
 e=reference_fit_envelope(k.source,k.source,kr_native,Alignment::left,narrow,true,k.widget,true);
 require(e.valid&&!reference_envelope_contains(e,k.ink,k.scale),"narrow actual hardclip still forbids the candidate");
 Rect wide=k.widget;wide.left-=50;wide.right+=50;
 e=reference_fit_envelope(k.source,k.source,kr_native,Alignment::left,k.clip,true,wide,true);
 require(near(e.bounds.left,k.source.left)&&near(e.bounds.right,k.source.right),"wide component donates no horizontal sibling space");
 require(!reference_envelope_contains(e,{k.source.left,75,k.source.right+2,90},k.scale),"right overflow still rejected despite wide component");
 require(!reference_envelope_contains(e,{k.source.left-2,75,100,90},k.scale),"left overflow without native bearing still rejected");
 require(!reference_envelope_contains(e,{k.source.left,70,100,90},k.scale),"top overflow outside actual component still rejected");
 require(!reference_envelope_contains(e,{k.source.left,75,100,98},k.scale),"bottom overflow outside actual component still rejected");
 auto reject_component=[&](Rect component){
  const auto result=reference_fit_envelope(k.source,k.source,kr_native,Alignment::left,k.clip,true,component,true);
  return !result.vertical_extended&&!result.label_component_verified&&near(result.bounds.top,k.source.top)&&near(result.bounds.bottom,k.source.bottom);
 };
 Rect bad_component=k.widget;bad_component.left=k.source.left+.1;
 require(reject_component(bad_component),"source outside component left rejected without expansion");
 bad_component=k.widget;bad_component.right=k.source.right-.1;
 require(reject_component(bad_component),"source outside component right rejected without expansion");
 bad_component=k.widget;bad_component.top=k.source.top+.1;
 require(reject_component(bad_component),"source outside component top rejected without expansion");
 bad_component=k.widget;bad_component.bottom=k.source.bottom-.1;
 require(reject_component(bad_component),"source outside component bottom rejected without expansion");
 require(reject_component({54,100,354,95}),"inverted component rejected without expansion");
 bad_component=k.widget;bad_component.top=std::numeric_limits<double>::quiet_NaN();
 require(reject_component(bad_component),"NaN component rejected without expansion");
 Rect native_y_out=k.source;native_y_out.top=k.widget.top-1;
 e=reference_fit_envelope(k.source,native_y_out,kr_native,Alignment::left,k.clip,true,k.widget,true);
 require(e.valid&&!e.label_component_verified&&!e.vertical_extended&&near(e.bounds.top,k.source.top),"native origin above component rejected even when intersected content is inside");
 native_y_out=k.source;native_y_out.bottom=k.widget.bottom+1;
 e=reference_fit_envelope(k.source,native_y_out,kr_native,Alignment::left,k.clip,true,k.widget,true);
 require(e.valid&&!e.label_component_verified&&!e.vertical_extended&&near(e.bounds.bottom,k.source.bottom),"native origin bottom outside component rejected even when content is inside");
 Rect bad_source=k.source;bad_source.top=std::numeric_limits<double>::quiet_NaN();
 require(!reference_fit_envelope(bad_source,k.source,kr_native,Alignment::left,k.clip,true,k.widget,true).valid,"NaN source invalid");
 require(!reference_fit_envelope({67,96,354,95},k.source,kr_native,Alignment::left,k.clip,true,k.widget,true).valid,"inverted source invalid");
 e=reference_fit_envelope(k.source,k.source,kr_native,Alignment::left,k.clip,true,k.source,true);
 require(e.valid&&e.label_component_verified&&!e.vertical_extended,"verified component recorded even when no extension is needed");
 e=reference_fit_envelope(k.source,k.source,kr_native,Alignment::left,{0,0,10,10},true,k.widget,true);
 require(!e.valid&&!e.label_component_verified,"disjoint hardclip does not certify component result");
 // Same original-content containment permits the PREVIOUS native-left bearing
 // allowance, even though that allowance can extend left of the widget.
 e=reference_fit_envelope(en_content,en_native,en_metrics,Alignment::left,clip,true,{399.6666666667,371,799,397},true);
 require(e.valid&&e.label_component_verified&&e.left_extended&&e.vertical_extended,"native left and verified component vertical allowances compose");
 require(near(e.bounds.left,398)&&near(e.bounds.right,799)&&near(e.bounds.top,371),"composed envelope does not clamp native bearing or donate right space");
 auto eligibility_reject=[&](ReferenceLeafLabelProof p){
  const auto result=reference_fit_envelope(k.source,k.source,kr_native,Alignment::left,k.clip,true,k.widget,verified_leaf_label(p));
  return !verified_leaf_label(p)&&!result.label_component_verified&&!result.vertical_extended;
 };
 auto p=label_proof;p.current_generation=false;require(eligibility_reject(p),"generation proof is mandatory");
 p=label_proof;p.exact_instance=false;require(eligibility_reject(p),"exact live instance mandatory");
 p=label_proof;p.active_hierarchy=false;require(eligibility_reject(p),"active hierarchy mandatory");
 p=label_proof;p.matching_definition=false;require(eligibility_reject(p),"matching live definition mandatory");
 p=label_proof;p.leaf=false;require(eligibility_reject(p),"nonleaf excluded");
 p=label_proof;p.static_parent=false;require(eligibility_reject(p),"unverified dynamic direct parent excluded");
 p=label_proof;p.has_background=true;require(eligibility_reject(p),"background/button excluded");
 p=label_proof;p.clickable=true;require(eligibility_reject(p),"transparent clickable button excluded");
 p=label_proof;p.has_events=true;require(eligibility_reject(p),"event-bearing label excluded");
 p=label_proof;p.has_game_inputs=true;require(eligibility_reject(p),"dynamic input-bearing label excluded");
 p=label_proof;p.has_conditional=true;require(eligibility_reject(p),"conditional widget excluded");
 p=label_proof;p.editable=true;require(eligibility_reject(p),"editable excluded");
 p=label_proof;p.multiline=true;require(eligibility_reject(p),"multiline excluded");
 p=label_proof;p.draw_source=2;require(eligibility_reject(p),"wrong draw source excluded");
 p=label_proof;p.scope_source=2;require(eligibility_reject(p),"spinner scope excluded");
 p=label_proof;p.widget_type=2;require(eligibility_reject(p),"spinner widget type excluded");
 require(verified_leaf_label(label_proof),"static direct parent may live under an ancestor list; no global type3 rejection");

 std::printf("PASS reference fit envelope: %u assertions; EN/ES/KR fixtures, native left bearing, verified leaf vertical component and hard clip\n",count);return 0;
}catch(const std::exception &error){std::fprintf(stderr,"FAIL %s\n",error.what());return 1;}}
