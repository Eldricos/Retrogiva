// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once
#include <array>
#include <cstddef>
#include <cstdint>
#include <map>
#include <optional>
#include <string>
#include <string_view>
#include <vector>
namespace retrogiva::game {
// Runtime handles belong to one Registry, never serialize them. Zero is null.
struct EntityId {
    uint32_t slot=0;
    uint64_t generation=0;
    explicit operator bool()const{return slot!=0&&generation!=0;}
    bool operator==(const EntityId&)const=default;
};
enum class EntityKind { generic,player,enemy,door,elevator,keycardReader,pickup,trigger };
using Position=std::array<float,3>;
struct EntityTransform {
    Position position{};
    std::array<float,4> rotation{0,0,0,1}; // XYZW, unit quaternion
    Position scale{1,1,1};
};
struct EntitySpec {
    std::string name; // unique stable authored ID; empty for anonymous runtime entities
    EntityKind kind=EntityKind::generic;
    EntityTransform transform;
    bool enabled=true;
    std::optional<size_t> sceneNode; // non-owning source index; no scene access here
};
struct Entity {
    EntityId id;
    EntitySpec spec;
};
constexpr size_t maxEntities=65536;
bool validTransform(const EntityTransform&);
// Single-threaded registry. Snapshot handles permit destruction while iterating;
// get() returns a borrow valid only until the next mutation. No mutable borrows.
// Registry instances cannot be copied or moved. Handles are registry-local.
class Registry {
public:
    explicit Registry(size_t capacity=maxEntities);
    Registry(const Registry&)=delete;
    Registry& operator=(const Registry&)=delete;
    Registry(Registry&&)=delete;
    Registry& operator=(Registry&&)=delete;
    bool create(const EntitySpec&,EntityId& out,std::string& error);
    bool destroy(EntityId);
    void clear(); // invalidates all handles, preserves generation history
    const Entity* get(EntityId)const;
    bool alive(EntityId id)const{return get(id)!=nullptr;}
    EntityId find(std::string_view name)const;
    bool setEnabled(EntityId,bool);
    bool setTransform(EntityId,const EntityTransform&);
    // Slot order is deterministic. Disabled entities remain alive and named.
    std::vector<EntityId> snapshot(bool enabledOnly=false)const;
    std::vector<EntityId> snapshot(EntityKind,bool enabledOnly=false)const;
    size_t size()const{return count_;}
    size_t capacity()const{return capacity_;}
private:
    struct Slot {
        uint64_t generation=1;
        std::optional<Entity> entity;
    };
    Entity* mutableEntity(EntityId);
    size_t capacity_,count_=0;
    std::vector<Slot> slots_;
    std::vector<uint32_t> free_; // LIFO, one-based slot numbers
    std::map<std::string,EntityId,std::less<>> names_;
};
}
