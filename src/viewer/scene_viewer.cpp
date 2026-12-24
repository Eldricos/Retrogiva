// SPDX-License-Identifier: GPL-3.0-or-later
#include "viewer/scene_viewer.h"
#include <algorithm>
#include <cmath>
#include <fstream>
#include <chrono>
namespace retrogiva::viewer {
bool load(const std::filesystem::path &path,assets::StaticAsset &asset,std::string &error){
    asset={};error.clear();
    std::ifstream in(path,std::ios::binary|std::ios::ate);
    if(!in){error="Cannot open GLB";return false;}
    auto size=in.tellg();
    if(size<=0||size>64*1024*1024){error="Invalid GLB size";return false;}
    std::vector<uint8_t> bytes(static_cast<size_t>(size));
    in.seekg(0);
    if(!in.read(reinterpret_cast<char*>(bytes.data()),static_cast<std::streamsize>(bytes.size()))){error="GLB read failed";return false;}
    return assets::importStaticAsset(bytes,asset,error);
}
Vec3 Camera::forward()const{return {std::sin(yaw)*std::cos(pitch),std::sin(pitch),-std::cos(yaw)*std::cos(pitch)};}
void Camera::reset(){eye=home;yaw=homeYaw;pitch=homePitch;}
void Camera::turn(float x,float y){yaw=std::remainder(yaw+x,6.28318530718f);pitch=std::clamp(pitch+y,-1.45f,1.45f);}
void Camera::move(float f,float s,float vertical,float seconds){
    float len=std::max(1.f,std::sqrt(f*f+s*s+vertical*vertical));
    float step=speed*std::clamp(seconds,0.f,.1f)/len;
    auto dir=forward();
    for(int k=0;k<3;++k)eye[k]+=dir[k]*f*step;
    eye[0]+=std::cos(yaw)*s*step;eye[2]+=std::sin(yaw)*s*step;eye[1]+=vertical*step;
}
Mat4 Camera::viewProjection(float aspect)const{return multiply(perspective(1.0471975512f,aspect,.05f,farPlane),lookAlong(eye,forward(),{0,1,0}));}
Camera cameraFor(const assets::StaticScene &s){
    Camera c;
    Vec3 lo{},hi{};bool bounds=false;
    for(auto k:s.renderInstances){
        const auto &n=s.nodes[k];if(!n.hasBounds)continue;
        if(!bounds){lo=n.minimum;hi=n.maximum;bounds=true;}
        else for(int i=0;i<3;++i){lo[i]=std::min(lo[i],n.minimum[i]);hi[i]=std::max(hi[i],n.maximum[i]);}
    }
    float span=1;
    if(bounds){
        for(int i=0;i<3;++i){c.home[i]=lo[i]*.5f+hi[i]*.5f;span=std::max(span,hi[i]-lo[i]);}
        c.home[2]+=span*1.5f;
    }else c.home={0,1.6f,4};
    c.farPlane=std::clamp(span*12.f,100.f,100000.f);
    c.speed=std::clamp(span*.25f,1.f,100.f);
    for(auto k:s.objects){
        const auto &n=s.nodes[k];
        if(n.metadata.kind!=assets::ObjectKind::player_spawn)continue;
        c.home={n.world[12],n.world[13],n.world[14]};
        Vec3 f{-n.world[8],-n.world[9],-n.world[10]};
        float len=std::hypot(f[0],f[1],f[2]);
        if(std::isfinite(len)&&len>0){
            c.homeYaw=std::atan2(f[0],-f[2]);c.homePitch=std::clamp(std::asin(std::clamp(f[1]/len,-1.f,1.f)),-1.45f,1.45f);
        }
        break;
    }
    c.reset();return c;
}
static bool containedInRoom(const assets::StaticScene& s,const world::IndoorWorld& w,size_t k){
    const auto& n=s.nodes[k];
    auto id=k<w.nodeRooms.size()?w.nodeRooms[k]:world::noRoom;
    const auto* r=w.find(id);
    if(!r||!n.hasBounds)return false;
    for(unsigned c=0;c<8;++c){
        Vec3 p{};for(int j=0;j<3;++j)p[j]=(c&(1u<<j))?n.maximum[j]:n.minimum[j];
        if(!r->boundary.contains(p,.02))return false;
    }
    return true;
}
StaticContainment::StaticContainment(const assets::StaticScene& s,const world::IndoorWorld& w)
    :scene_(&s),world_(&w),contained_(s.nodes.size(),0){
    for(auto k:s.renderInstances)if(k<s.nodes.size())contained_[k]=uint8_t(containedInRoom(s,w,k));
}
bool StaticContainment::matches(const assets::StaticScene& s,const world::IndoorWorld& w)const{
    return scene_==&s&&world_==&w&&contained_.size()==s.nodes.size();
}
NodeVisibility selectNodes(const assets::StaticScene &s,const world::IndoorWorld &w,world::RoomId current,const Camera &cam,float aspect,bool optimize,bool movingMechanisms,const StaticContainment* cache){
    NodeVisibility out;out.nodes=s.renderInstances.size();
    if(!optimize)return out;
    auto vp=cam.viewProjection(aspect);out.rooms=world::visibleRooms(w,current,cam.eye,vp);
    if(out.rooms.unrestricted)return out;
    const bool cached=cache&&cache->matches(s,w);
    const world::PreparedFrustum frustum(vp);
    out.mask.assign(s.nodes.size(),1);out.nodes=0;
    for(auto k:s.renderInstances){
        const auto &n=s.nodes[k];
        if(movingMechanisms&&(n.metadata.kind==assets::ObjectKind::door||n.metadata.kind==assets::ObjectKind::elevator)){++out.nodes;continue;}
        auto id=k<w.nodeRooms.size()?w.nodeRooms[k]:world::noRoom;
        const bool contained=cached?cache->contains(k):containedInRoom(s,w,k);
        if(contained)out.mask[k]=uint8_t(out.rooms.includes(id)&&frustum.intersects(n.minimum,n.maximum));
        if(out.mask[k])++out.nodes;
    }
    return out;
}
float indicatorFactor(std::string_view id,std::span<const world::SceneLight> lights,float seconds){
    // M4 diagnostic convention only: exact named indicator/light pairs.
    // No material mutation or global animation state.
    std::string_view source;
    if(id=="engineering_indicator")source="engineering_light";
    else if(id=="boiler_indicator")source="boiler_light";
    else if(id=="security_indicator")source="security_light";
    else return 1;
    for(const auto &l:lights)if(l.name==source)return world::lightFactor(l,seconds);
    return 1;
}
void Resources::clear(){
    items_.clear();cacheTemplateBytes_=0;
    for(auto id:ownedMeshes_)r_.destroyMesh(id);
    for(auto id:ownedTextures_)r_.destroyTexture(id);
    ownedMeshes_.clear();ownedTextures_.clear();
}
bool Resources::upload(const assets::StaticAsset &a,std::string &error){
    clear();error.clear();
    auto fail=[&](std::string e){error=std::move(e);clear();return false;};
    std::vector<TextureId> textures(a.surfaces.textures.size(),0);
    std::vector<material::Material> materials(a.surfaces.materials.size());
    // Only upload resources referenced by visible geometry.
    std::vector<bool> usedMaterial(materials.size(),false),usedTexture(textures.size(),false);
    bool fallback=false;
    for(auto k:a.scene.renderInstances){
        if(k>=a.scene.nodes.size())return fail("Invalid render node");
        const auto &n=a.scene.nodes[k];
        if(n.mesh<0||size_t(n.mesh)>=a.scene.geometry.meshes.size())return fail("Invalid render mesh");
        for(const auto &p:a.scene.geometry.meshes[size_t(n.mesh)].primitives){
            if(p.material==-1)fallback=true;
            else if(p.material<0||size_t(p.material)>=materials.size())return fail("Invalid material index");
            else usedMaterial[size_t(p.material)]=true;
        }
    }
    auto mark=[&](const assets::ImportedMaterial &m){
        for(int id:{m.baseTexture,m.emissiveTexture,m.lightmapTexture}){
            if(id==-1)continue;if(id<0||size_t(id)>=textures.size())return false;usedTexture[size_t(id)]=true;
        }return true;
    };
    for(size_t i=0;i<materials.size();++i)if(usedMaterial[i]&&!mark(a.surfaces.materials[i]))return fail("Invalid texture slot");
    if(fallback&&!mark(a.surfaces.fallback))return fail("Invalid fallback texture");
    // Cache identical image/sampler pairs, including separately authored texture slots.
    auto same=[](const TextureParams &x,const TextureParams &y){return x.clamp==y.clamp&&x.mipmaps==y.mipmaps&&x.nearest==y.nearest&&x.mipNearest==y.mipNearest&&x.anisotropic==y.anisotropic;};
    for(size_t i=0;i<textures.size();++i)if(usedTexture[i]){
        const auto &t=a.surfaces.textures[i];
        if(t.image<0||size_t(t.image)>=a.surfaces.images.size())return fail("Invalid image index");
        for(size_t j=0;j<i;++j)if(textures[j]&&a.surfaces.textures[j].image==t.image&&same(a.surfaces.textures[j].sampler,t.sampler)){textures[i]=textures[j];break;}
        if(textures[i])continue;
        const auto &im=a.surfaces.images[size_t(t.image)];
        if(im.w<=0||im.h<=0||im.w>4096||im.h>4096||im.rgba.size()!=size_t(im.w)*size_t(im.h)*4)return fail("Invalid image dimensions");
        TextureId id=0;auto e=r_.createTexture(im.w,im.h,im.rgba.data(),t.sampler,id);
        if(id)ownedTextures_.push_back(id);
        if(e||!id)return fail(e?e.message:"Texture upload returned zero");
        textures[i]=id;
    }
    for(size_t i=0;i<materials.size();++i)if(usedMaterial[i]&&!assets::bindMaterial(a.surfaces,int(i),textures,materials[i]))return fail("Material binding failed");
    material::Material defaultMaterial;
    if(fallback&&!assets::bindMaterial(a.surfaces,-1,textures,defaultMaterial))return fail("Fallback binding failed");
    std::vector<std::vector<MeshId>> meshes(a.scene.geometry.meshes.size());
    for(auto k:a.scene.renderInstances){
        const auto &n=a.scene.nodes[k];size_t index=size_t(n.mesh);
        const auto &mesh=a.scene.geometry.meshes[index];auto &ids=meshes[index];
        if(ids.empty())ids.resize(mesh.primitives.size(),0);
        for(size_t i=0;i<mesh.primitives.size();++i){
            const auto &p=mesh.primitives[i];
            if(p.indices.empty()||p.indices.size()>3000000||p.indices.size()%3||p.vertices.empty())return fail("Invalid primitive");
            if(!ids[i]){
                MeshId id=0;auto e=r_.createMesh(p.vertices,p.indices,id);
                if(id)ownedMeshes_.push_back(id);
                if(e||!id)return fail(e?e.message:"Mesh upload returned zero");
                ids[i]=id;
            }
            Item item;item.node=k;item.id=n.metadata.id;item.lo=n.minimum;item.hi=n.maximum;item.bounds=n.hasBounds;item.material=p.material<0?defaultMaterial:materials[size_t(p.material)];
            auto &inst=item.instance;inst.mesh=ids[i];inst.indexCount=uint32_t(p.indices.size());inst.model=n.world;inst.mirrored=n.mirrored;
            Vec3 center{};for(int j=0;j<3;++j)center[j]=p.minimum[j]*.5f+p.maximum[j]*.5f;
            inst.center=transformPoint(n.world,center);
            items_.push_back(std::move(item));
        }
    }
    if(items_.empty())return fail("Scene contains no visible mesh primitives");
    return true;
}
std::vector<DrawCall> Resources::draws(const Vec3 &eye,const Vec3 &forward,float seconds,const material::Fog &fog,bool lightmaps,bool cull,std::span<const uint8_t> visibleNodes,std::span<const world::SceneLight> lights,const world::IndoorWorld *indoor,size_t *activeLights,std::span<const Vec3> nodeOffsets,SceneDrawTiming* timing,bool cacheMaterials)const{
    using Clock=std::chrono::steady_clock;
    using Millis=std::chrono::duration<double,std::milli>;
    if(timing)*timing={};
    material::Queue q;if(activeLights)*activeLights=0;
    size_t visibleItems=0;
    for(const auto& i:items_)if(i.node>=visibleNodes.size()||visibleNodes[i.node])++visibleItems;
    q.reserve(visibleItems,visibleItems*2);
    for(const auto &i:items_){
        if(i.node<visibleNodes.size()&&!visibleNodes[i.node])continue;
        const auto materialStart=timing?Clock::now():Clock::time_point{};
        auto instance=i.instance;auto lo=i.lo,hi=i.hi;
        if(i.node<nodeOffsets.size())for(int j=0;j<3;++j){float x=nodeOffsets[i.node][j];instance.model[12+j]+=x;instance.center[j]+=x;lo[j]+=x;hi[j]+=x;}
        auto m=i.material;if(!lightmaps)m.lightmap=0;if(!cull)m.doubleSided=true;
        const auto lightStart=timing?Clock::now():Clock::time_point{};
        if(!lights.empty()&&i.bounds&&m.lighting!=material::Lighting::unlit&&m.surface==material::SurfaceMode::opaque){
            auto room=indoor&&i.node<indoor->nodeRooms.size()?indoor->nodeRooms[i.node]:world::noRoom;
            m.lights=world::lightsFor(lights,room,lo,hi,seconds);
            m.additiveLocalLights=!m.lights.empty();
            if(activeLights)*activeLights=std::max(*activeLights,m.lights.size());
        }
        if(m.emissive)m.emission*=indicatorFactor(i.id,lights,seconds);
        const auto lightEnd=timing?Clock::now():Clock::time_point{};
        // Only cache invariant groups. Light selection above remains live,
        // including lights entering/leaving an object's bounds. Emissive
        // modulation and UV animation always use the reference generator.
        const bool unchangedTransform=instance.model==i.instance.model&&instance.center==i.instance.center;
        const bool eligible=(cacheMaterials||timing)&&unchangedTransform&&std::isfinite(seconds)&&
            !m.emissive&&!m.animatedEmission&&m.lighting!=material::Lighting::local&&
            m.lights.empty()&&!m.additiveLocalLights&&m.uvSpin==0&&m.uvScroll[0]==0&&m.uvScroll[1]==0;
        if(timing){++timing->cacheVisible;if(eligible)++timing->cacheEligible;}
        if(cacheMaterials&&eligible){
            auto& cache=i.cache;
            const bool sameFog=cache.fog.color==fog.color&&cache.fog.nearDistance==fog.nearDistance&&
                cache.fog.farDistance==fog.farDistance&&cache.fog.density==fog.density;
            if(!cache.ready||cache.lightmaps!=lightmaps||cache.cull!=cull||!sameFog){
                const auto oldBytes=cache.passes.capacity()*sizeof(DrawCall);
                cache.passes=material::passes(m,instance,0,fog);
                cacheTemplateBytes_-=oldBytes;
                cacheTemplateBytes_+=cache.passes.capacity()*sizeof(DrawCall);
                if(timing)++timing->cacheRebuilds;
                cache.fog=fog;cache.lightmaps=lightmaps;cache.cull=cull;cache.ready=true;
            }else if(timing)++timing->cacheHits;
            q.addPrepared(m.surface,instance.center,cache.passes,seconds);
        }else {if(timing)++timing->cacheFallbacks;q.add(m,instance,seconds,fog);}
        if(timing){
            const auto materialEnd=Clock::now();
            timing->lightingMs+=Millis(lightEnd-lightStart).count();
            timing->materialMs+=Millis(lightStart-materialStart).count()+Millis(materialEnd-lightEnd).count();
        }
    }
    const auto orderStart=timing?Clock::now():Clock::time_point{};
    auto ordered=q.ordered(eye,forward);
    if(timing){timing->orderingMs=Millis(Clock::now()-orderStart).count();timing->cacheTemplateBytes=cacheTemplateBytes_;}
    return ordered;
}
}
