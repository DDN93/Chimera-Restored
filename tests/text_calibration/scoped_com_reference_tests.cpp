// SPDX-License-Identifier: GPL-3.0-only
#include "scoped_com_reference.hpp"
#include <algorithm>
#include <cstdio>
#include <memory>
#include <stdexcept>
#include <type_traits>
#include <vector>
using namespace Chimera::TextCalibration;
namespace {
unsigned count=0;void require(bool pass,const char *name){++count;if(!pass)throw std::runtime_error(name);}
struct Event{int kind,id;};std::vector<Event> events;
struct Font {
 int id,refs=1;bool alive=true;unsigned adds=0,releases=0,invalid=0;
 unsigned long AddRef() noexcept {events.push_back({1,id});++adds;if(!alive)++invalid;return ++refs;}
 unsigned long Release() noexcept {events.push_back({2,id});++releases;if(!alive||refs<=0){++invalid;return 0;}if(!--refs)alive=false;return refs;}
};
struct Cache {
 std::vector<std::unique_ptr<Font>> storage;
 std::vector<Font*> owners,metrics,cells;
 Font *shared=nullptr;unsigned purges=0,callback_dead=0;
 Font *create(){auto item=std::make_unique<Font>();item->id=static_cast<int>(storage.size());auto *p=item.get();storage.push_back(std::move(item));
  if(owners.size()==64){metrics.clear();cells.clear();owners.front()->Release();owners.erase(owners.begin());}
  owners.push_back(p);return p;}
 static void before_release(Font *font,void *raw) noexcept {auto &self=*static_cast<Cache*>(raw);
  if(!font->alive)++self.callback_dead;
  if(font!=self.shared && std::find(self.owners.begin(),self.owners.end(),font)==self.owners.end()){
   self.metrics.clear();self.cells.clear();++self.purges;events.push_back({3,font->id});}
 }
 ~Cache(){for(auto *font:owners)font->Release();}
};
static_assert(!std::is_copy_constructible_v<ScopedComReference<Font>>);
static_assert(!std::is_move_constructible_v<ScopedComReference<Font>>);
static_assert(!std::is_copy_assignable_v<ScopedComReference<Font>>);
static_assert(!std::is_move_assignable_v<ScopedComReference<Font>>);
}
int main(){try{
 events.reserve(10000);
 {Cache c;Font *borrowed=c.create();for(unsigned i=0;i<64;++i)c.create();
  require(!borrowed->alive&&borrowed->refs==0,"unleased FIFO-front pointer becomes retired at65th variant");}
 {Cache c;Font *chosen=c.create();for(unsigned i=1;i<64;++i)c.create();
  {ScopedComReference<Font> lease(chosen,Cache::before_release,&c);
   require(lease.get()==chosen&&chosen->refs==2,"lease adds independent draw ownership");
   auto *new_variant=c.create();require(chosen->alive&&chosen->refs==1,"65th variant evicts cache owner but pinned chosen remains alive");
   require(c.metrics.empty()&&c.cells.empty(),"FIFO eviction initially clears old caches");
   // Measurement after eviction repopulates the retired pointer: final cleanup
   // must clear it before final Release, not merely at the earlier FIFO event.
   c.metrics.push_back(chosen);c.cells.push_back(chosen);
   require(chosen->alive,"measurement of still-pinned retired chosen is safe");
   events.clear();lease.reset(new_variant);
   require(new_variant->refs==2&&lease.get()==new_variant,"winning candidate becomes pinned");
   require(!chosen->alive&&chosen->refs==0&&chosen->invalid==0,"retired old chosen released exactly after ownership transfer");
   require(events.size()==3&&events[0].kind==1&&events[0].id==new_variant->id&&events[1].kind==3&&events[2].kind==2&&events[2].id==chosen->id,"replacement AddRef precedes retired-cache purge and old Release");
   require(c.purges==1&&c.metrics.empty()&&c.cells.empty()&&c.callback_dead==0,"repopulated retired pointer caches purged while object alive");
  }
  require(c.owners.back()->refs==1&&c.owners.back()->alive,"normal lease destruction preserves cache ownership");
  require(c.purges==1,"cache-owned candidate does not purge unrelated live caches");
 }
 {Cache c;auto *font=c.create();c.metrics.push_back(font);c.cells.push_back(font);
  {ScopedComReference<Font> lease(font,Cache::before_release,&c);const auto adds=font->adds,releases=font->releases;
   lease.reset(font);require(font->adds==adds&&font->releases==releases,"reset to same interface no ownership churn");
   lease.reset();require(!lease&&font->refs==1&&font->alive,"explicit reset releases only lease ownership");}
  require(c.purges==0&&c.metrics.size()==1&&c.cells.size()==1,"live cache-owned pointer remains cached");}
 {Cache c;Font shared;shared.id=1000;c.shared=&shared;c.metrics.push_back(&shared);c.cells.push_back(&shared);
  {ScopedComReference<Font> lease(&shared,Cache::before_release,&c);require(shared.refs==2,"shared original font may be pinned");}
  require(shared.refs==1&&shared.alive&&c.purges==0&&c.metrics.size()==1,"shared original is not treated as retired variant");}
 {Cache c;auto *font=c.create();
  {ScopedComReference<Font> lease(font,Cache::before_release,&c);for(unsigned i=0;i<64;++i)c.create();
   c.metrics.push_back(font);c.cells.push_back(font);require(font->alive,"all failed shrink candidates still retain original chosen");}
  require(!font->alive&&font->invalid==0&&c.metrics.empty()&&c.cells.empty()&&c.purges==1,"scope exit after failed shrink releases chosen and purges stale pointer entries");}
 {ScopedComReference<Font> empty;require(!empty&&empty.get()==nullptr,"empty lease safe");empty.reset();require(!empty,"empty reset safe");}
 std::printf("PASS staged COM draw lease: %u assertions; FIFO64 eviction, failed shrink, ownership transfer and retired-pointer cache purge\n",count);return 0;
}catch(const std::exception &e){std::fprintf(stderr,"FAIL %s\n",e.what());return 1;}}
