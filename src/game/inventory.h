// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once
#include "game/doors.h"
#include <set>
namespace retrogiva::game {
constexpr size_t maxKeys=64;
enum class AccessResult { ignored, collected, duplicate, full, denied, granted, invalid };
struct AccessReply {
    AccessResult result=AccessResult::ignored;
    std::string key;
    EntityId door;
};
// Single player inventory, unique reusable key IDs. All authored pickups
// represent keycards in M7.6; rg_resource is the exact case-sensitive key ID.
// Collection disables the entity, preserving stable source bindings.
class Inventory {
public:
    bool initialize(const EntityScene&,EntityId actor);
    AccessReply request(const InteractionEvent&,EntityScene&,Doors&);
    bool reset(EntityScene&);
    bool has(std::string_view key)const{return keys_.find(key)!=keys_.end();}
    const std::set<std::string,std::less<>>& keys()const{return keys_;}
    bool collected(EntityId id)const;
    bool restore(EntityScene&,const std::vector<EntityId>&,const std::set<std::string,std::less<>>&);
    // Mask only collected pickup render nodes; never revive a hidden node.
    void applyVisibility(std::span<uint8_t> mask,size_t& visibleNodes,const EntityScene&)const;
private:
    EntityId actor_;
    std::set<std::string,std::less<>> keys_;
    std::vector<EntityId> collected_;
};
const char* accessName(AccessResult);
}
