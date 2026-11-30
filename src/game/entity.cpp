// SPDX-License-Identifier: GPL-3.0-or-later
#include "game/entity.h"
#include <algorithm>
#include <cmath>
#include <limits>
namespace retrogiva::game {
namespace {
bool validKind(EntityKind k){
    switch(k){
    case EntityKind::generic:case EntityKind::player:case EntityKind::enemy:
    case EntityKind::door:case EntityKind::elevator:case EntityKind::keycardReader:
    case EntityKind::pickup:case EntityKind::trigger:return true;
    }
    return false;
}
bool validName(std::string_view s){
    if(s.size()>128)return false;
    // Exact case-sensitive ASCII identifiers, same safe subset for authored
    // and programmatically named entities. Empty is anonymous.
    for(unsigned char c:s)if(!((c>='a'&&c<='z')||(c>='A'&&c<='Z')||
        (c>='0'&&c<='9')||c=='_'||c=='-'||c=='.'))return false;
    return true;
}
}
bool validTransform(const EntityTransform& t){
    for(float x:t.position)if(!std::isfinite(x)||std::abs(x)>1e6f)return false;
    for(float x:t.scale)if(!std::isfinite(x)||std::abs(x)<1e-6f||std::abs(x)>1e4f)return false;
    double n=0;
    for(float x:t.rotation){if(!std::isfinite(x))return false;n+=double(x)*x;}
    return std::abs(n-1)<=.002;
}
Registry::Registry(size_t capacity):capacity_(std::min(capacity,maxEntities)){}
const Entity* Registry::get(EntityId id)const{
    if(!id||id.slot>slots_.size())return nullptr;
    const auto& s=slots_[id.slot-1];
    return s.generation==id.generation&&s.entity?&*s.entity:nullptr;
}
Entity* Registry::mutableEntity(EntityId id){
    if(!get(id))return nullptr;
    return &*slots_[id.slot-1].entity;
}
EntityId Registry::find(std::string_view name)const{
    if(name.empty())return {};
    auto i=names_.find(name);
    return i==names_.end()?EntityId{}:i->second;
}
bool Registry::create(const EntitySpec& spec,EntityId& out,std::string& error){
    out={};error.clear();
    auto fail=[&](const char* s){error=s;return false;};
    if(!validKind(spec.kind)||!validName(spec.name)||!validTransform(spec.transform))
        return fail("Invalid entity specification");
    if(!spec.name.empty()&&find(spec.name))return fail("Duplicate entity name");
    if(free_.empty()&&slots_.size()>=capacity_)return fail("Entity capacity exhausted");
    // Copy before growing slots: callers may pass a spec borrowed from get().
    Entity next{{},spec};
    uint32_t index=free_.empty()?uint32_t(slots_.size()+1):free_.back();
    if(free_.empty())slots_.emplace_back();else free_.pop_back();
    auto& slot=slots_[index-1];
    next.id={index,slot.generation};
    slot.entity.emplace(std::move(next));
    if(!slot.entity->spec.name.empty())names_.emplace(slot.entity->spec.name,slot.entity->id);
    ++count_;out=slot.entity->id;return true;
}
bool Registry::destroy(EntityId id){
    auto* e=mutableEntity(id);
    if(!e)return false;
    if(!e->spec.name.empty())names_.erase(e->spec.name);
    auto& slot=slots_[id.slot-1];slot.entity.reset();--count_;
    // Never wrap a generation; retire the slot at the maximum value.
    if(slot.generation!=std::numeric_limits<uint64_t>::max()){
        ++slot.generation;free_.push_back(id.slot);
    }
    return true;
}
void Registry::clear(){
    // Rebuild free list in reverse slot order so fresh allocations begin at 1.
    // Already empty slots keep their generation; live slots advance once.
    names_.clear();free_.clear();count_=0;
    for(size_t i=slots_.size();i>0;--i){
        auto& s=slots_[i-1];
        bool retired=s.generation==std::numeric_limits<uint64_t>::max();
        if(s.entity){
            s.entity.reset();
            if(!retired)++s.generation;
        }
        if(s.generation!=std::numeric_limits<uint64_t>::max())free_.push_back(uint32_t(i));
    }
}
bool Registry::setEnabled(EntityId id,bool enabled){
    auto* e=mutableEntity(id);if(!e)return false;
    e->spec.enabled=enabled;return true;
}
bool Registry::setTransform(EntityId id,const EntityTransform& t){
    auto* e=mutableEntity(id);if(!e||!validTransform(t))return false;
    e->spec.transform=t;return true;
}
std::vector<EntityId> Registry::snapshot(bool enabledOnly)const{
    std::vector<EntityId> result;result.reserve(count_);
    for(const auto& s:slots_)if(s.entity&&(!enabledOnly||s.entity->spec.enabled))result.push_back(s.entity->id);
    return result;
}
std::vector<EntityId> Registry::snapshot(EntityKind kind,bool enabledOnly)const{
    std::vector<EntityId> result;
    for(const auto& s:slots_)if(s.entity&&s.entity->spec.kind==kind&&(!enabledOnly||s.entity->spec.enabled))result.push_back(s.entity->id);
    return result;
}
}
