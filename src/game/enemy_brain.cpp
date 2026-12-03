// SPDX-License-Identifier: GPL-3.0-or-later
#include "game/enemy_brain.h"
#include <algorithm>
#include <cmath>
namespace retrogiva::game {
namespace {
double horizontal(const Position& a,const Position& b){return std::hypot(double(a[0])-b[0],double(a[2])-b[2]);}
bool sight(const collision::Bvh& tree,const Position& from,const Position& to,bool& visible){
    auto a=from,b=to;a[1]+=1.45f;b[1]+=1.2f;
    std::optional<collision::RayHit> hit;
    if(!tree.segment(a,b,hit))return false;
    visible=!hit;return true;
}
}
const char* brainName(BrainState s){
    switch(s){case BrainState::pursuing:return "PURSUING";case BrainState::searching:return "SEARCHING";
    case BrainState::returning:return "RETURNING";case BrainState::attack:return "ATTACK";
    case BrainState::blocked:return "BLOCKED";case BrainState::dead:return "DEAD";default:return "IDLE";}
}
bool EnemyBrain::reset(const Registry& r,EntityId id,const Position& home,bool refined){
    const auto* e=r.get(id);
    if(!e||e->spec.kind!=EntityKind::enemy||!follower_.reset(home))return false;
    owner_=&r;id_=id;home_=lastSeen_=home;state_=BrainState::idle;
    cooldown_=memory_=replan_=0;yaw_=3.14159265f;refined_=refined;attackTime_=-1;cueSent_=false;navRevision_=0;return true;
}
bool EnemyBrain::restorePosition(const Position& feet){
    if(!owner_||!owner_->alive(id_)||!follower_.reset(feet))return false;
    lastSeen_=home_;state_=BrainState::idle;cooldown_=1.2;memory_=replan_=0;navRevision_=0;interruptAttack();return true;
}
void EnemyBrain::interruptAttack(){attackTime_=-1;cueSent_=false;}
bool EnemyBrain::advance(Registry& r,Health& hp,EntityId player,const navigation::NavMesh& nav,
                         const collision::Bvh& tree,double dt,BrainReport& out){
    out={};if(owner_!=&r||!std::isfinite(dt)||dt<0||dt>.25)return false;
    const auto* e=r.get(id_);const auto* p=r.get(player);
    if(!e||!p||p->spec.kind!=EntityKind::player)return false;
    if(!hp.canAct(r,id_)){interruptAttack();follower_.stop();state_=BrainState::dead;return true;}
    auto feet=follower_.state().feet,target=p->spec.transform.position;
    double dist=horizontal(feet,target),dy=std::abs(double(feet[1])-target[1]);
    cooldown_=std::max(0.,cooldown_-dt);replan_=std::max(0.,replan_-dt);
    bool alive=hp.canAct(r,player),visible=false;
    if(alive&&dist<=6.0&&dy<=2.0&&!sight(tree,feet,target,visible))return false;
    out.visible=visible;
    if(visible){lastSeen_=target;memory_=3.;}
    else memory_=alive?std::max(0.,memory_-dt):0.;
    auto old=state_;
    // A topology change is observed by the follower immediately; the existing
    // rate-limited retry acquires a newly available route.
    if(refined_&&navRevision_!=nav.revision()){navRevision_=nav.revision();replan_=0;}
    const bool engage=visible&&dist<=(refined_&&old==BrainState::attack?1.55:1.35)&&dy<=.55;
    if(!engage)interruptAttack();
    if(engage){
        follower_.stop();state_=BrainState::attack;
        if(dist>1e-5)yaw_=float(std::atan2(target[0]-feet[0],-(target[2]-feet[2])));
        if(refined_){
            if(attackTime_<0&&cooldown_<=1e-9){attackTime_=0;cueSent_=false;cooldown_=1.2;return true;}
            if(attackTime_>=0){
                attackTime_+=dt;
                if(!cueSent_&&attackTime_>=attackCue){
                    cueSent_=true;
                    if(dist<=1.35){
                        out.damage=hp.damage(r,{player,id_,10,DamageKind::combat});
                        out.attacked=out.damage.result==HealthResult::damaged||out.damage.result==HealthResult::killed;
                    }
                }
                if(attackTime_>=attackDuration)interruptAttack();
            }
            return true;
        }
        if(cooldown_<=1e-9){
            out.damage=hp.damage(r,{player,id_,10,DamageKind::combat});
            out.attacked=out.damage.result==HealthResult::damaged||out.damage.result==HealthResult::killed;
            cooldown_=1.2;
        }
        return true;
    }
    BrainState desired=visible?BrainState::pursuing:memory_>0?BrainState::searching:BrainState::returning;
    Position goal=desired==BrainState::returning?home_:lastSeen_;
    if(desired==BrainState::returning&&horizontal(feet,home_)<.06&&std::abs(feet[1]-home_[1])<.16){
        follower_.stop();state_=BrainState::idle;return true;
    }
    auto status=follower_.status();
    const auto& points=follower_.route().points;
    bool changed=points.empty()||horizontal(points.back(),goal)>.45||std::abs(points.back()[1]-goal[1])>.25;
    if((old!=desired&&old!=BrainState::blocked)||(replan_<=0&&(changed||status!=navigation::RouteStatus::following))){
        auto requested=follower_.request(nav,goal);
        if(refined_&&desired!=BrainState::returning&&(requested==navigation::RouteStatus::offMesh||requested==navigation::RouteStatus::unreachable)){
            std::optional<navigation::Location> nearest;
            if(!nav.nearestReachable(feet,goal,2.0,nearest))return false;
            if(nearest)follower_.request(nav,nearest->point);
        }
        replan_=.5;
    }
    state_=desired;
    if(!follower_.advance(nav,tree,dt))return false;
    status=follower_.status();
    if(status==navigation::RouteStatus::blocked||status==navigation::RouteStatus::offMesh||status==navigation::RouteStatus::unreachable||status==navigation::RouteStatus::invalid)
        state_=BrainState::blocked;
    if(follower_.walking())yaw_=follower_.yaw();
    auto transform=e->spec.transform;transform.position=follower_.state().feet;
    return r.setTransform(id_,transform);
}
}
