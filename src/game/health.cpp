// SPDX-License-Identifier: GPL-3.0-or-later
#include "game/health.h"
#include <algorithm>
namespace retrogiva::game {
namespace {
bool actorKind(EntityKind k){return k==EntityKind::player||k==EntityKind::enemy;}
bool validAmount(int n){return n>0&&n<=maxHealthPoints;}
bool validKind(DamageKind k){return k==DamageKind::diagnostic||k==DamageKind::environment||k==DamageKind::combat;}
}
const char* healthResultName(HealthResult r){
    switch(r){
    case HealthResult::invalid:return "INVALID";
    case HealthResult::damaged:return "DAMAGED";
    case HealthResult::healed:return "HEALED";
    case HealthResult::killed:return "KILLED";
    case HealthResult::alreadyDead:return "ALREADY_DEAD";
    case HealthResult::unchanged:return "UNCHANGED";
    default:return "IGNORED";
    }
}
bool Health::attach(const Registry& r,EntityId id,int maximum,int initial){
    const auto* e=r.get(id);
    if((owner_&&owner_!=&r)||!e||!e->spec.enabled||!actorKind(e->spec.kind)||!validAmount(maximum)||initial<0||initial>maximum)return false;
    auto it=entries_.find(id.slot);
    if(it!=entries_.end()&&it->second.state.entity==id)return false;
    entries_.insert_or_assign(id.slot,Entry{{id,maximum,initial},initial});
    owner_=&r;return true;
}
bool Health::initialize(const Registry& r){
    Health next;next.owner_=&r;
    for(auto id:r.snapshot(true)){
        const auto* e=r.get(id);
        if(actorKind(e->spec.kind)&&!next.attach(r,id,100,100))return false;
    }
    *this=std::move(next);return true;
}
const HealthState* Health::find(const Registry& r,EntityId id)const{
    if(owner_!=&r||!r.alive(id))return nullptr;
    auto it=entries_.find(id.slot);
    return it!=entries_.end()&&it->second.state.entity==id?&it->second.state:nullptr;
}
Health::Entry* Health::lookup(const Registry& r,EntityId id){
    if(!find(r,id))return nullptr;
    return &entries_.find(id.slot)->second;
}
bool Health::canAct(const Registry& r,EntityId id)const{
    auto* e=r.get(id);auto* s=find(r,id);
    return e&&e->spec.enabled&&s&&!s->dead();
}
HealthEvent Health::damage(const Registry& r,const DamageRequest& q){
    HealthEvent out{q.target,q.source,HealthResult::invalid,0,0,q.kind};
    if(!validAmount(q.amount)||!validKind(q.kind)||owner_!=&r)return out;
    // Combat requires a live enabled health-bearing source; environmental
    // damage may be anonymous or attributed to a live enabled entity.
    if(q.kind==DamageKind::combat&&!canAct(r,q.source))return out;
    if(q.source){
        auto* e=r.get(q.source);if(!e||!e->spec.enabled)return out;
    }
    auto* t=lookup(r,q.target);auto* e=r.get(q.target);
    if(!t||!e||!e->spec.enabled){out.result=HealthResult::ignored;return out;}
    out.before=out.after=t->state.current;
    if(t->state.dead()){out.result=HealthResult::alreadyDead;return out;}
    t->state.current-=std::min(q.amount,t->state.current);
    out.after=t->state.current;
    out.result=t->state.dead()?HealthResult::killed:HealthResult::damaged;
    return out;
}
HealthEvent Health::heal(const Registry& r,EntityId id,int amount){
    HealthEvent out{id,{},HealthResult::invalid,0,0,DamageKind::environment};
    if(!validAmount(amount)||owner_!=&r)return out;
    auto* t=lookup(r,id);auto* e=r.get(id);
    if(!t||!e||!e->spec.enabled){out.result=HealthResult::ignored;return out;}
    out.before=out.after=t->state.current;
    if(t->state.dead()){out.result=HealthResult::alreadyDead;return out;}
    t->state.current+=std::min(amount,t->state.maximum-t->state.current);
    out.after=t->state.current;
    out.result=out.after==out.before?HealthResult::unchanged:HealthResult::healed;
    return out;
}
bool Health::restore(const Registry& r,EntityId id,int current){auto* e=lookup(r,id);if(!e||current<0||current>e->state.maximum)return false;e->state.current=current;return true;}
void Health::prune(const Registry& r){
    if(owner_!=&r)return;
    std::erase_if(entries_,[&](const auto& pair){return !r.alive(pair.second.state.entity);});
}
void Health::reset(const Registry& r){
    if(owner_!=&r)return;
    prune(r);
    for(auto& [slot,e]:entries_)e.state.current=e.initial;
}
}
