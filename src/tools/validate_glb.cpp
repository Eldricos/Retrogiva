// SPDX-License-Identifier: GPL-3.0-or-later
#include "world/visibility.h"
#include "assets/skinned_glb.h"
#include "game/entity_scene.h"
#include "tools/validate_combined.h"
#include "tools/validate_combat.h"
#include "tools/validate_enemy.h"
#include "graphics/particles.h"
#include "game/effects.h"
#include "audio/spatial_scene.h"
#include "game/gameplay_audio.h"
#include "tools/validate_refined.h"
#include "tools/validate_behaviour.h"
#include "tools/validate_navigation.h"
#include "world/scene_lights.h"
#include "viewer/scene_viewer.h"
#include "viewer/avatar.h"
#include "viewer/hud.h"
#include "game/save_scene.h"
#include "collision/collision_world.h"
#include "collision/bvh.h"
#include "collision/sweep.h"
#include "collision/character.h"
#include <iomanip>
#include <filesystem>
#include <fstream>
#include <iostream>
#include <charconv>
#include <cmath>
int main(int argc,char **argv){
    const std::string_view cmd=argc>1?argv[1]:"";
    if(argc==2&&cmd=="--validate-save-filesystem"){std::string error;if(!retrogiva::game::save::validateFilesystem(error)){std::cerr<<error<<'\n';return 1;}std::cout<<"SAVE FILESYSTEM PASS create=1 replace=1 reject=1 preserve=1 cleanup=1 fingerprint=1\n";return 0;}
    if(argc==2&&cmd=="--validate-save-codec"){std::string error;if(!retrogiva::game::save::validate(error)){std::cerr<<error<<'\n';return 1;}std::cout<<"SAVE CODEC PASS roundtrip=1 version=1 scene=1 malformed=1 duplicate=1 transactional=1\n";return 0;}
    if(argc==2&&cmd=="--validate-hud"){std::string error;if(!retrogiva::hud::validate(error)){std::cerr<<error<<'\n';return 1;}std::cout<<"HUD PASS layout=1 reticle=1 damage=1 reload=1 defeat=1 completion=1\n";return 0;}
    if(argc==2&&cmd=="--validate-spatial"){std::string error;if(!retrogiva::spatial::validate(error)){std::cerr<<error<<'\n';return 1;}std::cout<<"SPATIAL PASS pan=1 attenuation=1 pcm=1 lifecycle=1 capacity=1 reset=1\n";return 0;}
    if(argc==2&&cmd=="--validate-particles"){std::string error;if(!retrogiva::particles::validate(error)){std::cerr<<error<<'\n';return 1;}std::cout<<"PARTICLE PASS lifecycle=1 deterministic=1 capacity=1 sorting=1 batching=1 reset=1\n";return 0;}
    if(!((argc==3&&(cmd=="--validate-vertical-slice"||cmd=="--validate-save-scene"||cmd=="--validate-game-audio"||cmd=="--validate-audio-scene"||cmd=="--validate-effects"||cmd=="--validate-refined"||cmd=="--validate-integrated"||cmd=="--validate-behaviour"||cmd=="--inspect-navigation"||cmd=="--validate-navigation"||cmd=="--validate-enemy"||cmd=="--validate-combat"||cmd=="--validate-combined"||cmd=="--inspect-entities"||cmd=="--validate-weighted-avatar"||cmd=="--validate-avatar"||cmd=="--inspect-skin"||cmd=="--validate-glb"||cmd=="--inspect-world"||cmd=="--inspect-lightmaps"||cmd=="--inspect-lights"||cmd=="--inspect-spawn"||cmd=="--inspect-collision"))||(argc==6&&cmd=="--locate-room")||(argc==4&&cmd=="--connected-rooms")||(argc==9&&(cmd=="--visible-rooms"||cmd=="--collision-box"||cmd=="--collision-segment"))||(argc==10&&cmd=="--collision-ray")||(argc==10&&cmd=="--sweep-sphere")||(argc==13&&cmd=="--sweep-capsule")||(argc==9&&cmd=="--simulate-character"))){
        std::cerr<<"Usage: retrogiva-tool [--validate-effects|--validate-refined|--validate-integrated|--validate-behaviour|--inspect-navigation|--validate-navigation|--validate-enemy|--validate-combat|--validate-combined|--inspect-entities|--validate-weighted-avatar|--validate-avatar|--inspect-skin|--validate-glb|--inspect-world|--inspect-lightmaps|--inspect-lights|--inspect-spawn|--inspect-collision] file.glb or --locate-room file.glb x y z or --connected-rooms file.glb room_id or --visible-rooms file.glb x y z dx dy dz or --collision-box file.glb minx miny minz maxx maxy maxz or --collision-segment file.glb ax ay az bx by bz or --collision-ray file.glb x y z dx dy dz distance or --sweep-sphere file.glb x y z radius dx dy dz or --sweep-capsule file.glb ax ay az bx by bz radius dx dy dz or --simulate-character file.glb x y z inputX inputZ ticks\n";return 2;
    }
    std::ifstream in(std::filesystem::path(argv[2]),std::ios::binary|std::ios::ate);
    if(!in){std::cerr<<"Cannot open asset\n";return 1;}
    auto size=in.tellg();
    if(size<=0||size>64*1024*1024){std::cerr<<"Invalid asset size\n";return 1;}
    std::vector<uint8_t> bytes(static_cast<size_t>(size));
    in.seekg(0);if(!in.read(reinterpret_cast<char*>(bytes.data()),static_cast<std::streamsize>(bytes.size()))){std::cerr<<"Read failed\n";return 1;}
    retrogiva::assets::StaticAsset asset;std::string error;
    if(cmd=="--validate-weighted-avatar"){
        using namespace retrogiva::viewer;
        using namespace retrogiva::assets;
        using namespace reluva::gfx;
        AvatarAsset a;
        if(!loadAvatar(argv[2],a,error)){std::cerr<<error<<'\n';return 1;}
        size_t meshNode=0;
        for(size_t k=0;k<a.rig.nodes.size();++k)if(a.rig.nodes[k].skin>=0)meshNode=k;
        const auto& n=a.rig.nodes[meshNode];
        const auto& mesh=a.rig.geometry.meshes[size_t(n.mesh)];
        size_t mixed=0,moved=0,vertices=0;
        std::vector<LocalPose> local;EvaluatedPose pose;JointPalette bind,animated;
        defaultLocalPose(a.rig,local);
        if(!evaluatePose(a.rig,local,pose,error)||!buildJointPalette(a.rig,pose,meshNode,bind,error)){
            std::cerr<<error<<'\n';return 1;
        }
        for(const auto& m:bind.matrices)for(size_t j=0;j<16;++j)
            if(std::abs(m[j]-identity()[j])>.002f){std::cerr<<"Nonidentity rest palette\n";return 1;}
        if(!sampleClip(a.rig,a.walk,a.rig.clips[a.walk].duration*.25,Playback::clamp,local,error)||
           !evaluatePose(a.rig,local,pose,error)||!buildJointPalette(a.rig,pose,meshNode,animated,error)){
            std::cerr<<error<<'\n';return 1;
        }
        for(size_t p=0;p<mesh.primitives.size();++p){
            const auto& prim=mesh.primitives[p];const auto& influences=a.rig.influences[size_t(n.mesh)][p];
            if(!validSkinMesh(prim.vertices,prim.indices,influences,animated.matrices.size()))return 1;
            for(size_t i=0;i<prim.vertices.size();++i){
                ++vertices;const auto& inf=influences[i];unsigned count=0;
                Vec3 src{prim.vertices[i].pos[0],prim.vertices[i].pos[1],prim.vertices[i].pos[2]},dst{};
                for(size_t j=0;j<4;++j)if(inf.weights[j]>1e-5f){
                    ++count;auto q=transformPoint(animated.matrices[inf.joints[j]],src);
                    for(size_t k=0;k<3;++k)dst[k]+=q[k]*inf.weights[j];
                }
                if(count>1){++mixed;if(std::hypot(dst[0]-src[0],dst[1]-src[1],dst[2]-src[2])>.005f)++moved;}
            }
        }
        if(!mixed||!moved){std::cerr<<"Missing animated multi-joint vertices\n";return 1;}
        std::cout<<"WEIGHTED AVATAR PASS vertices="<<vertices<<" mixed="<<mixed<<" moved="<<moved<<" joints="<<animated.matrices.size()<<'\n';
        return 0;
    }
    if(cmd=="--validate-avatar"){
        using namespace retrogiva::viewer;
        AvatarAsset a;AvatarMotion m;
        if(!loadAvatar(argv[2],a,error)||!m.reset(a,0,error)){std::cerr<<error<<'\n';return 1;}
        retrogiva::collision::CharacterState before,after;before.grounded=after.grounded=true;
        retrogiva::collision::CharacterReport report;report.ticks=2;
        for(int i=0;i<180;++i){
            before=after;after.grounded=i<120||i>=150;
            if(i>=30&&i<120)after.feet[2]-=3.5f/60;
            if(!m.update(before,after,report,1./60,error)){std::cerr<<error<<'\n';return 1;}
            retrogiva::assets::EvaluatedPose pose;
            if(!retrogiva::assets::evaluatePose(a.rig,m.animation().pose(),pose,error)){std::cerr<<error<<'\n';return 1;}
            for(size_t k=0;k<a.rig.nodes.size();++k)if(a.rig.nodes[k].skin>=0){
                retrogiva::assets::JointPalette p;
                if(!retrogiva::assets::buildJointPalette(a.rig,pose,k,p,error)||!reluva::gfx::validSkinPalette(p.matrices,p.matrices.size())){std::cerr<<"Invalid avatar palette "<<error<<'\n';return 1;}
            }
            auto expected=i>=120&&i<150?Motion::air:i>=30&&i<120?Motion::walk:Motion::idle;
            if(m.motion()!=expected){std::cerr<<"Unexpected motion state\n";return 1;}
        }
        std::cout<<"AVATAR PASS frames=180 clips="<<a.rig.clips.size()<<'\n';return 0;
    }
    if(cmd=="--inspect-skin"){
        retrogiva::assets::SkinnedAsset skin;
        if(!retrogiva::assets::importSkinnedGlb(bytes,skin,error)){std::cerr<<error<<'\n';return 1;}
        std::cout<<"SKIN PASS skins="<<skin.skins.size()<<" nodes="<<skin.nodes.size()<<" meshes="<<skin.geometry.meshes.size()<<'\n';
        for(size_t i=0;i<skin.skins.size();++i)std::cout<<"SKIN index="<<i<<" joints="<<skin.skins[i].joints.size()<<'\n';
        for(size_t i=0;i<skin.clips.size();++i)std::cout<<"CLIP index="<<i<<" name="<<skin.clips[i].name<<" duration="<<skin.clips[i].duration<<" channels="<<skin.clips[i].channels.size()<<'\n';
        return 0;
    }
    if(!retrogiva::assets::importStaticAsset(bytes,asset,error)){std::cerr<<error<<'\n';return 1;}
    if(cmd=="--validate-save-scene"){if(!retrogiva::game::save::validateScene(asset.scene,error)){std::cerr<<error<<'\n';return 1;}std::cout<<"SAVE SCENE PASS restore=1 health=1 weapon=1 collision=1 rejection=1\n";return 0;}
    if(cmd=="--validate-game-audio"){if(!retrogiva::game::validateGameplayAudio(asset.scene,error)){std::cerr<<error<<'\n';return 1;}std::cout<<"GAME AUDIO PASS resources=15 events=1 loops=1 pcm=1 capacity=1 reset=1\n";return 0;}
    if(cmd=="--validate-audio-scene"){std::vector<retrogiva::spatial::Authored> sources;if(!retrogiva::spatial::import(asset.scene,sources,error)||sources.size()!=2||sources[0].preset==sources[1].preset){std::cerr<<"Audio scene: "<<error<<'\n';return 1;}std::cout<<"AUDIO SCENE PASS emitters=2 presets=2\n";return 0;}
    if(cmd=="--validate-effects"){if(!retrogiva::game::validateEffects(asset.scene,error)){std::cerr<<error<<'\n';return 1;}std::cout<<"EFFECTS PASS emitters=1 world=1 target=1 miss=1 enemy=1 death=1 duplicate=1 capacity=1 reset=1\n";return 0;}
    if(cmd=="--validate-refined"){if(!retrogiva::tools::validateRefined(asset.scene,std::filesystem::path(argv[2]).parent_path()/"automaton-refined.glb",error)){std::cerr<<error<<'\n';return 1;}return 0;}
    if(cmd=="--validate-behaviour"){if(!retrogiva::tools::validateBehaviour(asset.scene,error)){std::cerr<<error<<'\n';return 1;}return 0;}
    if(cmd=="--inspect-navigation"||cmd=="--validate-navigation"){if(!retrogiva::tools::inspectNavigation(asset.scene,cmd=="--validate-navigation",error)){std::cerr<<error<<'\n';return 1;}return 0;}
    if(cmd=="--validate-enemy"){if(!retrogiva::tools::validateEnemy(asset.scene,std::filesystem::path(argv[2]).parent_path()/"automaton.glb",error)){std::cerr<<error<<'\n';return 1;}return 0;}
    if(cmd=="--validate-combat"){if(!retrogiva::tools::validateCombat(asset.scene,error)){std::cerr<<error<<'\n';return 1;}return 0;}
    if(cmd=="--validate-vertical-slice"){if(!retrogiva::tools::validateCombined(asset,error,true,true)){std::cerr<<error<<'\n';return 1;}return 0;}
    if(cmd=="--validate-integrated"){if(!retrogiva::tools::validateCombined(asset,error,true)){std::cerr<<error<<'\n';return 1;}return 0;}
    if(cmd=="--validate-combined"){if(!retrogiva::tools::validateCombined(asset,error)){std::cerr<<error<<'\n';return 1;}return 0;}
    if(cmd=="--inspect-entities"){
        using namespace retrogiva::game;
        std::unique_ptr<EntityScene> entities;
        if(!importEntities(asset.scene,entities,error)){std::cerr<<error<<'\n';return 1;}
        std::cout<<"ENTITIES PASS count="<<entities->registry.size()<<'\n';
        for(const auto& b:entities->bindings){
            const auto& e=*entities->registry.get(b.entity);
            std::cout<<"ENTITY id="<<e.spec.name<<" kind="<<kindName(e.spec.kind)<<" node="<<b.node
                <<" visible="<<b.visible<<" enabled="<<e.spec.enabled;
            if(b.target)std::cout<<" target="<<entities->registry.get(b.target)->spec.name;
            if(b.roomNode)std::cout<<" room="<<asset.scene.nodes[*b.roomNode].metadata.id;
            if(!b.key.empty())std::cout<<" key="<<b.key;
            if(!b.resource.empty())std::cout<<" resource="<<b.resource;
            std::cout<<'\n';
        }
        return 0;
    }
    if(cmd=="--simulate-character"){
        using namespace retrogiva::collision;
        CollisionWorld world;Bvh bvh;
        if(!build(asset.scene,world,error)||!bvh.build(world,error)){std::cerr<<error<<'\n';return 1;}
        float v[5]{};
        for(int i=0;i<5;++i){
            std::string_view s=argv[i+3];auto [end,ec]=std::from_chars(s.data(),s.data()+s.size(),v[i]);
            if(ec!=std::errc{}||end!=s.data()+s.size()||!std::isfinite(v[i])){std::cerr<<"Invalid character input\n";return 2;}
        }
        unsigned ticks=0;std::string_view str=argv[8];auto [end,ec]=std::from_chars(str.data(),str.data()+str.size(),ticks);
        if(ec!=std::errc{}||end!=str.data()+str.size()||ticks>3600){std::cerr<<"Invalid tick count\n";return 2;}
        CharacterController player;if(!player.reset({}, {v[0],v[1],v[2]})){std::cerr<<"Invalid spawn\n";return 2;}
        for(unsigned i=0;i<ticks;++i){
            CharacterReport report;if(!player.advance(bvh,{v[3],v[4]},characterTick,&report)||report.stuck){std::cerr<<"Character simulation blocked by unresolved penetration\n";return 1;}
        }
        const auto& s=player.state();
        std::cout<<std::fixed<<std::setprecision(5)<<"CHARACTER PASS ticks="<<ticks<<" grounded="<<s.grounded
            <<" feet="<<s.feet[0]<<","<<s.feet[1]<<","<<s.feet[2]<<" vertical="<<s.verticalVelocity<<'\n';return 0;
    }
    if(cmd=="--sweep-sphere"||cmd=="--sweep-capsule"){
        using namespace retrogiva::collision;
        CollisionWorld world;Bvh bvh;
        if(!build(asset.scene,world,error)||!bvh.build(world,error)){std::cerr<<error<<'\n';return 1;}
        float values[10]{};
        for(int i=3;i<argc;++i){
            std::string_view s=argv[i];auto [end,ec]=std::from_chars(s.data(),s.data()+s.size(),values[i-3]);
            if(ec!=std::errc{}||end!=s.data()+s.size()||!std::isfinite(values[i-3])){std::cerr<<"Invalid sweep coordinate\n";return 2;}
        }
        bool capsule=cmd=="--sweep-capsule";int r=capsule?6:3;
        Vec3 a{values[0],values[1],values[2]},b=capsule?Vec3{values[3],values[4],values[5]}:a;
        std::optional<SweepHit> h;SweepStats stats;
        if(!sweep(bvh,{a,b,values[r]},{values[r+1],values[r+2],values[r+3]},h,&stats)){std::cerr<<"Invalid sweep\n";return 2;}
        if(h)std::cout<<std::fixed<<std::setprecision(5)<<"SWEEP HIT source="<<world.sources[h->source].id<<" triangle="<<h->triangle<<" fraction="<<h->fraction
            <<" initial="<<h->initialOverlap<<" conservative="<<h->conservative<<" separation="<<h->separation
            <<" point="<<h->point[0]<<","<<h->point[1]<<","<<h->point[2]<<" normal="<<h->normal[0]<<","<<h->normal[1]<<","<<h->normal[2]<<'\n';
        else std::cout<<"SWEEP MISS\n";
        std::cout<<"SWEEP candidates="<<stats.candidates<<" iterations="<<stats.iterations<<" visited="<<stats.broadPhase.visitedNodes<<'\n';return 0;
    }
    if(cmd=="--collision-box"||cmd=="--collision-segment"||cmd=="--collision-ray"){
        using namespace retrogiva::collision;
        CollisionWorld world;Bvh bvh;
        if(!build(asset.scene,world,error)||!bvh.build(world,error)){std::cerr<<error<<'\n';return 1;}
        Vec3 a{},b{};double limit=0;
        for(int i=0;i<6;++i){
            std::string_view s=argv[i+3];float& v=i<3?a[i]:b[i-3];
            auto [end,ec]=std::from_chars(s.data(),s.data()+s.size(),v);
            if(ec!=std::errc{}||end!=s.data()+s.size()||!std::isfinite(v)){std::cerr<<"Invalid query coordinate\n";return 2;}
        }
        if(cmd=="--collision-ray"){
            std::string_view s=argv[9];auto [end,ec]=std::from_chars(s.data(),s.data()+s.size(),limit);
            if(ec!=std::errc{}||end!=s.data()+s.size()||!std::isfinite(limit)){std::cerr<<"Invalid ray distance\n";return 2;}
        }
        QueryStats stats;
        if(cmd=="--collision-box"){
            std::vector<size_t> ids;if(!bvh.overlap({a,b},ids,&stats)){std::cerr<<"Invalid box\n";return 2;}
            std::cout<<"BOX PASS candidates="<<ids.size()<<'\n';
            for(auto id:ids)std::cout<<"CANDIDATE triangle="<<id<<" source="<<world.sources[bvh.triangle(id)->source].id<<'\n';
        }else{
            std::optional<RayHit> h;
            bool ok=cmd=="--collision-ray"?bvh.raycast(a,b,limit,h,&stats):bvh.segment(a,b,h,&stats);
            if(!ok){std::cerr<<"Invalid ray or segment\n";return 2;}
            if(h)std::cout<<std::fixed<<std::setprecision(5)<<"HIT source="<<world.sources[h->source].id<<" triangle="<<h->triangle<<" distance="<<h->distance
                <<" position="<<h->position[0]<<","<<h->position[1]<<","<<h->position[2]<<" normal="<<h->normal[0]<<","<<h->normal[1]<<","<<h->normal[2]<<'\n';
            else std::cout<<"MISS\n";
        }
        std::cout<<"BVH nodes="<<bvh.nodeCount()<<" visited="<<stats.visitedNodes<<" tested="<<stats.testedTriangles<<'\n';return 0;
    }
    if(cmd=="--inspect-collision"){
        retrogiva::collision::CollisionWorld world;
        if(!retrogiva::collision::build(asset.scene,world,error)){std::cerr<<error<<'\n';return 1;}
        std::cout<<"COLLISION PASS sources="<<world.sources.size()<<" triangles="<<world.triangles.size()<<'\n';
        for(const auto &s:world.sources)std::cout<<"COLLIDER id="<<s.id<<" room="<<(s.room.empty()?"global":s.room)
            <<" triangles="<<s.triangleCount<<'\n';
        return 0;
    }
    if(cmd=="--inspect-spawn"){
        retrogiva::world::IndoorWorld world;
        if(!retrogiva::world::build(asset.scene,world,error)){std::cerr<<error<<'\n';return 1;}
        auto cam=retrogiva::viewer::cameraFor(asset.scene);auto dir=cam.forward();
        auto room=world.locate(cam.eye);auto selected=retrogiva::viewer::selectNodes(asset.scene,world,room,cam,4.f/3,true);
        std::cout<<std::fixed<<std::setprecision(5)<<"SPAWN eye="<<cam.eye[0]<<","<<cam.eye[1]<<","<<cam.eye[2]<<" dir="<<dir[0]<<","<<dir[1]<<","<<dir[2]<<'\n';
        std::cout<<"SPAWN VISIBLE "<<(selected.rooms.unrestricted?"fallback":"restricted")<<" nodes="<<selected.nodes;
        for(auto id:selected.rooms.rooms)std::cout<<" "<<world.find(id)->name;
        std::cout<<'\n';return 0;
    }
    if(cmd=="--inspect-lights"){
        retrogiva::world::IndoorWorld world;
        if(!retrogiva::world::build(asset.scene,world,error)){std::cerr<<error<<'\n';return 1;}
        auto lights=retrogiva::world::sceneLights(asset.scene,world);
        std::cout<<"LIGHTS PASS count="<<lights.size()<<'\n';
        for(const auto &l:lights)std::cout<<"LIGHT id="<<l.name<<" room="<<(world.find(l.room)?world.find(l.room)->name:"global")
            <<" radius="<<l.value.radius<<" intensity="<<l.value.intensity<<" rgb="<<l.value.color[0]<<","<<l.value.color[1]<<","<<l.value.color[2]<<'\n';
        return 0;
    }
    if(cmd=="--inspect-lightmaps"){
        for(size_t i=0;i<asset.surfaces.materials.size();++i){
            const auto &m=asset.surfaces.materials[i];if(m.lightmapTexture<0)continue;
            const auto &im=asset.surfaces.images[asset.surfaces.textures[size_t(m.lightmapTexture)].image];
            std::cout<<"LIGHTMAP material="<<m.value.name<<" width="<<im.w<<" height="<<im.h;
            // Small diagnostic textures only: print exact decoded bytes in row order.
            if(im.w<=4&&im.h<=4){std::cout<<" rgb=";for(size_t k=0;k<im.rgba.size();k+=4){
                if(k)std::cout<<";";std::cout<<unsigned(im.rgba[k])<<","<<unsigned(im.rgba[k+1])<<","<<unsigned(im.rgba[k+2]);}}
            std::cout<<'\n';
        }return 0;
    }
    if(cmd=="--inspect-world"||cmd=="--locate-room"||cmd=="--connected-rooms"||cmd=="--visible-rooms"){
        retrogiva::world::IndoorWorld world;
        if(!retrogiva::world::build(asset.scene,world,error)){std::cerr<<error<<'\n';return 1;}
        if(cmd=="--visible-rooms"){
            reluva::gfx::Vec3 eye{},direction{};
            for(int i=0;i<6;++i){
                std::string_view str=argv[i+3];float &v=i<3?eye[i]:direction[i-3];
                auto [end,ec]=std::from_chars(str.data(),str.data()+str.size(),v);
                if(ec!=std::errc{}||end!=str.data()+str.size()||!std::isfinite(v)){std::cerr<<"Invalid view coordinate\n";return 2;}
            }
            if(std::hypot(direction[0],direction[2])<1e-6){std::cerr<<"Invalid horizontal view direction\n";return 2;}
            auto vp=reluva::gfx::multiply(reluva::gfx::perspective(1.0471975512f,4.f/3,.05f,1000),reluva::gfx::lookAlong(eye,direction,{0,1,0}));
            auto vis=retrogiva::world::visibleRooms(world,world.locate(eye),eye,vp);
            std::cout<<"VISIBLE "<<(vis.unrestricted?"fallback":"restricted");for(auto id:vis.rooms)std::cout<<" "<<world.find(id)->name;
            std::cout<<'\n';return 0;
        }
        if(cmd=="--connected-rooms"){
            auto start=world.find(argv[3]);if(!start){std::cerr<<"Unknown room\n";return 2;}
            std::cout<<"CONNECTED";for(auto id:world.connected(start))std::cout<<" "<<world.find(id)->name;
            std::cout<<'\n';return 0;
        }
        if(cmd=="--locate-room"){
            reluva::gfx::Vec3 p{};
            for(int i=0;i<3;++i){
                std::string_view str=argv[i+3];
                auto [end,ec]=std::from_chars(str.data(),str.data()+str.size(),p[i]);
                if(ec!=std::errc{}||end!=str.data()+str.size()||!std::isfinite(p[i])){std::cerr<<"Invalid room query coordinate\n";return 2;}
            }
            const auto *room=world.find(world.locate(p));
            std::cout<<"ROOM AT "<<(room?room->name:"outside")<<'\n';return 0;
        }
        std::cout<<"WORLD PASS rooms="<<world.rooms.size()<<" portals="<<world.portalNodes.size()
                 <<" unassignedObjects="<<world.unassignedObjects.size()<<" unassignedRender="<<world.unassignedRenderNodes.size()<<'\n';
        for(const auto &p:world.portals)std::cout<<"PORTAL "<<p.id<<" id="<<p.name<<" from="<<world.find(p.from)->name<<" to="<<world.find(p.to)->name<<" vertices="<<p.polygon.size()<<" open="<<p.open<<'\n';
        for(const auto &r:world.rooms)std::cout<<"ROOM "<<r.id<<" id="<<r.name<<" node="<<r.node<<" objects="<<r.objects.size()<<" render="<<r.renderNodes.size()<<'\n';
        return 0;
    }
    for(const auto &w:asset.surfaces.warnings)std::cout<<"WARNING "<<w<<'\n';
    std::cout<<"GLB PASS meshes="<<asset.scene.geometry.meshes.size()<<" nodes="<<asset.scene.nodes.size()
             <<" objects="<<asset.scene.objects.size()<<" visible="<<asset.scene.renderInstances.size()
             <<" materials="<<asset.surfaces.materials.size()<<" images="<<asset.surfaces.images.size()<<'\n';
    return 0;
}
