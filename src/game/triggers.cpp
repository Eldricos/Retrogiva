// SPDX-License-Identifier: GPL-3.0-or-later
#include "game/triggers.h"
#include <cmath>
namespace retrogiva::game {
namespace {
using Mode=assets::TriggerMode;
using Action=assets::TriggerAction;
bool finite(const Position& p){for(float x:p)if(!std::isfinite(x)||std::abs(x)>1e6f)return false;return true;}
bool contains(const collision::Bounds& b,const Position& p){
    for(int j=0;j<3;++j)if(p[j]<b.minimum[j]||p[j]>b.maximum[j])return false;
    return true;
}
}
bool Triggers::initialize(const assets::StaticScene& scene,const EntityScene& entities,std::string& error){
    error.clear();std::vector<TriggerState> next;
    for(const auto& b:entities.bindings){
        const auto* e=entities.registry.get(b.entity);
        if(!e||e->spec.kind!=EntityKind::trigger||!b.target)continue;
        if(b.node>=scene.nodes.size()){error="Invalid trigger node";return false;}
        const auto& n=scene.nodes[b.node];const auto* target=entities.registry.get(b.target);
        if(!target||(target->spec.kind!=EntityKind::door&&target->spec.kind!=EntityKind::elevator)){
            error="Invalid trigger target";return false;
        }
        if(!n.hasBounds||!finite(n.minimum)||!finite(n.maximum)){
            error="Trigger requires finite world bounds";return false;
        }
        for(int j=0;j<3;++j)if(n.maximum[j]-n.minimum[j]<.01f){
            error="Trigger volume must be at least .01m on every axis";return false;
        }
        const auto mode=n.metadata.triggerMode;const auto action=n.metadata.triggerAction;
        if((mode!=Mode::enter&&mode!=Mode::exit&&mode!=Mode::hold&&mode!=Mode::once)||
           (action!=Action::open&&action!=Action::close&&action!=Action::toggle)||
           (mode==Mode::hold&&action==Action::toggle)){error="Invalid trigger policy";return false;}
        next.push_back({b.entity,b.target,{n.minimum,n.maximum},mode,action});
    }
    states_=std::move(next);return true;
}
bool Triggers::update(const Registry& registry,const Position& feet,Doors& doors,std::vector<TriggerEvent>& events){
    events.clear();if(!finite(feet))return false;
    for(auto& t:states_){
        const auto* source=registry.get(t.entity);
        if(!source||!source->spec.enabled){t.inside=false;continue;}
        bool inside=contains(t.bounds,feet);
        if(inside==t.inside)continue;
        t.inside=inside;
        bool emit=(t.mode==Mode::hold)||(inside&&(t.mode==Mode::enter||(t.mode==Mode::once&&!t.fired)))||
            (!inside&&t.mode==Mode::exit);
        if(!emit)continue;
        auto action=t.action;
        if(t.mode==Mode::hold&&!inside)action=action==Action::open?Action::close:Action::open;
        auto result=doors.signal(t.target,action,registry);
        // Failed/locked one-shot requests remain armed for a later entry.
        if(t.mode==Mode::once&&result!=DoorResult::ignored&&result!=DoorResult::locked)t.fired=true;
        events.push_back({t.entity,t.target,inside,action,result});
    }
    return true;
}
bool Triggers::restore(const std::vector<TriggerState>& states){
    if(states.size()!=states_.size())return false;
    for(size_t i=0;i<states.size();++i)if(states[i].entity!=states_[i].entity||(states[i].fired&&states_[i].mode!=Mode::once))return false;
    for(size_t i=0;i<states.size();++i){states_[i].inside=states[i].inside;states_[i].fired=states[i].fired;}
    return true;
}
void Triggers::reset(){for(auto& t:states_){t.inside=false;t.fired=false;}}
const char* triggerResult(DoorResult result){
    switch(result){
    case DoorResult::locked:return "LOCKED";case DoorResult::opening:return "OPENING";
    case DoorResult::closing:return "CLOSING";case DoorResult::ascending:return "ASCENDING";
    case DoorResult::descending:return "DESCENDING";default:return "IGNORED";
    }
}
}
