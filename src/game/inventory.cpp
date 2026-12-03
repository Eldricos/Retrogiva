// SPDX-License-Identifier: GPL-3.0-or-later
#include "game/inventory.h"
#include <algorithm>
namespace retrogiva::game {
namespace {
bool validKey(std::string_view key){
    if(key.empty()||key.size()>128)return false;
    for(unsigned char c:key)if(!((c>='a'&&c<='z')||(c>='A'&&c<='Z')||(c>='0'&&c<='9')||c=='_'||c=='-'||c=='.'))return false;
    return true;
}
}
const char* accessName(AccessResult r){
    switch(r){
    case AccessResult::collected:return "COLLECTED";
    case AccessResult::duplicate:return "ALREADY OWNED";
    case AccessResult::full:return "INVENTORY FULL";
    case AccessResult::denied:return "ACCESS DENIED";
    case AccessResult::granted:return "ACCESS GRANTED";
    case AccessResult::invalid:return "INVALID ACCESS";
    default:return "IGNORED";
    }
}
bool Inventory::initialize(const EntityScene& scene,EntityId actor){
    if(actor_||!collected_.empty()||!keys_.empty())return false;
    const auto* e=scene.registry.get(actor);
    if(!e||!e->spec.enabled||e->spec.kind!=EntityKind::player)return false;
    actor_=actor;return true;
}
bool Inventory::collected(EntityId id)const{
    return std::find(collected_.begin(),collected_.end(),id)!=collected_.end();
}
AccessReply Inventory::request(const InteractionEvent& event,EntityScene& scene,Doors& doors){
    if(event.kind!=EntityKind::pickup&&event.kind!=EntityKind::keycardReader)return {};
    const auto* actor=scene.registry.get(event.actor);
    const auto* target=scene.registry.get(event.target);
    const auto* binding=scene.binding(event.target);
    if(!actor_||event.actor!=actor_||!actor||!actor->spec.enabled||actor->spec.kind!=EntityKind::player||
       !target||!target->spec.enabled||target->spec.kind!=event.kind||!binding)return {AccessResult::invalid,{},{}};
    if(event.kind==EntityKind::pickup){
        const auto& key=binding->resource;
        if(!validKey(key))return {AccessResult::invalid,{},{}};
        const bool duplicate=has(key);
        if(!duplicate&&keys_.size()>=maxKeys)return {AccessResult::full,key,{}};
        // Duplicate cards are collected too, but do not occupy another slot.
        if(!scene.registry.setEnabled(event.target,false))return {AccessResult::invalid,key,{}};
        keys_.insert(key);collected_.push_back(event.target);
        return {duplicate?AccessResult::duplicate:AccessResult::collected,key,{}};
    }
    const auto* door=scene.registry.get(binding->target);
    const auto* doorBinding=scene.binding(binding->target);
    if(!validKey(binding->key)||!door||!door->spec.enabled||door->spec.kind!=EntityKind::door||
       !doorBinding||(!doorBinding->key.empty()&&doorBinding->key!=binding->key)||!doors.find(binding->target))
        return {AccessResult::invalid,binding->key,binding->target};
    if(!has(binding->key))return {AccessResult::denied,binding->key,binding->target};
    if(!doors.unlockAndOpen(binding->target,scene.registry))return {AccessResult::invalid,binding->key,binding->target};
    return {AccessResult::granted,binding->key,binding->target};
}
bool Inventory::reset(EntityScene& scene){
    if(!scene.registry.alive(actor_))return false;
    // Destroyed or replaced pickups are not resurrected.
    for(auto id:collected_)if(scene.registry.alive(id))scene.registry.setEnabled(id,true);
    collected_.clear();keys_.clear();return true;
}
bool Inventory::restore(EntityScene& scene,const std::vector<EntityId>& ids,const std::set<std::string,std::less<>>& keys){
    if(!scene.registry.alive(actor_)||keys.size()>maxKeys)return false;
    std::set<std::string,std::less<>> derived;
    std::vector<EntityId> seen;
    for(auto id:ids){
        const auto* e=scene.registry.get(id);const auto* b=scene.binding(id);
        if(!e||e->spec.kind!=EntityKind::pickup||!b||!validKey(b->resource)||std::find(seen.begin(),seen.end(),id)!=seen.end())return false;
        seen.push_back(id);derived.insert(b->resource);
    }
    if(derived!=keys)return false;
    if(!reset(scene))return false;
    for(auto id:ids)scene.registry.setEnabled(id,false);
    collected_=ids;keys_=keys;return true;
}
void Inventory::applyVisibility(std::span<uint8_t> mask,size_t& visibleNodes,const EntityScene& scene)const{
    for(auto id:collected_){
        const auto* b=scene.binding(id);
        if(b&&b->visible&&b->node<mask.size()&&mask[b->node]){
            mask[b->node]=0;if(visibleNodes)--visibleNodes;
        }
    }
}
}
