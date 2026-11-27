// SPDX-License-Identifier: GPL-3.0-only
// Uses the ACTUAL canonical role-slot generator, rather than a simplified fixture.
#include "reference_layout.hpp"
#include <cstdio>
#include <stdexcept>
using namespace Chimera::TextCalibration;
int main() {
 try {
  ReferenceRoleIdentity id{ReferenceRole::label,1,1,1,{13,4,300,22},true};
  const auto slot=reference_role_slot(id);
  if(slot.empty())throw std::runtime_error("Real canonical role slot missing");
  ProfileStore store;Adjustment a;
  a.role=slot;a.native_scale=true;a.language="it";a.menu="ui\\shell\\settings";a.widget="ui\\shell\\settings@0>label@0";
  a.mask=X|SIZE;a.dx=2;a.size_scale=1.125;a.manual=true;
  store.profiles["0123456789abcdef"]=a;
  std::string error;const auto serialized=serialize_profiles(store,error);
  if(!error.empty())throw std::runtime_error("Actual canonical role rejected by serializer: "+error);
  if(serialized.find("version=3\n")==std::string::npos)throw std::runtime_error("Role file not version3");
  ProfileStore loaded;
  if(!parse_profiles(serialized,loaded,error))throw std::runtime_error("Actual canonical role rejected by parser: "+error);
  const auto &b=loaded.profiles.at("0123456789abcdef");
  if(b.role!=slot || !b.native_scale || b.mask!=(X|SIZE) || b.dx!=2 || b.size_scale!=1.125)
   throw std::runtime_error("Role or independent properties lost in real-slot roundtrip");
  std::printf("PASS actual canonical role/profile roundtrip: version3, exact slot, native_scale and masks\n");return 0;
 } catch(const std::exception &e){std::fprintf(stderr,"FAIL actual role/profile roundtrip: %s\n",e.what());return 1;}
}
