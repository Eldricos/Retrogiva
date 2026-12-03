// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once
#include "game/entity.h"
namespace retrogiva::game {
// Integer hit points. Components belong to one registry and retain full
// generational identity. Death is distinct from destruction or disabling.
constexpr int maxHealthPoints=1000000;
enum class DamageKind { diagnostic, environment, combat };
enum class HealthResult { ignored, invalid, damaged, healed, killed, alreadyDead, unchanged };
struct HealthState {
    EntityId entity;
    int maximum=100,current=100;
    bool dead()const{return current==0;}
};
struct DamageRequest {
    EntityId target,source; // null source is environment/diagnostic
    int amount=0;
    DamageKind kind=DamageKind::combat;
};
struct HealthEvent {
    EntityId target,source;
    HealthResult result=HealthResult::ignored;
    int before=0,after=0;
    DamageKind kind=DamageKind::combat;
};
class Health {
public:
    // Attach only to enabled player/enemy entities. Duplicate attach fails.
    bool attach(const Registry&,EntityId,int maximum,int initial);
    bool initialize(const Registry&); // player/enemy defaults, transactional
    const HealthState* find(const Registry&,EntityId)const;
    bool canAct(const Registry&,EntityId)const;
    HealthEvent damage(const Registry&,const DamageRequest&);
    HealthEvent heal(const Registry&,EntityId,int amount);
    // Restore original initial health on all surviving components; no resurrection
    // of destroyed entity handles. Disabled state is independently owned.
    void reset(const Registry&);
    void prune(const Registry&);
    bool restore(const Registry&,EntityId,int current);
private:
    struct Entry {HealthState state;int initial=100;};
    const Registry* owner_=nullptr;
    std::map<uint32_t,Entry> entries_;
    Entry* lookup(const Registry&,EntityId);
};
const char* healthResultName(HealthResult);
}
