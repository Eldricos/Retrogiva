// SPDX-License-Identifier: GPL-3.0-or-later
#include "graphics/particles.h"
#include <algorithm>
#include <cmath>
namespace retrogiva::particles {
namespace {
bool finite(const Vec3& p,float limit){for(float x:p)if(!std::isfinite(x)||std::abs(x)>limit)return false;return true;}
Vec3 cross(const Vec3& a,const Vec3& b){return {a[1]*b[2]-a[2]*b[1],a[2]*b[0]-a[0]*b[2],a[0]*b[1]-a[1]*b[0]};}
double dot(const Vec3& a,const Vec3& b){return double(a[0])*b[0]+double(a[1])*b[1]+double(a[2])*b[2];}
bool normalize(Vec3& p){double len=std::sqrt(dot(p,p));if(!std::isfinite(len)||len<1e-6)return false;for(auto& x:p)x=float(x/len);return true;}
}
bool valid(const Style& s){
    return finite(s.velocity,100)&&finite(s.spread,100)&&finite(s.acceleration,100)&&
        std::all_of(s.spread.begin(),s.spread.end(),[](float x){return x>=0;})&&
        std::isfinite(s.lifetime)&&s.lifetime>=tickSeconds&&s.lifetime<=60&&
        std::isfinite(s.sizeStart)&&std::isfinite(s.sizeEnd)&&s.sizeStart>0&&s.sizeStart<=10&&s.sizeEnd>=0&&s.sizeEnd<=10&&
        (s.mode==Mode::alpha||s.mode==Mode::additive);
}
Pool::Pool(size_t capacity,uint32_t seed):capacity_(std::clamp(capacity,size_t(1),maxParticles)),random_(seed?seed:1){particles_.reserve(capacity_);emitters_.reserve(maxEmitters);}
void Pool::reset(uint32_t seed){particles_.clear();emitters_.clear();random_=seed?seed:1;remainder_=0;stats_={};}
bool Pool::addEmitter(const Emitter& e,size_t& id){
    if(emitters_.size()>=maxEmitters||!finite(e.position,100000)||!valid(e.style)||!std::isfinite(e.rate)||e.rate<0||e.rate>1000)return false;
    id=emitters_.size();emitters_.push_back({e,0});return true;
}
bool Pool::enable(size_t id,bool enabled){if(id>=emitters_.size())return false;emitters_[id].emitter.enabled=enabled;return true;}
float Pool::randomUnit(){random_^=random_<<13;random_^=random_>>17;random_^=random_<<5;return float(random_>>8)/16777216.f;}
void Pool::spawn(const Vec3& position,const Style& style,size_t count){
    size_t accepted=std::min(count,capacity_-particles_.size());
    stats_.dropped+=count-accepted;
    for(size_t i=0;i<accepted;++i){
        Particle p;p.position=position;p.style=style;p.lifetimeTicks=unsigned(std::ceil(double(style.lifetime)/tickSeconds-1e-8));
        for(int j=0;j<3;++j)p.velocity[j]=style.velocity[j]+(2*randomUnit()-1)*style.spread[j];
        particles_.push_back(p);
    }
    stats_.spawned+=accepted;
}
bool Pool::burst(const Vec3& position,const Style& style,size_t count){
    if(!finite(position,100000)||!valid(style)||count>maxParticles*16)return false;
    spawn(position,style,count);return true;
}
void Pool::tick(){
    ++stats_.ticks;
    for(auto& p:particles_){
        ++p.ageTicks;
        for(int j=0;j<3;++j){p.velocity[j]+=p.style.acceleration[j]*float(tickSeconds);p.position[j]+=p.velocity[j]*float(tickSeconds);}
    }
    auto before=particles_.size();std::erase_if(particles_,[](const auto& p){return p.ageTicks>=p.lifetimeTicks;});stats_.expired+=before-particles_.size();
    for(auto& s:emitters_)if(s.emitter.enabled){
        s.credit+=s.emitter.rate*tickSeconds;
        size_t n=size_t(std::floor(s.credit+1e-9));s.credit=std::max(0.,s.credit-double(n));
        if(n)spawn(s.emitter.position,s.emitter.style,n);
    }
}
bool Pool::advance(double dt){
    if(!std::isfinite(dt)||dt<0||dt>.25)return false;
    remainder_+=dt;
    unsigned n=unsigned(std::floor((remainder_+1e-10)/tickSeconds));
    remainder_=std::max(0.,remainder_-n*tickSeconds);
    for(unsigned i=0;i<n;++i)tick();
    return true;
}
bool build(std::span<const Particle> live,const Vec3& eye,const Vec3& forward,Geometry& out){
    if(live.size()>maxParticles||!finite(eye,1000000)||!finite(forward,2))return false;
    auto f=forward;if(!normalize(f))return false;
    auto right=cross(f,std::abs(f[1])>.99f?Vec3{0,0,1}:Vec3{0,1,0});if(!normalize(right))return false;
    auto up=cross(right,f);
    struct Entry {size_t index;double depth;};
    std::vector<Entry> alpha,add;alpha.reserve(live.size());add.reserve(live.size());
    for(size_t i=0;i<live.size();++i){
        const auto& p=live[i];if(!finite(p.position,1000000)||!valid(p.style)||!p.lifetimeTicks||p.ageTicks>=p.lifetimeTicks)return false;
        Vec3 delta{};for(int j=0;j<3;++j)delta[j]=p.position[j]-eye[j];
        auto depth=dot(delta,f);if(depth<=0)continue;
        (p.style.mode==Mode::alpha?alpha:add).push_back({i,depth});
    }
    std::stable_sort(alpha.begin(),alpha.end(),[](auto a,auto b){return a.depth>b.depth;});
    auto emit=[&](const std::vector<Entry>& entries,Batch& batch){
        batch.vertices.clear();batch.vertices.reserve(entries.size()*4);batch.count=entries.size();
        constexpr float uv[4][2]={{0,1},{1,1},{1,0},{0,0}};
        for(auto entry:entries){
            const auto& p=live[entry.index];float t=float(p.ageTicks)/float(p.lifetimeTicks);
            float half=.5f*(p.style.sizeStart+(p.style.sizeEnd-p.style.sizeStart)*t);
            for(int v=0;v<4;++v){
                Vertex vertex{};vertex.uv[0]=uv[v][0];vertex.uv[1]=uv[v][1];
                for(int j=0;j<3;++j){
                    vertex.pos[j]=p.position[j]+half*((2*uv[v][0]-1)*right[j]+(1-2*uv[v][1])*up[j]);
                    vertex.normal[j]=-f[j];
                }
                for(int j=0;j<4;++j)vertex.color[j]=uint8_t(std::lround(p.style.colorStart[j]+(float(p.style.colorEnd[j])-p.style.colorStart[j])*t));
                batch.vertices.push_back(vertex);
            }
        }
    };
    emit(alpha,out.alpha);emit(add,out.additive);return true;
}
std::vector<uint32_t> quadIndices(size_t capacity){
    if(capacity>maxParticles)return {};
    std::vector<uint32_t> out;out.reserve(capacity*6);
    for(uint32_t i=0;i<capacity;++i){uint32_t k=i*4;out.insert(out.end(),{k,k+1,k+2,k,k+2,k+3});}return out;
}
std::vector<uint8_t> sprite(){
    std::vector<uint8_t> rgba(16*16*4,255);
    for(int y=0;y<16;++y)for(int x=0;x<16;++x){
        float dx=(x-7.5f)/7.f,dy=(y-7.5f)/7.f;
        float a=std::clamp(1.f-dx*dx-dy*dy,0.f,1.f);
        rgba[(y*16+x)*4+3]=uint8_t(std::lround(a*a*255));
    }
    return rgba;
}
void Renderer::clear(){if(alpha_)r_.destroyMesh(alpha_);if(additive_)r_.destroyMesh(additive_);if(texture_)r_.destroyTexture(texture_);alpha_=additive_=texture_=0;capacity_=0;}
bool Renderer::init(size_t capacity,std::string& error){
    clear();if(!capacity||capacity>maxParticles){error="Invalid particle renderer capacity";return false;}
    auto fail=[&](const reluva::Error& e){error=e?e.message:"Invalid particle GPU handle";clear();return false;};
    auto pixels=sprite();TextureParams params;params.clamp=true;params.mipmaps=false;params.nearest=true;
    if(auto e=r_.createTexture(16,16,pixels.data(),params,texture_);e||!texture_)return fail(e);
    std::vector<Vertex> vertices(capacity*4);auto indices=quadIndices(capacity);
    if(auto e=r_.createMesh(vertices,indices,alpha_);e||!alpha_)return fail(e);
    if(auto e=r_.createMesh(vertices,indices,additive_);e||!additive_)return fail(e);
    capacity_=capacity;return true;
}
bool Renderer::update(std::span<const Particle> live,const Vec3& eye,const Vec3& forward,std::vector<DrawCall>& draws,std::string& error){
    if(!capacity_||live.size()>capacity_||!build(live,eye,forward,geometry_)){error="Invalid particle batch";return false;}
    auto submit=[&](const Batch& batch,MeshId mesh,bool additive){
        if(!batch.count)return true;
        if(auto e=r_.setMeshVertices(mesh,batch.vertices)){error=e.message;return false;}
        DrawCall d;d.mesh=mesh;d.texture=texture_;d.indexCount=uint32_t(batch.count*6);
        d.rgbSource=d.alphaSource=ColorSource::kVertex;
        d.state.cull=Cull::kNone;d.state.depthTest=true;d.state.depthWrite=false;
        d.state.src=Blend::kSrcAlpha;d.state.dst=additive?Blend::kOne:Blend::kOneMinusSrcAlpha;
        draws.push_back(d);return true;
    };
    return submit(geometry_.alpha,alpha_,false)&&submit(geometry_.additive,additive_,true);
}
bool validate(std::string& error){
    auto fail=[&](const char* why){error=why;return false;};
    Style s;s.lifetime=.5f;s.velocity={0,1,0};s.spread={.5f,.5f,.5f};s.acceleration={0,-1,0};
    Pool a(32,42),b(32,42);size_t id=0;
    if(!a.addEmitter({{0,0,-3},s,24,true},id)||!b.addEmitter({{0,0,-3},s,24,true},id))return fail("Emitter");
    for(int i=0;i<120;++i)if(!a.advance(1./120))return fail("Tick");
    for(int i=0;i<20;++i)if(!b.advance(.05))return fail("Partition");
    if(a.stats().ticks!=120||a.stats().spawned!=24||a.stats().expired!=12||a.live().size()!=b.live().size())return fail("Lifetime/rate");
    for(size_t i=0;i<a.live().size();++i)if(a.live()[i].position!=b.live()[i].position||a.live()[i].ageTicks!=b.live()[i].ageTicks)return fail("Determinism");
    if(!a.burst({0,0,-2},s,64)||a.live().size()!=32||a.stats().dropped!=44)return fail("Capacity");
    if(a.advance(-1)||a.advance(.3)||a.enable(100,true))return fail("Invalid input");
    if(!a.enable(0,false)||!a.advance(.25)||!a.advance(.25)||!a.live().empty())return fail("Drain");
    a.reset(42);if(!a.live().empty()||a.stats().spawned||a.stats().ticks)return fail("Reset");
    Style additive=s;additive.mode=Mode::additive;
    if(!a.burst({0,0,-2},s,1)||!a.burst({0,0,-5},s,1)||!a.burst({0,0,-3},additive,1)||!a.burst({0,0,2},s,1))return fail("Burst");
    Geometry g;if(!build(a.live(),{0,0,0},{0,0,-1},g)||g.alpha.count!=2||g.additive.count!=1||g.alpha.vertices[0].pos[2]!=-5||g.alpha.vertices[4].pos[2]!=-2)return fail("Sort and batch");
    if(quadIndices(32).size()!=192||sprite().size()!=1024||!build(a.live(),{0,0,0},{0,1,0},g))return fail("Geometry");
    return true;
}
}
