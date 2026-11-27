// SPDX-License-Identifier: GPL-3.0-only
#include "reference_layout.hpp"
#include <cmath>
#include <cstdio>
#include <limits>
#include <stdexcept>
using namespace Chimera::TextCalibration;
namespace {
unsigned assertions=0;
void require(bool condition,const char *name) {++assertions;if(!condition)throw std::runtime_error(name);}
bool near(double a,double b) {return std::abs(a-b)<1e-9;}
ReferenceLayoutInput fixture() {
 ReferenceLayoutInput in;
 in.content={0,0,240,24};in.native_bounds={12,4,180,28};
 in.native_metrics={{50,10,3,0},{2,1,48,11}};
 in.replacement_metrics={{60,8,3,0},{-1,2,57,10}};
 in.rounding_tolerance_pixels=0;return in;
}
}
int main() {
try {
 require(near(reference_ink_target(13,10),10),"configured reference prevents automatic enlargement");
 require(near(reference_ink_target(8,10),8),"native target remains upper bound");
 require(near(reference_ink_target(13,0),13),"unavailable configured sample uses native target");
 require(near(reference_ink_target(13,std::numeric_limits<double>::quiet_NaN()),13),"invalid configured reference uses native target");
 require(near(reference_ink_target(0,10),0),"configured reference cannot replace unavailable native metrics");
 auto in=fixture();auto out=reference_layout(in);
 require(out.valid&&out.layout.fit,"label fits");
 require(near(out.native_ink.left,14)&&near(out.ink.left,14),"left anchor retains native margin and bearing");
 require(near(out.layout.baseline,14),"unboxed label baseline retained");
 auto old=geometry_layout(in.content,in.replacement_metrics,in.alignment,false,{});
 require(!near(old.text.left+in.replacement_metrics.ink.left,out.ink.left),"historical widget-edge placement fails regression");
 for(auto alignment:{Alignment::left,Alignment::right,Alignment::center}) {
  in=fixture();in.alignment=alignment;out=reference_layout(in);
  require(out.valid,"native alignment computable");
  if(alignment==Alignment::left)require(near(out.ink.left,out.native_ink.left),"left visible anchor");
  if(alignment==Alignment::right)require(near(out.ink.right,out.native_ink.right),"right visible anchor");
  if(alignment==Alignment::center)require(near(out.ink.left+out.ink.right,out.native_ink.left+out.native_ink.right),"centre visible anchor");
 }
 in=fixture();in.boxed=true;out=reference_layout(in);
 require(near(out.ink.top+out.ink.bottom,in.content.top+in.content.bottom),"boxed actual ink exact vertical centre");
 const auto automatic=out;in.adjustment.mask=X;in.adjustment.dx=3;out=reference_layout(in);
 require(near(out.ink.left,automatic.ink.left+3),"manual X additive");
 require(near(out.ink.top,automatic.ink.top),"manual X keeps automatic Y");
 in.adjustment.mask=Y;in.adjustment.dy=-2;out=reference_layout(in);
 require(near(out.ink.left,automatic.ink.left),"manual Y keeps horizontal anchor");
 require(near(out.ink.top,automatic.ink.top-2),"manual Y additive");
 in.adjustment.mask=HORIZONTAL;in.adjustment.horizontal=2;out=reference_layout(in);
 require(near(out.ink.left+out.ink.right,in.content.left+in.content.right),"explicit horizontal override");
 require(near(out.ink.top,automatic.ink.top),"horizontal override keeps automatic Y");
 in.adjustment.mask=VERTICAL;in.adjustment.vertical=1;out=reference_layout(in);
 require(near(out.ink.bottom,in.content.bottom),"explicit vertical bottom");
 require(near(out.ink.left,automatic.ink.left),"vertical override keeps original X");
 in=fixture();in.content.right=40;out=reference_layout(in);
 require(out.valid&&!out.layout.fit&&out.status==ReferenceLayoutStatus::overflow,"static overflow is not hidden by scissor or ellipsis");
 in.adjustment.mask=FAMILY;in.adjustment.family="ManualFace";out=reference_layout(in);
 require(out.status==ReferenceLayoutStatus::manual_conflict,"manual family conflict explicit");
 in=fixture();in.content.top=std::numeric_limits<double>::quiet_NaN();
 require(!reference_layout(in).valid,"NaN geometry rejected");
 in=fixture();in.replacement_metrics.line.width=std::numeric_limits<double>::infinity();
 require(!reference_layout(in).valid,"infinite metrics rejected");
 in=fixture();in.native_metrics.ink={};
 require(!reference_layout(in).valid,"unavailable native ink not treated as valid zero");
 in=fixture();in.adjustment.mask=X;in.adjustment.dx=std::numeric_limits<double>::quiet_NaN();
 require(!reference_layout(in).valid,"NaN active property rejected");
 in=fixture();in.adjustment.dx=std::numeric_limits<double>::quiet_NaN();
 require(reference_layout(in).valid,"inactive property does not override geometry");
 in=fixture();in.adjustment.mask=HORIZONTAL;in.adjustment.horizontal=3;
 require(!reference_layout(in).valid,"invalid manual alignment rejected");
 in=fixture();in.physical_pixels_per_virtual=2;in.rounding_tolerance_pixels=1;
 in.content.right=71.6;out=reference_layout(in);
 require(out.layout.fit,"one physical pixel rounding tolerance");
 in.content.right=71.4;out=reference_layout(in);
 require(!out.layout.fit,"overflow beyond one physical pixel remains failure");
 ReferenceRoleHints h;h.draw_source=1;h.scope_source=1;h.widget_type=1;
 require(classify_reference_role(h)==ReferenceRole::label,"textbox label role");
 h.boxed=true;require(classify_reference_role(h)==ReferenceRole::button,"explicit boxed role");
 h.editable=true;require(classify_reference_role(h)==ReferenceRole::editable,"editable must have dedicated adapter");
 h.editable=false;h.boxed=false;h.widget_type=2;h.scope_source=2;
 require(classify_reference_role(h)==ReferenceRole::option_value,"spinner role");
 h.list_cell=true;require(classify_reference_role(h)==ReferenceRole::list_cell,"list cell role");
 h.list_cell=false;h.draw_source=3;require(classify_reference_role(h)==ReferenceRole::unknown,"modal source never inherits stale textbox");
 ReferenceRoleIdentity id;id.role=ReferenceRole::label;id.draw_source=1;id.scope_source=1;id.widget_type=1;id.local_cell={2,3,90,20};
 require(reference_role_slot(id).empty(),"unverified cell cannot produce stable identity");
 id.stable_cell_verified=true;const auto key=reference_role_slot(id);
 require(!key.empty()&&key==reference_role_slot(id),"stable role ID deterministic and text independent");
 id.draw_source=2;require(key!=reference_role_slot(id),"different verified call sources distinct");
 id.draw_source=1;id.local_cell.left=91;id.local_cell.right=160;
 require(key!=reference_role_slot(id),"different cell geometry distinct");
 require(legacy_single_role_profile_eligible(1,true,true),"one verified legacy role migrates");
 require(!legacy_single_role_profile_eligible(2,true,true),"ambiguous multi-role legacy profile quarantined");
 require(!legacy_single_role_profile_eligible(1,false,true),"legacy widget metadata mismatch rejected");
 require(!legacy_single_role_profile_eligible(1,true,false),"legacy unstable slot rejected");
 // Reconstruct the measured KR43 global ink with explicit local metrics. The
 // native origin has four virtual pixels of Y padding inside the live label.
 // Font size/origin/baseline must not change just to pass a text-origin box.
 ReferenceLayoutInput kr;
 kr.content=kr.native_bounds={67,77,354,95};
 kr.native_metrics={{54,15,3,0},{0,0,54,18}};
 kr.replacement_metrics={{61.875,22.5,5.625,0},{0,5.625,61.875,24.375}};
 kr.alignment=Alignment::left;kr.physical_pixels_per_virtual=1.6;
 kr.dispatch_clip={0,0,640,480};kr.dispatch_clip_verified=true;
 kr.label_component={54,73,354,95};
 const auto old_kr=reference_layout(kr);
 require(old_kr.valid&&!old_kr.layout.fit,"KR text-origin-only fit reproduces measured rejection");
 kr.exact_leaf_label_proof=true;auto fixed_kr=reference_layout(kr);
 require(fixed_kr.valid&&fixed_kr.layout.fit&&fixed_kr.fit_envelope.vertical_extended,"verified KR component resolves false rejection");
 require(near(fixed_kr.native_baseline,92)&&near(fixed_kr.layout.baseline,92),"KR native and candidate baseline unchanged");
 require(near(fixed_kr.ink.left,old_kr.ink.left)&&near(fixed_kr.ink.top,old_kr.ink.top)&&near(fixed_kr.ink.bottom,old_kr.ink.bottom),"KR candidate position/ink not moved by fit-only adapter");
 require(near(fixed_kr.ink.top,75.125)&&near(fixed_kr.ink.bottom,93.875),"KR measured candidate ink reconstructed");
 require(near(fixed_kr.fit_envelope.bounds.left,67)&&near(fixed_kr.fit_envelope.bounds.right,354),"KR horizontal padding and limits unchanged");
 kr.adjustment.mask=X;kr.adjustment.dx=1;auto manual_kr=reference_layout(kr);
 require(manual_kr.layout.fit&&near(manual_kr.ink.left,fixed_kr.ink.left+1)&&near(manual_kr.layout.baseline,92),"manual X preserves native Y with component fit");
 kr.adjustment.mask=Y;kr.adjustment.dy=-4;manual_kr=reference_layout(kr);
 require(!manual_kr.layout.fit&&manual_kr.status==ReferenceLayoutStatus::manual_conflict,"manual Y outside actual component stays conflict");
 kr.adjustment={};kr.dispatch_clip.top=77;auto clipped_kr=reference_layout(kr);
 require(!clipped_kr.layout.fit,"actual dispatcher clip never relaxed by component proof");
 kr.dispatch_clip.top=0;kr.boxed=true;auto boxed_kr=reference_layout(kr);
 require(!boxed_kr.fit_envelope.vertical_extended&&!boxed_kr.fit_envelope.label_component_verified,"boxed controls never acquire leaf-label vertical adapter");
 std::printf("PASS reference layout: %u assertions; native bounds/bearings, category baselines, masks, no clipping PASS, semantic identity\n",assertions);
 return 0;
} catch(const std::exception &e) {std::fprintf(stderr,"FAIL reference layout: %s\n",e.what());return 1;}
}
