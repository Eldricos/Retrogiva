// SPDX-License-Identifier: GPL-3.0-or-later
#include "collision/character.h"
#include <algorithm>
#include <cmath>
#include <limits>
namespace retrogiva::collision {
namespace {
constexpr double epsilon=1e-6;
constexpr unsigned recoveryIterations=8,slideIterations=8;
using D=std::array<double,3>;
D d(Vec3 v){return {v[0],v[1],v[2]};}
Vec3 f(D v){return {float(v[0]),float(v[1]),float(v[2])};}
D add(D a,D b){for(int i=0;i<3;++i)a[i]+=b[i];return a;}
D mul(D a,double s){for(auto& x:a)x*=s;return a;}
D sub(D a,D b){return add(a,mul(b,-1));}
double dot(D a,D b){return a[0]*b[0]+a[1]*b[1]+a[2]*b[2];}
double length(D a){return std::hypot(a[0],a[1],a[2]);}
D cross(D a,D b){return {a[1]*b[2]-a[2]*b[1],a[2]*b[0]-a[0]*b[2],a[0]*b[1]-a[1]*b[0]};}
bool finiteRange(double v,double lo,double hi){return std::isfinite(v)&&v>=lo&&v<=hi;}
bool point(Vec3 v){for(float x:v)if(!finiteRange(x,-1e5,1e5))return false;return true;}
bool inputValid(CharacterInput i){return std::isfinite(i.x)&&std::isfinite(i.z);}
bool stateValid(const CharacterState& s){return point(s.feet)&&finiteRange(s.verticalVelocity,-100,100);}
bool move(CharacterState& s,D delta){s.feet=f(add(d(s.feet),delta));return point(s.feet);}
bool walkable(const Bvh& b,const Contact& c,const CharacterConfig& cfg){
    // Ground classification requires actual face orientation as well as the
    // contact normal; a rounded edge of a vertical wall is not a floor.
    const auto* t=b.triangle(c.triangle);
    return t&&c.normal[1]>=cfg.groundNormalY&&std::abs(double(t->normal[1]))>=cfg.groundNormalY;
}
bool query(const Bvh& b,const CharacterConfig& c,const CharacterState& s,D v,std::optional<SweepHit>& h,CharacterReport& r){
    ++r.sweeps;
    if(!sweep(b,body(c,s),f(v),h))return false;
    if(h){++r.contacts;r.conservative|=h->conservative;}return true;
}
enum class Recovery {ok,stuck,invalid};
Recovery recover(const Bvh& b,const CharacterConfig& c,CharacterState& s,CharacterReport& r){
    double total=0;
    for(unsigned k=0;k<=recoveryIterations;++k){
        std::vector<Contact> hits;
        if(!contacts(b,body(c,s),hits))return Recovery::invalid;
        const Contact* worst=nullptr;
        for(const auto& h:hits)if(h.separation< -epsilon&&(!worst||h.separation<worst->separation))worst=&h;
        if(!worst)return Recovery::ok;
        if(k==recoveryIterations)return Recovery::stuck;
        double amount=-worst->separation+c.skin;
        if(total+amount>c.recoveryLimit)return Recovery::stuck;
        auto old=s.feet;
        if(!move(s,mul(d(worst->normal),amount)))return Recovery::invalid;
        if(old==s.feet)return Recovery::stuck;
        total+=amount;r.recovered=true;
    }
    return Recovery::stuck;
}
// Project onto the feasible cone defined by accumulated blocking planes.
// In 3D the closest feasible vector lies on zero, one or two active planes,
// or at the origin. Enumerate those candidates rather than repeatedly clip
// against planes (which can reintroduce movement into earlier contacts).
D constrained(D desired,const std::vector<D>& planes){
    D best{};double error=dot(desired,desired);
    auto consider=[&](D v){
        for(auto n:planes)if(dot(v,n)< -1e-9)return;
        auto diff=sub(v,desired);double e=dot(diff,diff);
        if(e<error){error=e;best=v;}
    };
    consider(desired);
    for(size_t i=0;i<planes.size();++i){
        auto n=planes[i];consider(sub(desired,mul(n,dot(desired,n))));
        for(size_t j=0;j<i;++j){
            auto axis=cross(n,planes[j]);double l=length(axis);
            if(l>1e-8){axis=mul(axis,1/l);consider(mul(axis,dot(desired,axis)));}
        }
    }return best;
}
bool slide(const Bvh& b,const CharacterConfig& c,CharacterState& s,D remaining,CharacterReport& r){
    std::vector<D> planes;
    for(unsigned i=0;i<slideIterations;++i){
        double dist=length(remaining);if(dist<=epsilon)return true;
        std::optional<SweepHit> h;
        if(!query(b,c,s,remaining,h,r))return false;
        if(!h)return move(s,remaining);
        r.blocked=true;
        if(h->initialOverlap){r.stuck=true;return true;}
        // Stop slightly short of impact, then project the unconsumed motion.
        double travel=std::max(0.,h->fraction-c.skin/dist);
        if(!move(s,mul(remaining,travel)))return false;
        D n=d(h->normal);double l=length(n);if(l<epsilon)return false;n=mul(n,1/l);
        // Do not turn a steep wall or edge into a climbing ramp.
        if(!walkable(b,*h,c)&&n[1]>0){
            D flat{n[0],0,n[2]};double len=length(flat);
            if(len>epsilon)planes.push_back(mul(flat,1/len));
        }
        bool duplicate=false;for(auto p:planes)if(dot(p,n)>.999999)duplicate=true;
        if(!duplicate)planes.push_back(n);
        D rest=mul(remaining,1-travel),next=constrained(rest,planes);
        if(h->normal[1]<-.1&&s.verticalVelocity>0)s.verticalVelocity=0;
        if(walkable(b,*h,c)&&s.verticalVelocity<0)s.verticalVelocity=0;
        if(travel==0&&length(sub(next,remaining))<=epsilon)return true;
        remaining=next;
    }
    r.blocked=true;return true; // discard unresolved motion, never teleport
}
bool probe(const Bvh& b,const CharacterConfig& c,CharacterState& s,CharacterReport& r,double reach){
    // Reach is explicit: ordinary probes cannot snap arbitrary airborne
    // characters to the floor. Extended reach is only used after grounded motion.
    s.grounded=false;s.groundNormal={};
    if(s.verticalVelocity>0)return true;
    std::optional<SweepHit> h;
    if(!query(b,c,s,{0,-reach,0},h,r))return false;
    if(!h||h->initialOverlap){s.stepTreadY.reset();return true;}
    bool regular=walkable(b,*h,c);
    bool stepEdge=s.stepTreadY&&h->normal[1]>0&&
        std::abs(double(h->point[1])-*s.stepTreadY)<=2*c.skin;
    if(!regular&&!stepEdge){s.stepTreadY.reset();return true;}
    if(regular)s.stepTreadY.reset();
    // Only snap across this small probe distance, not arbitrary gaps.
    double distance=std::max(0.,h->fraction*reach-c.skin);
    if(!move(s,{0,-distance,0}))return false;
    s.grounded=true;s.groundNormal=regular?h->normal:Vec3{0,1,0};s.verticalVelocity=0;return true;
}
// A candidate step is a separate, transactional up/forward/down path.
// Raising only after blocked grounded horizontal movement avoids an
// unrestricted airborne climb. Never move through an overhead obstruction.
bool tryStep(const Bvh& b,const CharacterConfig& c,const CharacterState& start,
             D horizontal,const CharacterState& ordinary,CharacterState& chosen,
             CharacterReport& r){
    double dist=length(horizontal);
    if(c.stepHeight<=0||dist<=epsilon||!start.grounded)return true;
    D dir=mul(horizontal,1/dist);
    double progress=dot(sub(d(ordinary.feet),d(start.feet)),dir);
    if(progress>=dist-c.skin)return true;
    // Only attempt a step when a non-walkable obstacle blocks the actual
    // horizontal path. A steep ramp must not become a staircase.
    std::optional<SweepHit> obstacle;
    if(!query(b,c,start,horizontal,obstacle,r))return false;
    if(!obstacle||obstacle->initialOverlap||walkable(b,*obstacle,c))return true;
    const auto* triangle=b.triangle(obstacle->triangle);
    if(!triangle||(std::abs(double(triangle->normal[1]))>0.1&&std::abs(double(triangle->normal[1]))<c.groundNormalY))return true;
    CharacterState candidate=start;
    std::optional<SweepHit> hit;
    double lift=c.stepHeight+c.skin;
    if(!query(b,c,candidate,{0,lift,0},hit,r))return false;
    if(hit)return true;
    if(!move(candidate,{0,lift,0}))return false;
    if(!query(b,c,candidate,horizontal,hit,r))return false;
    if(hit)return true;
    if(!move(candidate,horizontal))return false;
    // Look ahead only to identify the horizontal tread, never to move
    // the character farther than its requested horizontal displacement.
    Vec3 rayOrigin=f(add(d(candidate.feet),mul(dir,c.radius+c.skin)));
    rayOrigin[1]=float(double(start.feet[1])+lift+c.skin);
    std::optional<RayHit> tread;
    if(!b.raycast(rayOrigin,{0,-1,0},lift+c.groundProbe,tread))return false;
    if(!tread||tread->normal[1]<c.groundNormalY)return true;
    double rise=double(tread->position[1])+c.skin-start.feet[1];
    if(rise<=c.skin||rise>c.stepHeight+2*c.skin)return true;
    if(!query(b,c,candidate,{0,-(lift+c.groundProbe),0},hit,r))return false;
    if(!hit||hit->initialOverlap||hit->normal[1]<=0||
       std::abs(double(hit->point[1])-tread->position[1])>2*c.skin)return true;
    double landing=std::max(0.,hit->fraction*(lift+c.groundProbe)-c.skin);
    if(!move(candidate,{0,-landing,0}))return false;
    // The first landing can be on the rounded edge of the tread. Keep
    // the actual swept contact position, not the lookahead ray position.
    if(double(candidate.feet[1])-start.feet[1]>c.stepHeight+2*c.skin||double(candidate.feet[1])-start.feet[1]<=epsilon)return true;
    std::vector<Contact> contactsAtLanding;
    if(!contacts(b,body(c,candidate),contactsAtLanding))return false;
    for(const auto& contact:contactsAtLanding)if(contact.separation< -epsilon)return true;
    candidate.grounded=true;candidate.groundNormal=tread->normal;candidate.verticalVelocity=0;
    candidate.stepTreadY=tread->position[1];
    chosen=candidate;++r.steps;return true;
}
void merge(CharacterReport& a,const CharacterReport& b){
    a.ticks+=b.ticks;a.sweeps+=b.sweeps;a.contacts+=b.contacts;a.steps+=b.steps;a.stepDowns+=b.stepDowns;
    a.blocked|=b.blocked;a.recovered|=b.recovered;a.stuck|=b.stuck;a.conservative|=b.conservative;
}
}
bool valid(const CharacterConfig& c){
    return finiteRange(c.radius,.05,2)&&finiteRange(c.height,2*c.radius,5)&&
           finiteRange(c.skin,.0001,.02)&&c.skin<c.radius*.25&&
           finiteRange(c.speed,0,30)&&finiteRange(c.gravity,0,50)&&finiteRange(c.terminalSpeed,.1,100)&&
           finiteRange(c.groundProbe,c.skin*2,.15)&&finiteRange(c.groundNormalY,.1,1)&&
           finiteRange(c.recoveryLimit,0,1)&&finiteRange(c.stepHeight,0,.6)&&finiteRange(c.stepDown,0,.6);
}
Capsule body(const CharacterConfig& c,const CharacterState& s){
    auto a=s.feet,b=s.feet;a[1]=float(double(a[1])+c.radius);b[1]=float(double(b[1])+c.height-c.radius);
    return {a,b,c.radius};
}
bool tick(const Bvh& b,const CharacterConfig& c,CharacterState& state,CharacterInput input,CharacterReport* report){
    if(report)*report={};if(!valid(c)||!stateValid(state)||!inputValid(input))return false;
    CharacterState s=state;CharacterReport r;r.ticks=1;
    auto recovery=recover(b,c,s,r);
    if(recovery==Recovery::invalid)return false;
    if(recovery==Recovery::stuck){
        r.stuck=r.blocked=true;r.recovered=false;
        if(report)*report=r;return true;
    }
    if(!probe(b,c,s,r,c.groundProbe))return false;
    double x=input.x,z=input.z,l=std::max(1.,std::hypot(x,z));
    // The pre-movement probe already established support and zeroed falling
    // velocity. Do not consume the skin gap with another gravity increment.
    // A post-movement probe clears support when walking off a ledge; gravity
    // resumes on the next fixed tick.
    if(!s.grounded)s.verticalVelocity=std::max(-c.terminalSpeed,s.verticalVelocity-c.gravity*characterTick);
    D horizontal{x/l*c.speed*characterTick,0,z/l*c.speed*characterTick};
    CharacterState start=s;
    D delta=horizontal;delta[1]=s.verticalVelocity*characterTick;
    // Follow a walkable support plane at constant horizontal speed. For
    // downward slopes this avoids a succession of tiny airborne falls.
    if(s.grounded&&s.groundNormal[1]>=c.groundNormalY){
        D n=d(s.groundNormal);
        delta[1]=-(n[0]*horizontal[0]+n[2]*horizontal[2])/n[1];
    }
    if(!slide(b,c,s,delta,r))return false;
    if(r.blocked&&!r.stuck&&!tryStep(b,c,start,horizontal,s,s,r))return false;
    // Reject any accumulated penetration beyond query tolerance; retain
    // pre-tick position rather than continue from an invalid state.
    recovery=recover(b,c,s,r);
    if(recovery==Recovery::invalid)return false;
    if(recovery==Recovery::stuck||r.stuck){
        r.stuck=r.blocked=true;r.recovered=false;if(report)*report=r;return true;
    }
    double reach=c.groundProbe;
    if(start.grounded&&length(horizontal)>epsilon&&s.verticalVelocity<=0)
        reach=std::max(reach,c.stepDown+c.skin);
    double before=s.feet[1];
    // Step candidates already validated a tread; avoid undoing an
    // accepted rounded-edge landing with a second conflicting probe.
    if(!r.steps&&!probe(b,c,s,r,reach))return false;
    if(s.grounded&&before-s.feet[1]>c.groundProbe)++r.stepDowns;
    state=s;if(report)*report=r;return true;
}
bool CharacterController::reset(const CharacterConfig& c,const Vec3& feet){
    if(!valid(c)||!point(feet))return false;
    config_=c;state_={};state_.feet=feet;remainder_=0;return true;
}
bool CharacterController::translateSupport(float dy){
    if(!std::isfinite(dy)||std::abs(dy)>2||!state_.grounded)return false;
    auto next=state_;next.feet[1]+=dy;
    if(!point(next.feet))return false;
    if(next.stepTreadY)*next.stepTreadY+=dy;
    state_=next;return true;
}
bool CharacterController::advance(const Bvh& b,CharacterInput input,double seconds,CharacterReport* report){
    if(report)*report={};if(!inputValid(input)||!finiteRange(seconds,0,.25))return false;
    auto next=state_;double pending=remainder_+seconds;CharacterReport all;
    while(pending+1e-12>=characterTick&&all.ticks<30){
        CharacterReport one;if(!tick(b,config_,next,input,&one))return false;
        merge(all,one);pending-=characterTick;
    }
    state_=next;remainder_=std::max(0.,pending);if(report)*report=all;return true;
}
}
