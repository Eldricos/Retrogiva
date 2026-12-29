// SPDX-License-Identifier: GPL-3.0-or-later
#include "viewer/scene_viewer.h"
#include "viewer/avatar.h"
#include "viewer/enemy.h"
#include "graphics/particles.h"
#include "game/effects.h"
#include "audio/spatial_scene.h"
#include "game/gameplay_audio.h"
#include "viewer/hud.h"
#include "game/save_scene.h"
#include <atomic>
#include "navigation/navmesh.h"
#include "navigation/follower.h"
#include "game/interaction.h"
#include "game/doors.h"
#include "game/inventory.h"
#include "game/triggers.h"
#include "game/health.h"
#include "game/weapon.h"
#include "game/combat.h"
#include "game/enemy_brain.h"
#include "game/aim.h"
#include "collision/character.h"
#include "collision/camera.h"
#include <cmath>
#include "world/indoor_world.h"
#include "backends/platform/sdl3/sdl_system.h"
#include "graphics/render_config.h"
#include "graphics/font.h"
#include <algorithm>
#include <iostream>
#include <chrono>
#include <iomanip>
namespace retrogiva::viewer {
int run(const std::filesystem::path &path,bool walkMode,const std::filesystem::path& avatarPath,bool gameplay,bool particleDiagnostic,bool audioDiagnostic,const benchmark::Options* bench){
    assets::StaticAsset a;std::string error;
    if(!load(path,a,error)){std::cerr<<error<<'\n';return 1;}
    const bool effectsScene=gameplay&&std::any_of(a.scene.nodes.begin(),a.scene.nodes.end(),[](const auto& n){return n.active&&n.metadata.kind==assets::ObjectKind::particle_emitter;});
    std::vector<spatial::Authored> audioSources;
    if(audioDiagnostic&&(!spatial::import(a.scene,audioSources,error)||audioSources.empty())){std::cerr<<"SPATIAL ERROR "<<error<<'\n';return 1;}
    std::vector<game::AmbientSound> gameplaySources;
    if(gameplay&&!game::importAudio(a.scene,gameplaySources,error)){std::cerr<<error<<'\n';return 1;}
    const bool gameplaySound=gameplay&&!gameplaySources.empty();
    game::Effects effects;
    std::unique_ptr<game::EntityScene> entities;
    game::EntityId actor;
    game::Inventory inventory;
    game::Health health;
    game::PulseWeapon weapon;
    game::Combat combat;
    navigation::NavMesh nav;
    if(gameplay){
        if(!nav.build(a.scene,error)){std::cerr<<"NAVIGATION ERROR "<<error<<'\n';return 1;}
        std::cout<<"NAVIGATION PASS sources="<<nav.sources()<<" triangles="<<nav.triangles().size()<<" links="<<nav.links()<<" components="<<nav.components()<<'\n';
        if(!walkMode||!importEntities(a.scene,entities,error)){std::cerr<<"ENTITY ERROR "<<error<<'\n';return 1;}
        auto players=entities->registry.snapshot(game::EntityKind::player);
        if(players.size()!=1){std::cerr<<"Gameplay requires exactly one player spawn\n";return 1;}
        actor=players.front();
        if(!health.initialize(entities->registry)){std::cerr<<"Health initialization failed\n";return 1;}
        if(!combat.initialize(*entities,error)){std::cerr<<error<<'\n';return 1;}
        if(!weapon.initialize(entities->registry,actor,health)){std::cerr<<"Weapon initialization failed\n";return 1;}
        if(!inventory.initialize(*entities,actor)){std::cerr<<"Inventory initialization failed\n";return 1;}
        std::cout<<"GAMEPLAY PASS entities="<<entities->registry.size()<<'\n';
    }
    std::string saveScene,saveError;
    const bool saveAvailable=gameplay&&game::save::fingerprint(path,saveScene,saveError);
    const auto savePath=std::filesystem::path("retrogiva-quicksave.rgs");
    if(gameplay&&!saveAvailable)std::cerr<<"SAVE UNAVAILABLE "<<saveError<<'\n';
    bool completed=false;
    int hudPreviousHp=-1;double hudDamage=0;
    const bool verticalSlice=gameplay&&entities->registry.find("ai_automaton_refined_engineering")&&entities->registry.find("ai_automaton_refined_storage");
    const bool integrated=verticalSlice||(gameplay&&entities->registry.find("ai_automaton_engineering")&&entities->registry.find("ai_automaton_storage"));
    bool shoulderAim=true;
    bool shoulderClear=false;
    game::ScreenAim currentAim;
    bool aimValid=false;
    game::InteractionTarget interaction;
    bool useRequested=false,fireRequested=false,reloadRequested=false;
    std::string weaponFeedback;
    uint64_t weaponFeedbackUntil=0;
    auto playerAlive=[&](){return !gameplay||health.canAct(entities->registry,actor);};
    std::string interactionFeedback;
    uint64_t feedbackUntil=0;
    AvatarAsset avatar;AvatarMotion avatarMotion;
    EnemyAsset enemyAsset;
    bool refinedScene=false;
    struct EnemyInstance {
        game::EntityId id;
        EnemyMotion motion;
        std::unique_ptr<AvatarResources> resources;
        bool hit=false;
        navigation::RouteFollower follower;
        game::Position home{};
        bool routed=false,autonomous=false,refined=false;
        game::EnemyBrain brain;
        bool seesPlayer=false;
    };
    std::vector<EnemyInstance> enemies;
    if(gameplay){
        for(const auto& b:entities->bindings){
            const auto* e=entities->registry.get(b.entity);
            if(e->spec.kind==game::EntityKind::enemy&&b.resource=="automaton"){
                EnemyInstance instance;instance.id=b.entity;instance.home=e->spec.transform.position;
                instance.routed=e->spec.name=="route_automaton"&&!nav.triangles().empty();
                instance.autonomous=e->spec.name.starts_with("ai_automaton_")&&!nav.triangles().empty();
                instance.refined=e->spec.name.starts_with("ai_automaton_refined_")&&instance.autonomous;
                refinedScene=refinedScene||instance.refined;
                enemies.push_back(std::move(instance));
            }
        }
        if(enemies.size()>32){std::cerr<<"Enemy instance limit exceeded\n";return 1;}
        if(!enemies.empty()&&!loadEnemy(path.parent_path()/(refinedScene?"automaton-refined.glb":"automaton.glb"),enemyAsset,error)){std::cerr<<"ENEMY ERROR "<<error<<'\n';return 1;}
    }
    const bool animated=!avatarPath.empty();
    if(animated&&(!walkMode||!loadAvatar(avatarPath,avatar,error))){std::cerr<<"AVATAR ERROR "<<error<<'\n';return 1;}
    for(const auto &w:a.surfaces.warnings)std::cout<<"WARNING "<<w<<'\n';
    world::IndoorWorld indoor;
    bool worldValid=world::build(a.scene,indoor,error);
    if(!worldValid)std::cerr<<"WORLD WARNING "<<error<<" (unrestricted rendering)\n";
    collision::Bvh collisionTree;
    game::Doors doors;
    auto syncNavigation=[&](){
        for(auto node:nav.doorNodes()){
            bool open=false;
            for(const auto& door:doors.states())if(door.node==node&&!door.elevator){open=door.fraction>=.99&&door.openRequested&&!door.locked;break;}
            nav.setDoor(node,open);
        }
    };
    game::Triggers triggers;
    std::vector<game::TriggerEvent> triggerEvents;
    game::InteractionConfig interactionConfig;
    if(walkMode){
        collision::CollisionWorld geometry;
        if(!collision::build(a.scene,geometry,error)||!collisionTree.build(geometry,error)||!collisionTree.triangleCount()){
            std::cerr<<"COLLISION ERROR: "<<error<<" (walk mode requires authored collision meshes)\n";return 1;
        }
        if(gameplay){
            if(!doors.initialize(a.scene,*entities,collisionTree,error)){std::cerr<<"DOOR ERROR "<<error<<'\n';return 1;}
            syncNavigation();
            interactionConfig.sources=doors.sources();
            if(!triggers.initialize(a.scene,*entities,error)){std::cerr<<"TRIGGER ERROR "<<error<<'\n';return 1;}
            std::cout<<"TRIGGERS PASS count="<<triggers.states().size()<<'\n';
        }
        std::cout<<"COLLISION triangles="<<collisionTree.triangleCount()<<'\n';
    }
    const StaticContainment containment(a.scene,indoor);
    auto authoredLights=world::sceneLights(a.scene,indoor);
    const auto shutterPortal=indoor.portal("portal_hall_security");
    size_t shutterNode=a.scene.nodes.size();
    for(auto k:a.scene.renderInstances)if(a.scene.nodes[k].metadata.id=="shutter_portal_hall_security")shutterNode=k;
    const bool shutterControl=shutterPortal&&shutterNode<a.scene.nodes.size();
    world::RoomId currentRoom=world::noRoom;
    reluva::Config ini;ini.load("retrogiva.ini");auto config=retro::readConfig(ini);
    if(bench){
        config=retro::preset(retro::Profile::late90s);
        config.width=bench->width;config.height=bench->height;
        config.display.fullscreen=false;config.display.vsync=false;config.display.windowScale=1;
        auto meta=bench->output;meta.replace_extension(".json");
        std::error_code ec;for(const auto& p:{bench->output,meta})if(std::filesystem::exists(p,ec)||ec){std::cerr<<"Benchmark output already exists or cannot be checked\n";return 2;}
    }
    reluva::SdlSystem sys;
    sys.traceShutdown(bench!=nullptr);
    if(auto e=sys.init()){std::cerr<<e.message<<'\n';return 1;}
    sys.setWindowTitle("Retrogiva - imported scene");
    Renderer3D *r=nullptr;
    if(auto e=sys.init3D(config.width,config.height,r)){std::cerr<<e.message<<'\n';return 1;}
    if(!r)return 1;
    if(bench&&!r->setPipelineFastPath(bench->pipelineFastPath)){
        std::cerr<<"BENCHMARK ABORT pipeline lookup mode unavailable\n";return 1;
    }
    if(bench&&!r->setSamplerReuse(bench->samplerReuse)){
        std::cerr<<"BENCHMARK ABORT sampler reuse unsupported (requires audited bundled SDL Vulkan)\n";return 1;
    }
    if(bench&&!r->setUniformReuse(bench->uniformReuse)){
        std::cerr<<"BENCHMARK ABORT uniform reuse unsupported\n";return 1;
    }
    reluva::audio::Mixer audioMixer(sys.audioRate());
    spatial::Space soundSpace(audioMixer);
    game::GameplayAudio gameSound(soundSpace);
    std::atomic<uint64_t> audioFrames{0};
    std::atomic<int> leftPeak{0},rightPeak{0};
    struct AudioGuard {reluva::System& sys;bool active=false;~AudioGuard(){if(active)sys.stopAudio();}} audioGuard{sys};
    if(audioDiagnostic||gameplaySound){
        if(audioDiagnostic?!spatial::setup(soundSpace):!gameSound.setup())return 1;
        auto err=sys.startAudio([&](int16_t* out,int frames){
            audioMixer.mix(out,frames);int left=0,right=0;
            for(int i=0;i<frames;++i){left=std::max(left,std::abs(int(out[2*i])));right=std::max(right,std::abs(int(out[2*i+1])));}
            leftPeak.store(left,std::memory_order_relaxed);rightPeak.store(right,std::memory_order_relaxed);audioFrames.fetch_add(uint64_t(frames),std::memory_order_relaxed);
        });
        if(err){std::cerr<<"SPATIAL AUDIO unavailable: "<<err.message<<'\n';sys.stopAudio();if(audioDiagnostic)return 1;}
        else audioGuard.active=true;
    }
    particles::Pool particlePool(1024,42);
    particles::Renderer particleRenderer(*r);
    if((particleDiagnostic||effectsScene)&&!particleRenderer.init(particlePool.capacity(),error)){std::cerr<<"PARTICLE ERROR "<<error<<'\n';return 1;}
    Resources res(*r);
    if(!res.upload(a,error)){std::cerr<<error<<'\n';return 1;}
    std::cout<<"SCENE PASS GPU="<<r->deviceName()<<" meshes="<<res.meshCount()<<" textures="<<res.textureCount()<<" primitives="<<res.instances()<<" objects="<<a.scene.objects.size()<<'\n';
    AvatarResources avatarRes(*r);
    if(animated&&!avatarRes.upload(avatar,error)){std::cerr<<"AVATAR ERROR "<<error<<'\n';return 1;}
    // Enemy instances are declared before SdlSystem, but their GPU resources
    // must be destroyed while the renderer is still alive, including early returns.
    struct EnemyResourceGuard {
        std::vector<EnemyInstance>& instances;
        bool trace;
        ~EnemyResourceGuard(){
            if(trace)std::cerr<<"BENCHMARK SHUTDOWN enemy_resources_begin count="<<instances.size()<<std::endl;
            for(auto& enemy:instances)enemy.resources.reset();
            if(trace)std::cerr<<"BENCHMARK SHUTDOWN enemy_resources_end"<<std::endl;
        }
    } enemyResourceGuard{enemies,bench!=nullptr};
    for(auto& enemy:enemies){
        enemy.resources=std::make_unique<AvatarResources>(*r);
        if(!enemy.resources->upload(enemyAsset.avatar,error)){std::cerr<<"ENEMY ERROR "<<error<<'\n';return 1;}
    }
    auto cam=cameraFor(a.scene);
    std::vector<reluva::audio::SoundHandle> audioLoops;
    bool loopsEnabled=true,audioPing=false,audioStress=false;
    auto startLoops=[&](){
        for(const auto& src:audioSources){auto h=soundSpace.play(src.preset,src.source,true);if(!h)return false;audioLoops.push_back(h);}return true;
    };
    auto resetAudio=[&](){soundSpace.reset();audioLoops.clear();loopsEnabled=true;audioPing=audioStress=false;
        return soundSpace.listener({cam.eye,cam.forward()})&&startLoops();};
    if(audioDiagnostic&&!resetAudio())return 1;
    bool particleVisible=true,particleEmit=true,particleBurst=false,particleStress=false;
    size_t steamId=0,glowId=0;
    Vec3 particleOrigin=cam.home;auto particleForward=cam.forward();
    for(int j=0;j<3;++j)particleOrigin[j]+=particleForward[j]*3.f;
    particles::Style steam,glow;
    steam.velocity={0,.7f,0};steam.spread={.15f,.15f,.15f};steam.lifetime=2;steam.sizeStart=.18f;steam.sizeEnd=.65f;steam.colorStart={185,205,225,180};steam.colorEnd={130,150,175,0};
    glow.mode=particles::Mode::additive;glow.velocity={0,.5f,0};glow.spread={.7f,.7f,.7f};glow.lifetime=1.5f;glow.sizeStart=.18f;glow.sizeEnd=.04f;glow.colorStart={85,220,255,230};glow.colorEnd={25,100,255,0};
    auto resetParticles=[&](){particlePool.reset(42);particleEmit=true;particleBurst=particleStress=false;
        auto left=particleOrigin,right=particleOrigin;left[0]-=.7f;right[0]+=.7f;
        return particlePool.addEmitter({left,steam,32,true},steamId)&&particlePool.addEmitter({right,glow,40,true},glowId);
    };
    if(particleDiagnostic&&!resetParticles())return 1;auto display=config.display;sys.setDisplayOptions(display);
    collision::CharacterController player;
    collision::CameraState boom;
    collision::FollowCameraState followState;
    collision::FollowCameraResult followResult;
    collision::CameraResult cameraResult;
    collision::CharacterReport movement;
    bool thirdPerson=true;
    auto resetPlayer=[&](){
        auto feet=cam.home;feet[1]-=1.6f;
        boom={};followState={};followResult={};movement={};cameraResult={};interaction={};useRequested=false;interactionFeedback.clear();
        completed=false;aimValid=false;shoulderClear=false;hudPreviousHp=-1;hudDamage=0;
        if(gameplaySound&&audioGuard.active)gameSound.reset({cam.home,{std::sin(cam.homeYaw),0,-std::cos(cam.homeYaw)}},gameplaySources);
        if(effectsScene){if(!effects.reset(a.scene,error))return false;particleEmit=true;particleVisible=true;}
        fireRequested=reloadRequested=false;weaponFeedback.clear();weaponFeedbackUntil=0;
        if(gameplay){health.reset(entities->registry);combat.reset();if(!weapon.reset(entities->registry))return false;}
        for(size_t i=0;i<enemies.size();++i){
            auto& enemy=enemies[i];enemy.hit=false;enemy.seesPlayer=false;
            if(enemy.autonomous&&!enemy.brain.reset(entities->registry,enemy.id,enemy.home,enemy.refined))return false;
            if(!enemy.motion.reset(enemyAsset,double(i%5)/5,error)||!enemy.follower.reset(enemy.home))return false;
            auto transform=entities->registry.get(enemy.id)->spec.transform;transform.position=enemy.home;
            if(!entities->registry.setTransform(enemy.id,transform))return false;
        }
        if(gameplay)triggers.reset();
        if(gameplay&&!inventory.reset(*entities))return false;
        if(gameplay&&!doors.reset(collisionTree,error)){std::cerr<<error<<'\n';return false;}
        if(gameplay)syncNavigation();
        return player.reset({},feet)&&(!animated||avatarMotion.reset(avatar,cam.homeYaw,error));
    };
    if(walkMode&&!resetPlayer()){std::cerr<<"Invalid character spawn\n";return 1;}
    const auto initial=cam.forward();
    std::cout<<"SPAWN eye="<<cam.eye[0]<<","<<cam.eye[1]<<","<<cam.eye[2]<<" dir="<<initial[0]<<","<<initial[1]<<","<<initial[2]<<'\n';
    r->setFrameColorMode(config.frame);int color=int(config.frame);
    bool quit=false,relative=true,w=false,s=false,l=false,d=false,up=false,down=false;
    bool lightmaps=true,cull=true,fog=false,capture=false,optimize=false,dynamicLights=true;unsigned captures=0,frames=0,fps=0;
    if(bench){optimize=bench->visibility;relative=false;}
    sys.setRelativeMouse(relative);
    reluva::Surface overlay;overlay.create(config.width,config.height,reluva::PixelFormat::kRGBA32);
    auto start=sys.getMillis(),report=start;
    using Clock=std::chrono::steady_clock;
    auto lastTick=Clock::now();
    double frameSum=0,queueSum=0,presentSum=0,frameMs=0,queueMs=0,presentMs=0;
    double fenceSum=0,renderPresentSum=0,fenceMs=0,renderPresentMs=0;
    size_t sampleCount=0;
    bool reportTiming=false,showNavigation=false,debugHud=false;
    int routeRequest=0;
    int saveRequest=0;
    std::string saveNotice;uint64_t saveUntil=0;
    auto snapshot=[&](){return game::save::capture(saveScene,*entities,actor,health,weapon,inventory,doors,triggers,player.state().feet,cam.yaw,cam.pitch,thirdPerson,completed);};
    auto loadSnapshot=[&](const game::save::Snapshot& snap){
        // Stage CPU presentation before applying gameplay. No GPU allocations.
        auto nextAvatar=avatarMotion;
        if(animated&&!nextAvatar.reset(avatar,snap.yaw,error))return false;
        auto nextEffects=effects;
        if(effectsScene&&!nextEffects.reset(a.scene,error))return false;
        std::vector<EnemyMotion> motions;std::vector<navigation::RouteFollower> followers;std::vector<game::EnemyBrain> brains;
        for(size_t i=0;i<enemies.size();++i){
            auto& enemy=enemies[i];auto name=entities->registry.get(enemy.id)->spec.name;
            auto it=std::find_if(snap.enemies.begin(),snap.enemies.end(),[&](const auto& x){return x.id==name;});
            if(it==snap.enemies.end()){error="Missing enemy";return false;}
            auto motion=enemy.motion;auto follower=enemy.follower;auto brain=enemy.brain;
            if(!motion.reset(enemyAsset,double(i%5)/5,error)||!follower.reset(it->feet)||
               (enemy.autonomous&&(!brain.reset(entities->registry,enemy.id,enemy.home,enemy.refined)||!brain.restorePosition(it->feet)))||
               (it->hp==0&&!motion.restoreDefeated(enemyAsset,error)))return false;
            motions.push_back(std::move(motion));followers.push_back(std::move(follower));brains.push_back(std::move(brain));
        }
        if(!game::save::restore(snap,*entities,actor,health,weapon,inventory,doors,triggers,collisionTree,player,error))return false;
        avatarMotion=std::move(nextAvatar);effects=std::move(nextEffects);
        for(size_t i=0;i<enemies.size();++i){auto& e=enemies[i];e.motion=std::move(motions[i]);e.follower=std::move(followers[i]);e.brain=std::move(brains[i]);e.hit=e.seesPlayer=false;}
        cam.yaw=snap.yaw;cam.pitch=snap.pitch;cam.eye=player.state().feet;cam.eye[1]+=1.6f;
        thirdPerson=snap.thirdPerson;completed=snap.complete;
        boom={};followState={};followResult={};cameraResult={};movement={};interaction={};currentAim={};
        aimValid=shoulderClear=false;currentRoom=world::noRoom;hudPreviousHp=snap.player.hp;hudDamage=0;
        interactionFeedback.clear();weaponFeedback.clear();feedbackUntil=weaponFeedbackUntil=0;triggerEvents.clear();
        useRequested=fireRequested=reloadRequested=false;routeRequest=0;w=s=l=d=up=down=false;
        interactionConfig.sources=doors.sources();syncNavigation();combat.reset();
        if(effectsScene){particleEmit=particleVisible=true;}
        if(gameplaySound&&audioGuard.active){
            // User-facing mute/ambient settings are session preferences, not save data.
            const bool muted=soundSpace.muted(),ambient=gameSound.ambientEnabled();
            gameSound.reset({cam.eye,{std::sin(cam.yaw),0,-std::cos(cam.yaw)}},gameplaySources);
            soundSpace.mute(muted);gameSound.ambient(ambient);
            for(const auto& door:doors.states())gameSound.seedMechanism(door.node,door.fraction);
        }
        return true;
    };
    double mechanismSum=0;size_t mechanismSamples=0,lastRebuilds=0;
    std::vector<benchmark::Sample> benchmarkSamples;
    // Schema 13 samples include a 120-counter matrix. Reserve enough for
    // ordinary runs without committing storage for the entire hard limit.
    // The vector can still grow up to maxSamples for longer/faster runs.
    if(bench)benchmarkSamples.reserve(std::min(benchmark::maxSamples,size_t(65536)));
    benchmark::RunInfo benchmarkInfo;
    if(bench){
        benchmarkInfo.scene=path.string();benchmarkInfo.avatar=avatarPath.string();benchmarkInfo.gpu=r->deviceName();
        benchmarkInfo.platform=SDL_GetPlatform();benchmarkInfo.presentation=sys.gpuPresentMode();
        benchmarkInfo.cpuThreads=SDL_GetNumLogicalCPUCores();benchmarkInfo.ramMiB=SDL_GetSystemRAM();
        benchmarkInfo.audio=audioGuard.active;
        SDL_SyncWindow(sys.window());
        if(!SDL_GetWindowSizeInPixels(sys.window(),&benchmarkInfo.windowWidth,&benchmarkInfo.windowHeight)){std::cerr<<"BENCHMARK ABORT window query\n";return 1;}
        benchmarkInfo.sceneFingerprint=saveScene;
        if(!game::save::fingerprint(avatarPath,benchmarkInfo.avatarFingerprint,error)||!saveAvailable){std::cerr<<"BENCHMARK ABORT asset fingerprint\n";return 1;}
        if(benchmarkInfo.presentation!="immediate"){std::cerr<<"BENCHMARK ABORT immediate presentation unavailable\n";return 1;}
    }
    Clock::time_point firstMeasured{},lastMeasured{};
    bool focusedOnce=false;
    const auto benchmarkStart=Clock::now();
    const auto measureStart=benchmarkStart+std::chrono::seconds(bench?bench->warmup:0);
    const auto measureEnd=measureStart+std::chrono::seconds(bench?bench->seconds:0);
    if(bench)std::cout<<"BENCHMARK START mode="<<(bench->sweep?"sweep":"spawn")<<" width="<<config.width<<" height="<<config.height<<" visibility="<<bench->visibility<<" queueReuse="<<bench->reuseQueue<<" pipelineFastPath="<<bench->pipelineFastPath<<" samplerReuse="<<bench->samplerReuse<<" uniformReuse="<<bench->uniformReuse<<" passScheduling="<<bench->passScheduling<<" vsync=0 warmup="<<bench->warmup<<" seconds="<<bench->seconds<<" gpu="<<r->deviceName()<<'\n';
    bool benchmarkComplete=false;
    while(!quit&&!sys.quitRequested()){
        auto frameStart=Clock::now();
        reluva::Event e;
        while(sys.pollEvent(e)){
            if(e.type==reluva::EventType::kQuit||e.type==reluva::EventType::kReturnToLauncher)quit=true;
            if(bench){
                if(e.type==reluva::EventType::kKeyDown&&e.key==reluva::key::kEscape)quit=true;
                if(e.type==reluva::EventType::kFocusLost&&focusedOnce){std::cerr<<"BENCHMARK ABORT focus lost\n";return 1;}
                continue;
            }
            if(e.type==reluva::EventType::kFocusLost){w=s=l=d=up=down=false;useRequested=fireRequested=reloadRequested=false;}
            if(e.type==reluva::EventType::kMouseDown&&e.button==reluva::MouseButton::kLeft&&gameplay&&relative&&playerAlive())fireRequested=true;
            if(e.type==reluva::EventType::kMouseMove&&relative)cam.turn(e.moveX*.0025f,-e.moveY*.0025f);
            if(e.type==reluva::EventType::kKeyDown||e.type==reluva::EventType::kKeyUp){
                bool pressed=e.type==reluva::EventType::kKeyDown;
                switch(e.key){case 'w':w=pressed;break;case 's':s=pressed;break;case 'a':l=pressed;break;case 'd':d=pressed;break;case 'e':up=pressed;break;case 'q':down=pressed;break;default:break;}
                if(pressed&&!e.repeat){
                    if(e.key=='r'||e.key=='v'||e.key=='h'||e.key=='m'||e.key=='o'||e.key=='t'){
                        frames=0;sampleCount=0;frameSum=queueSum=presentSum=fenceSum=renderPresentSum=0;report=sys.getMillis();
                    }
                    switch(e.key){
                    case reluva::key::kEscape:quit=true;break;
                    case reluva::key::kTab:relative=!relative;useRequested=fireRequested=reloadRequested=false;sys.setRelativeMouse(relative);break;
                    case 'r':if(particleDiagnostic&&!resetParticles())return 1;routeRequest=0;cam.reset();if(audioDiagnostic&&!resetAudio())return 1;currentRoom=world::noRoom;if(walkMode&&!resetPlayer())return 1;break;
                    case 'x':if(gameplay)shoulderAim=!shoulderAim;break;
                    case 'b':if(walkMode){thirdPerson=!thirdPerson;boom={};followState={};followResult={};std::cout<<"CAMERA MODE "<<(thirdPerson?"third":"first")<<'\n';}break;
                    case 'e':if(gameplay&&relative&&playerAlive())useRequested=true;break;
                    case 'f':if(gameplay&&relative&&playerAlive())reloadRequested=true;break;
                    // Diagnostic-only input; no weapons or enemy attacks yet.
                    case 'j':case 'n':if(gameplay&&relative){
                        auto event=e.key=='j'?health.damage(entities->registry,{actor,{},25,game::DamageKind::diagnostic}):health.heal(entities->registry,actor,20);
                        std::cout<<"HEALTH_EVENT id="<<entities->registry.get(actor)->spec.name<<" result="<<game::healthResultName(event.result)
                            <<" before="<<event.before<<" after="<<event.after<<'\n';
                        if(event.result==game::HealthResult::killed){
                            useRequested=fireRequested=reloadRequested=false;weapon.cancelReload();interaction={};interactionFeedback.clear();
                            w=s=l=d=up=down=false;
                            std::cout<<"PLAYER DEAD\n";
                        }
                    }break;
                    case 'm':lightmaps=!lightmaps;break;
                    case 'v':optimize=!optimize;break;
                    case 'h':dynamicLights=!dynamicLights;break;
                    case 'o':if(shutterControl){auto p=indoor.portal(shutterPortal);indoor.setOpen(shutterPortal,!p->open);
                        std::cout<<"SHUTTER "<<(indoor.portal(shutterPortal)->open?"OPEN":"CLOSED")<<'\n';}break;
                    case 't':reportTiming=!reportTiming;break;
                    case reluva::key::kF1+4:if(gameplay)saveRequest=1;break;
                    case reluva::key::kF1+8:if(gameplay)saveRequest=2;break;
                    case '5':if(gameplay)debugHud=!debugHud;break;
                    case '6':if(gameplaySound&&audioGuard.active)soundSpace.mute(!soundSpace.muted());break;
                    case '7':if(gameplaySound&&audioGuard.active)gameSound.ambient(!gameSound.ambientEnabled());break;
                    case 'z':if(audioDiagnostic)soundSpace.mute(!soundSpace.muted());else if(particleDiagnostic||effectsScene)particleVisible=!particleVisible;break;
                    case 'i':if(audioDiagnostic){loopsEnabled=!loopsEnabled;if(loopsEnabled){if(!startLoops())return 1;}else{for(auto h:audioLoops)soundSpace.stop(h);audioLoops.clear();}}else if(particleDiagnostic){particleEmit=!particleEmit;particlePool.enable(steamId,particleEmit);particlePool.enable(glowId,particleEmit);}else if(effectsScene){particleEmit=!particleEmit;if(!effects.enableEmitters(particleEmit))return 1;}break;
                    case 'l':if(audioDiagnostic)audioPing=true;else if(particleDiagnostic)particleBurst=true;break;
                    case '8':if(audioDiagnostic)audioStress=true;else if(particleDiagnostic)particleStress=true;break;
                    case 'y':if(gameplay)showNavigation=!showNavigation;break;
                    case '1':case '2':case '3':case '4':if(gameplay&&relative)routeRequest=e.key-'0';break;
                    case 'c':cull=!cull;break;
                    case 'g':fog=!fog;break;
                    case 'p':color=(color+1)%3;r->setFrameColorMode(static_cast<FrameColorMode>(color));break;
                    case 'k':capture=true;break;
                    case 'u':display.fullscreen=(SDL_GetWindowFlags(sys.window())&SDL_WINDOW_FULLSCREEN)==0;sys.setDisplayOptions(display);break;
                    default:break;
                    }
                }
            }
        }
        if(quit||sys.quitRequested())break;
        if(bench){
            const auto flags=SDL_GetWindowFlags(sys.window());int width=0,height=0;
            if(flags&SDL_WINDOW_INPUT_FOCUS)focusedOnce=true;
            if((flags&(SDL_WINDOW_FULLSCREEN|SDL_WINDOW_MINIMIZED|SDL_WINDOW_HIDDEN))||
               !SDL_GetWindowSizeInPixels(sys.window(),&width,&height)||width!=benchmarkInfo.windowWidth||height!=benchmarkInfo.windowHeight||
               (frameStart>=measureStart&&!(flags&SDL_WINDOW_INPUT_FOCUS))){
                std::cerr<<"BENCHMARK ABORT window changed or unfocused\n";return 1;
            }
            if(bench->sweep){
                const double elapsed=std::chrono::duration<double>(frameStart-measureStart).count();
                cam.yaw=cam.homeYaw+float(benchmark::sweepYaw(elapsed));cam.pitch=cam.homePitch;
            }
        }
        bool restored=false;
        if(saveRequest){
            error.clear();bool ok=false;
            if(!saveAvailable)error=saveError;
            else if(saveRequest==1){
                if(!player.state().grounded)error="Save requires grounded player";
                else ok=game::save::write(savePath,snapshot(),error);
            }else{
                game::save::Snapshot snap;
                if(game::save::read(savePath,saveScene,snap,error))ok=restored=loadSnapshot(snap);
            }
            saveNotice=saveRequest==1?(ok?"GAME SAVED":"SAVE FAILED"):(ok?"GAME LOADED":"LOAD FAILED");
            std::cout<<"SAVE_STATE action="<<(saveRequest==1?"save":"load")<<" result="<<(ok?"PASS":"FAIL")<<" file="<<savePath.string();
            if(!ok)std::cout<<" reason="<<error;
            std::cout<<'\n';
            saveUntil=sys.getMillis()+2500;saveRequest=0;lastTick=Clock::now();
        }
        auto now=sys.getMillis();const auto tick=Clock::now();
        const double dt=restored?0.:std::min(std::chrono::duration<double>(tick-lastTick).count(),.25);lastTick=tick;
        shoulderClear=false;
        if(walkMode){
            const float f=playerAlive()?float(w)-float(s):0.f,side=playerAlive()?float(d)-float(l):0.f;
            collision::CharacterInput input{std::sin(cam.yaw)*f+std::cos(cam.yaw)*side,-std::cos(cam.yaw)*f+std::sin(cam.yaw)*side};
            if(gameplay){auto begin=Clock::now();
                std::vector<collision::Capsule> occupancy;
                for(const auto& enemy:enemies)if(enemy.refined&&health.canAct(entities->registry,enemy.id))occupancy.push_back(collision::body({},enemy.brain.follower().state()));
                if(!doors.advanceWithPlayer(dt,player,collisionTree,error,occupancy)){std::cerr<<error<<'\n';return 1;}
                syncNavigation();
                if(gameplaySound&&audioGuard.active)for(const auto& door:doors.states()){
                    const auto* b=entities->binding(door.entity);game::Position p{};
                    for(int j=0;j<3;++j)p[j]=b->authoredWorld[12+j]+doors.offsets()[door.node][j];
                    gameSound.mechanism(door.node,door.elevator,door.fraction,p);
                }
                mechanismSum+=std::chrono::duration<double,std::milli>(Clock::now()-begin).count();++mechanismSamples;}
            auto before=player.state();
            movement={};
            if(!player.advance(collisionTree,input,dt,&movement)){std::cerr<<"Character simulation failed\n";return 1;}
            if(animated&&!avatarMotion.update(before,player.state(),movement,dt,error)){std::cerr<<"ANIMATION ERROR "<<error<<'\n';return 1;}
            auto anchor=player.state().feet;anchor[1]+=1.6f;
            cam.eye=anchor;
            if(thirdPerson&&animated){
                if(!collision::resolveFollowCamera(collisionTree,player.state().feet,cam.yaw,cam.pitch,dt,followState,followResult)){
                    std::cerr<<"Follow camera query failed\n";return 1;
                }
                cameraResult=followResult.camera;cam.eye=cameraResult.position;
                if(gameplay&&shoulderAim&&!followResult.fallback){
                    auto desired=cam.eye;desired[0]+=.85f*std::cos(cam.yaw);desired[2]+=.85f*std::sin(cam.yaw);desired[1]+=.35f;
                    collision::CameraState shoulder;collision::CameraResult offset;
                    if(!collision::resolveCamera(collisionTree,cam.eye,desired,0,{},shoulder,offset))return 1;
                    // Also check direct clearance from the character's torso:
                    // an offset must not put the camera behind another wall.
                    collision::CameraState direct;collision::CameraResult check;
                    if(!collision::resolveCamera(collisionTree,followResult.target,offset.position,0,{},direct,check))return 1;
                    if(offset.distance>=.83&&!check.obstructed){cam.eye=offset.position;shoulderClear=true;}
                    else {cam.eye=anchor;followResult.fallback=true;followResult.pitch=cam.pitch;}
                }
            }else if(thirdPerson){
                auto desired=anchor;auto dir=cam.forward();
                for(int i=0;i<3;++i)desired[i]-=dir[i]*3.f;
                if(!collision::resolveCamera(collisionTree,anchor,desired,dt,{},boom,cameraResult)){std::cerr<<"Camera query failed\n";return 1;}
                cam.eye=cameraResult.position;
            }else {cameraResult={};followResult={};}
        }else cam.move(float(w)-float(s),float(d)-float(l),float(up)-float(down),float(dt));
        if(gameplay){
            // Elevator interaction follows the platform; door interaction remains
            // at the authored doorway so it can close from either side.
            for(const auto& lift:doors.states())if(lift.elevator){
                auto t=entities->registry.get(lift.entity)->spec.transform;
                const auto* binding=entities->binding(lift.entity);
                for(int j=0;j<3;++j)t.position[j]=binding->authoredWorld[12+j]+doors.offsets()[lift.node][j];
                if(!entities->registry.setTransform(lift.entity,t))return 1;
            }
            auto t=entities->registry.get(actor)->spec.transform;
            t.position=player.state().feet;
            if(!entities->registry.setTransform(actor,t)){std::cerr<<"Player entity transform failed\n";return 1;}
            auto origin=t.position;origin[1]+=1.2f;
            if(gameplaySound&&audioGuard.active){auto ear=t.position;ear[1]+=1.6f;if(!soundSpace.listener({ear,{std::sin(cam.yaw),0,-std::cos(cam.yaw)}}))return 1;}
            game::Position dir{std::sin(cam.yaw),0,-std::cos(cam.yaw)};
            if(!playerAlive()){interaction={};useRequested=false;}
            else if(!game::selectInteraction(entities->registry,collisionTree,origin,dir,interactionConfig,interaction)){
                std::cerr<<"Interaction query failed\n";return 1;
            }
            if(useRequested){
                useRequested=false;
                std::optional<game::InteractionEvent> event;
                if(!game::requestInteraction(entities->registry,collisionTree,actor,origin,dir,interactionConfig,event)){
                    std::cerr<<"Interaction event failed\n";return 1;
                }
                if(event){
                    auto* target=entities->registry.get(event->target);
                    std::cout<<"INTERACT actor="<<entities->registry.get(actor)->spec.name<<" target="<<target->spec.name<<" kind="<<game::kindName(event->kind)<<'\n';
                    interactionFeedback="REQUEST: "+target->spec.name;
                    auto access=inventory.request(*event,*entities,doors);
                    if(gameplaySound&&audioGuard.active)gameSound.access(access.result,target->spec.transform.position);
                    if(access.result!=game::AccessResult::ignored){
                        interactionFeedback=std::string(game::accessName(access.result))+" "+access.key;
                        std::cout<<"ACCESS actor="<<entities->registry.get(actor)->spec.name<<" result="<<game::accessName(access.result)
                            <<" key="<<access.key<<" count="<<inventory.keys().size();
                        if(access.door&&entities->registry.alive(access.door))std::cout<<" door="<<entities->registry.get(access.door)->spec.name;
                        std::cout<<'\n';
                        // Re-evaluate after disabling a pickup, never show its stale prompt.
                        if(!game::selectInteraction(entities->registry,collisionTree,origin,dir,interactionConfig,interaction))return 1;
                    }
                    auto result=doors.request(*event,entities->registry);
                    if(gameplaySound&&audioGuard.active&&result==game::DoorResult::locked)gameSound.cue(game::Cue::deny,target->spec.transform.position);
                    if(result!=game::DoorResult::ignored){
                        const char* status=result==game::DoorResult::locked?"LOCKED":result==game::DoorResult::opening?"OPENING":result==game::DoorResult::closing?"CLOSING":result==game::DoorResult::ascending?"ASCENDING":"DESCENDING";
                        interactionFeedback=std::string(status)+": "+target->spec.name;
                        std::cout<<(event->kind==game::EntityKind::elevator?"LIFT id=":"DOOR id=")<<target->spec.name<<" result="<<status<<'\n';
                    }
                }else{std::cout<<"INTERACT MISS\n";interactionFeedback="NO TARGET";}
                feedbackUntil=now+1200;
            }
            triggerEvents.clear();
            if(playerAlive()&&!triggers.update(entities->registry,player.state().feet,doors,triggerEvents))return 1;
            if(playerAlive()&&!completed){
                const auto* gate=doors.find(entities->registry.find("exit_gate"));
                const auto* security=doors.find(entities->registry.find("security_gate"));
                const auto finish=entities->registry.find("finish_zone");
                bool cleared=true;
                if(integrated)for(auto id:entities->registry.snapshot(game::EntityKind::enemy))
                    if(health.canAct(entities->registry,id))cleared=false;
                if(gate&&security&&gate->fraction>=.99&&!security->locked&&inventory.has("red")&&finish&&cleared){
                    const auto* binding=entities->binding(finish);
                    if(binding){
                        const auto& n=a.scene.nodes[binding->node];bool inside=n.hasBounds;
                        for(int j=0;j<3;++j)inside=inside&&player.state().feet[j]>=n.minimum[j]&&player.state().feet[j]<=n.maximum[j];
                        if(inside){completed=true;std::cout<<(verticalSlice?"VERTICAL SLICE OBJECTIVE PASS":integrated?"INTEGRATED OBJECTIVE PASS":"COMBINED OBJECTIVE PASS")<<'\n';}
                    }
                }
            }
            for(const auto& event:triggerEvents){
                const auto* source=entities->registry.get(event.source);
                const auto* target=entities->registry.get(event.target);
                const char* result=game::triggerResult(event.result);
                std::cout<<"TRIGGER id="<<(source?source->spec.name:"missing")<<" edge="<<(event.entering?"enter":"exit")
                    <<" target="<<(target?target->spec.name:"missing")<<" result="<<result<<'\n';
                interactionFeedback=std::string("TRIGGER ")+result+": "+(target?target->spec.name:"missing");
                feedbackUntil=now+1200;
            }
        }
        if(gameplay){
            auto reportWeapon=[&](game::WeaponResult result){
                if(gameplaySound&&audioGuard.active){auto p=player.state().feet;p[1]+=1.6f;gameSound.weapon(result,p);}
                weaponFeedback=game::weaponResultName(result);weaponFeedbackUntil=now+650;
                std::cout<<"WEAPON result="<<weaponFeedback<<" loaded="<<weapon.state().loaded<<" reserve="<<weapon.state().reserve<<'\n';
            };
            auto tick=weapon.advance(entities->registry,health,dt);
            if(tick==game::WeaponResult::invalid)return 1;
            if(tick==game::WeaponResult::reloadComplete)reportWeapon(tick);
            if(!playerAlive()||!relative){fireRequested=reloadRequested=false;}
            if(reloadRequested){reloadRequested=false;reportWeapon(weapon.reload(entities->registry,health));}
            aimValid=false;
            if(playerAlive()&&relative){
                auto eye=player.state().feet;eye[1]+=1.6f;
                Camera aimView=cam;if(animated&&thirdPerson)aimView.pitch=float(followResult.pitch);
                if(!game::screenAim(combat,entities->registry,health,actor,eye,aimView.eye,aimView.forward(),collisionTree,currentAim))return 1;
                aimValid=true;
            }
            if(fireRequested){
                fireRequested=false;
                if(!aimValid)return 1;
                auto reply=weapon.fire(entities->registry,health,currentAim.ray);reportWeapon(reply.result);
                if(reply.shot){
                    const auto& shot=*reply.shot;
                    std::cout<<"SHOT actor="<<entities->registry.get(actor)->spec.name<<" seq="<<shot.sequence
                        <<" origin="<<shot.aim.origin[0]<<","<<shot.aim.origin[1]<<","<<shot.aim.origin[2]
                        <<" dir="<<shot.aim.direction[0]<<","<<shot.aim.direction[1]<<","<<shot.aim.direction[2]<<'\n';
                    game::CombatEvent hit;
                    if(!combat.resolve(entities->registry,health,shot,hit,collisionTree))return 1;
                    if(gameplaySound&&audioGuard.active){game::Position feet{};if(hit.hit.kind==game::HitKind::target)feet=entities->registry.get(hit.hit.target)->spec.transform.position;gameSound.shot(hit,feet);}
                    if(effectsScene){
                        game::Position feet{};
                        if(hit.hit.kind==game::HitKind::target)feet=entities->registry.get(hit.hit.target)->spec.transform.position;
                        if(!effects.shot(hit,feet)){std::cerr<<"FX shot rejected\n";return 1;}
                    }
                    weaponFeedback=std::string("HIT ")+game::hitName(hit.hit.kind);
                    std::cout<<"COMBAT seq="<<shot.sequence<<" result="<<game::hitName(hit.hit.kind)<<" distance="<<hit.hit.distance;
                    if(hit.hit.kind==game::HitKind::target){
                        const auto* target=entities->registry.get(hit.hit.target);
                        for(auto& enemy:enemies)if(enemy.id==hit.hit.target)enemy.hit=true;
                        weaponFeedback=target->spec.name+" "+game::healthResultName(hit.health.result)+" HP "+std::to_string(hit.health.after);
                        std::cout<<" target="<<target->spec.name<<" hp="<<hit.health.before<<"->"<<hit.health.after<<" health="<<game::healthResultName(hit.health.result);
                    }
                    std::cout<<'\n';
                }
            }
        }
        for(auto& enemy:enemies){
            const auto* state=health.find(entities->registry,enemy.id);
            bool walking=false;
            if(enemy.routed&&state){
                if(state->dead())enemy.follower.stop();
                else{
                    if(routeRequest){
                        const Vec3 goals[]={{0,1,-8},{-3,0,3},{7,1.5f,-1},{3,0,-3}};
                        auto status=enemy.follower.request(nav,goals[routeRequest-1]);
                        std::cout<<"ROUTE_REQUEST id=route_automaton result="<<navigation::routeName(status)<<" points="<<enemy.follower.route().points.size()<<'\n';
                    }
                    auto prior=enemy.follower.status();
                    if(!enemy.follower.advance(nav,collisionTree,dt))return 1;
                    if(prior!=enemy.follower.status())std::cout<<"ROUTE_EVENT id=route_automaton result="<<navigation::routeName(enemy.follower.status())<<'\n';
                    auto t=entities->registry.get(enemy.id)->spec.transform;t.position=enemy.follower.state().feet;
                    if(!entities->registry.setTransform(enemy.id,t))return 1;
                    walking=enemy.follower.walking()||(enemy.follower.status()==navigation::RouteStatus::following&&enemy.motion.state()==EnemyMotionState::walk&&dt<collision::characterTick);
                }
            }
            if(enemy.autonomous&&state){
                auto prior=enemy.brain.state();game::BrainReport result;
                if(enemy.refined&&enemy.hit)enemy.brain.interruptAttack();
                if(!enemy.brain.advance(entities->registry,health,actor,nav,collisionTree,dt,result))return 1;
                enemy.seesPlayer=result.visible;
                auto name=entities->registry.get(enemy.id)->spec.name;
                if(prior!=enemy.brain.state())std::cout<<"AI_EVENT id="<<name<<" state="<<game::brainName(enemy.brain.state())<<'\n';
                walking=enemy.brain.follower().walking()||(enemy.brain.follower().status()==navigation::RouteStatus::following&&enemy.motion.state()==EnemyMotionState::walk&&dt<collision::characterTick);
                if(result.attacked){
                    if(gameplaySound&&audioGuard.active){auto p=enemy.brain.follower().state().feet;p[1]+=1.45f;gameSound.cue(game::Cue::enemy,p);}
                    if(effectsScene){
                        auto from=enemy.brain.follower().state().feet,to=player.state().feet;from[1]+=1.45f;to[1]+=1.2f;
                        if(!effects.enemyPulse(from,to))return 1;
                    }
                    std::cout<<"AI_PULSE id="<<name<<" hp="<<result.damage.before<<"->"<<result.damage.after<<" result="<<game::healthResultName(result.damage.result)<<'\n';
                    weaponFeedback="ENEMY PULSE - HP "+std::to_string(result.damage.after);weaponFeedbackUntil=now+650;
                    if(result.damage.result==game::HealthResult::killed){
                        useRequested=fireRequested=reloadRequested=false;weapon.cancelReload();interaction={};interactionFeedback.clear();
                        w=s=l=d=up=down=false;
                        std::cout<<"PLAYER DEAD\n";
                    }
                }
            }
            if(gameplaySound&&audioGuard.active&&state)gameSound.footsteps(enemy.id,entities->registry.get(enemy.id)->spec.transform.position,walking&&!state->dead(),dt);
            if(state&&!enemy.motion.update(state->dead(),enemy.hit,walking,dt,error,enemy.refined?enemy.brain.attackTime():-1)){std::cerr<<"ENEMY ANIMATION "<<error<<'\n';return 1;}
            enemy.hit=false;
        }
        routeRequest=0;
        // Refresh preview after enemy movement, keeping rendered crosshair
        // aligned with the current frame's visible world.
        if(gameplay&&playerAlive()&&relative){
            auto eye=player.state().feet;eye[1]+=1.6f;
            Camera aimView=cam;if(animated&&thirdPerson)aimView.pitch=float(followResult.pitch);
            if(!game::screenAim(combat,entities->registry,health,actor,eye,aimView.eye,aimView.forward(),collisionTree,currentAim))return 1;
            aimValid=true;
        }else aimValid=false;
        std::optional<navigation::Location> navLocation;
        if(gameplay&&!nav.triangles().empty()&&(showNavigation||reportTiming)&&!nav.locate(player.state().feet,.25,navLocation))return 1;
        Camera view=cam;
        if(animated&&thirdPerson)view.pitch=float(followResult.pitch);
        if(audioDiagnostic){
            if(!soundSpace.listener({view.eye,view.forward()}))return 1;
            soundSpace.update();
            if(audioPing){soundSpace.play("ping",audioSources.front().source);audioPing=false;}
            if(audioStress){auto quiet=audioSources.front().source;quiet.gain=.02f;for(int i=0;i<64;++i)soundSpace.play("ping",quiet);audioStress=false;}
        }
        if(gameplaySound&&audioGuard.active)soundSpace.update();
        auto nextRoom=indoor.locate(view.eye,currentRoom);
        if(nextRoom!=currentRoom){
            currentRoom=nextRoom;
            const auto *room=indoor.find(currentRoom);
            std::cout<<"ROOM CAMERA "<<(room?room->name:"outside")<<'\n';
        }
        material::Fog f;if(fog)f={{.10f,.12f,.15f},2,20};
        auto vp=view.viewProjection(float(config.width)/config.height);
        const auto visibilityStart=bench?Clock::now():Clock::time_point{};
        auto selected=selectNodes(a.scene,indoor,currentRoom,view,float(config.width)/config.height,optimize&&worldValid,gameplay,&containment);
        const auto visibilityEnd=bench?Clock::now():Clock::time_point{};
        const auto &vis=selected.rooms;auto &mask=selected.mask;auto &visibleNodes=selected.nodes;
        if(shutterControl&&indoor.portal(shutterPortal)->open){
            if(mask.empty())mask.assign(a.scene.nodes.size(),1);
            if(mask[shutterNode]){mask[shutterNode]=0;--visibleNodes;}
        }
        if(gameplay&&!inventory.keys().empty()){
            if(mask.empty())mask.assign(a.scene.nodes.size(),1);
            inventory.applyVisibility(mask,visibleNodes,*entities);
        }
        if(gameplay&&combat.count()){
            if(mask.empty())mask.assign(a.scene.nodes.size(),1);
            combat.applyVisibility(*entities,health,mask,visibleNodes);
        }
        size_t activeLights=0;
        SceneDrawTiming sceneTiming;
        if(bench&&!r->setSubmissionProfiling(true)){
            std::cerr<<"BENCHMARK ABORT submission profiling unavailable\n";return 1;
        }
        auto queueStart=Clock::now();
        const ScheduleView scheduleView{vp,config.width,config.height};
        auto draws=res.draws(view.eye,view.forward(),float(now-start)/1000,f,lightmaps,cull,mask,
            dynamicLights?std::span<const world::SceneLight>(authoredLights):std::span<const world::SceneLight>{},&indoor,&activeLights,gameplay?std::span<const Vec3>(doors.offsets()):std::span<const Vec3>{},bench?&sceneTiming:nullptr,!bench||bench->reuseQueue,bench&&bench->passScheduling?&scheduleView:nullptr);
        const auto sceneDrawEnd=bench?Clock::now():Clock::time_point{};
        bool showAvatar=animated&&thirdPerson&&!followResult.fallback;
        if(showAvatar){
            if(!avatarRes.update(avatar,avatarMotion,player.state().feet,error)){std::cerr<<"AVATAR POSE ERROR "<<error<<'\n';return 1;}
            auto characterDraws=avatarRes.draws(float(now-start)/1000,f,cull);
            // Course is opaque; full cross-object transparent ordering deferred.
            draws.insert(draws.end(),characterDraws.begin(),characterDraws.end());
        }
        for(auto& enemy:enemies){
            const auto* e=entities->registry.get(enemy.id);
            if(!e||!e->spec.enabled)continue;
            auto feet=e->spec.transform.position;
            auto model=identity();
            float yaw=enemy.autonomous?enemy.brain.yaw():enemy.routed?enemy.follower.yaw():3.14159265f;
            model[0]=model[10]=std::cos(yaw);model[2]=std::sin(yaw);model[8]=-model[2];
            for(int j=0;j<3;++j)model[12+j]=feet[j];
            if(!enemy.resources->updatePose(enemyAsset.avatar,enemy.motion.animation(),model,feet,error)){std::cerr<<"ENEMY POSE "<<error<<'\n';return 1;}
            auto enemyDraws=enemy.resources->draws(float(now-start)/1000,f,cull);
            draws.insert(draws.end(),enemyDraws.begin(),enemyDraws.end());
        }
        size_t particleDraws=0;
        if(particleDiagnostic){
            if(particleBurst||particleStress){
                auto burst=glow;burst.acceleration={0,-.5f,0};burst.spread={1.5f,1.5f,1.5f};
                if(!particlePool.burst(particleOrigin,burst,particleStress?2048:96))return 1;
                particleBurst=particleStress=false;
            }
            if(!particlePool.advance(dt))return 1;
            auto old=draws.size();
            if(particleVisible&&!particleRenderer.update(particlePool.live(),view.eye,view.forward(),draws,error)){std::cerr<<"PARTICLE ERROR "<<error<<'\n';return 1;}
            particleDraws=draws.size()-old;
        }
        if(effectsScene){
            if(!effects.advance(dt))return 1;
            auto old=draws.size();
            if(particleVisible&&!particleRenderer.update(effects.pool().live(),view.eye,view.forward(),draws,error)){std::cerr<<"FX ERROR "<<error<<'\n';return 1;}
            particleDraws=draws.size()-old;
        }
        auto queueEnd=Clock::now();
        r->beginFrame(vp,view.eye,{24,29,35});
        const auto beginFrameEnd=bench?Clock::now():Clock::time_point{};
        for(const auto &draw:draws)r->draw(draw);
        const auto submitEnd=bench?Clock::now():Clock::time_point{};
        // Exclude endFrame's optional full-screen processing draw.
        const auto submission=bench?r->submissionTiming():SubmissionTiming{};
        if(bench)r->setSubmissionProfiling(false);
        ++frames;if(now-report>=1000){
            fps=unsigned(frames*1000ull/(now-report));frames=0;report=now;
            if(sampleCount){frameMs=frameSum/sampleCount;queueMs=queueSum/sampleCount;presentMs=presentSum/sampleCount;fenceMs=fenceSum/sampleCount;renderPresentMs=renderPresentSum/sampleCount;}
            frameSum=queueSum=presentSum=fenceSum=renderPresentSum=0;sampleCount=0;
            if(reportTiming&&walkMode)std::cout<<"WALK mode="<<(thirdPerson?"third":"first")<<" feet="<<player.state().feet[0]<<","<<player.state().feet[1]<<","<<player.state().feet[2]<<" grounded="<<player.state().grounded<<" blocked="<<movement.blocked<<" stuck="<<movement.stuck<<" boom="<<cameraResult.distance<<" anchorBlocked="<<cameraResult.anchorBlocked<<" obstructed="<<cameraResult.obstructed<<" limit="<<cameraResult.limit<<" radius="<<cameraResult.radiusUsed<<" reducedRadius="<<cameraResult.reducedRadius<<" pitch="<<cam.pitch<<" effectivePitch="<<view.pitch<<" adjusted="<<followResult.adjusted<<" fallback="<<followResult.fallback<<'\n';
            if(reportTiming&&gameplay){
                for(const auto& trigger:triggers.states())std::cout<<"TRIGGER_STATE id="<<entities->registry.get(trigger.entity)->spec.name<<" inside="<<trigger.inside<<" fired="<<trigger.fired<<'\n';
                auto rebuilds=doors.rebuildCount();
                std::cout<<"MECHANISM_TIMING meanMs="<<(mechanismSamples?mechanismSum/mechanismSamples:0)
                    <<" rebuilds="<<(rebuilds>=lastRebuilds?rebuilds-lastRebuilds:rebuilds)<<" triangles="<<collisionTree.triangleCount()<<'\n';
                const auto* hp=health.find(entities->registry,actor);
                std::cout<<"HEALTH id="<<entities->registry.get(actor)->spec.name<<" hp="<<hp->current<<" max="<<hp->maximum<<" dead="<<hp->dead()<<'\n';
                for(auto id:entities->registry.snapshot(game::EntityKind::enemy)){
                    if(auto* state=health.find(entities->registry,id))
                        std::cout<<"TARGET_STATE id="<<entities->registry.get(id)->spec.name<<" hp="<<state->current<<" dead="<<state->dead()<<'\n';
                }
                for(const auto& enemy:enemies)std::cout<<"ENEMY_ANIM id="<<entities->registry.get(enemy.id)->spec.name
                    <<" state="<<enemyMotionName(enemy.motion.state())<<" time="<<enemy.motion.animation().playback().time<<'\n';
                for(const auto& enemy:enemies)if(enemy.autonomous){
                    auto p=enemy.brain.follower().state().feet;
                    std::cout<<"AI_STATE id="<<entities->registry.get(enemy.id)->spec.name<<" state="<<game::brainName(enemy.brain.state())
                        <<" visible="<<enemy.seesPlayer<<" feet="<<p[0]<<","<<p[1]<<","<<p[2]<<'\n';
                }
                for(const auto& enemy:enemies)if(enemy.routed){
                    auto p=enemy.follower.state().feet;
                    std::cout<<"ROUTE_STATE id=route_automaton result="<<navigation::routeName(enemy.follower.status())
                        <<" waypoint="<<enemy.follower.waypoint()<<" feet="<<p[0]<<","<<p[1]<<","<<p[2]<<'\n';
                }
                if(!nav.triangles().empty()){
                    if(nav.doorCount())std::cout<<"NAV_DOORS count="<<nav.doorCount()<<" revision="<<nav.revision()<<'\n';
                    std::cout<<"NAV_LOCATION ";
                    if(navLocation)std::cout<<"triangle="<<navLocation->triangle<<" component="<<navLocation->component<<" y="<<navLocation->point[1];
                    else std::cout<<"OFF_MESH";
                    std::cout<<'\n';
                }
                std::cout<<"WEAPON_STATE loaded="<<weapon.state().loaded<<" reserve="<<weapon.state().reserve
                    <<" cooldown="<<weapon.state().cooldownLeft<<" reload="<<weapon.state().reloadLeft<<" shots="<<weapon.state().sequence<<'\n';
                std::cout<<"INVENTORY count="<<inventory.keys().size();
                for(const auto& key:inventory.keys())std::cout<<" "<<key;
                std::cout<<'\n';
            }
            mechanismSum=0;mechanismSamples=0;lastRebuilds=doors.rebuildCount();
            if(reportTiming&&gameplay)for(const auto& door:doors.states())std::cout<<(door.elevator?"LIFT_STATE id=":"DOOR_STATE id=")<<entities->registry.get(door.entity)->spec.name<<" fraction="<<door.fraction<<" requested="<<door.openRequested<<" blocked="<<door.blocked<<" carrying="<<door.carrying<<" locked="<<door.locked<<'\n';
            if(reportTiming&&animated)std::cout<<"ANIM state="<<motionName(avatarMotion.motion())<<" time="<<avatarMotion.animation().playback().time<<" blend="<<avatarMotion.animation().blendWeight()<<" speed="<<avatarMotion.speed()<<" yaw="<<avatarMotion.yaw()<<" visible="<<showAvatar<<'\n';
            if(reportTiming&&gameplaySound){const auto& s=soundSpace.stats();std::cout<<"GAME_AUDIO voices="<<soundSpace.voices().size()<<" capacity=32 started="<<s.started<<" finished="<<s.finished<<" dropped="<<s.dropped<<" rejected="<<gameSound.stats().rejected<<" muted="<<soundSpace.muted()<<" ambient="<<gameSound.ambientEnabled()<<" available="<<audioGuard.active<<" frames="<<audioFrames.load()<<" leftPeak="<<leftPeak.load()<<" rightPeak="<<rightPeak.load();for(size_t i=0;i<game::cueCount;++i)std::cout<<" "<<game::cueName(game::Cue(i))<<"="<<gameSound.stats().events[i];std::cout<<'\n';}
            if(reportTiming&&audioDiagnostic){const auto& s=soundSpace.stats();std::cout<<"SPATIAL_STATE voices="<<soundSpace.voices().size()<<" capacity="<<spatial::maxVoices<<" sounds="<<soundSpace.sounds()<<" started="<<s.started<<" finished="<<s.finished<<" dropped="<<s.dropped<<" muted="<<soundSpace.muted()<<" frames="<<audioFrames.load()<<" leftPeak="<<leftPeak.load()<<" rightPeak="<<rightPeak.load()<<'\n';
                for(size_t i=0;i<audioLoops.size();++i)for(const auto& v:soundSpace.voices())if(v.handle==audioLoops[i])std::cout<<"SPATIAL_SOURCE id="<<audioSources[i].id<<" distance="<<v.mix.distance<<" gain="<<v.mix.gain<<" pan="<<v.mix.pan<<'\n';}
            if(reportTiming&&effectsScene){const auto& p=effects.pool().stats();const auto& e=effects.stats();std::cout<<"FX_STATE live="<<effects.pool().live().size()<<" capacity="<<effects.pool().capacity()<<" emitters="<<effects.emitters()<<" shots="<<e.shots<<" world="<<e.world<<" targets="<<e.targets<<" misses="<<e.misses<<" enemyPulses="<<e.enemyPulses<<" deaths="<<e.deaths<<" dropped="<<p.dropped<<" draws="<<particleDraws<<'\n';}
            if(reportTiming&&particleDiagnostic){const auto& p=particlePool.stats();std::cout<<"PARTICLE_STATE live="<<particlePool.live().size()<<" capacity="<<particlePool.capacity()<<" spawned="<<p.spawned<<" expired="<<p.expired<<" dropped="<<p.dropped<<" ticks="<<p.ticks<<" draws="<<particleDraws<<'\n';}
            if(reportTiming)std::cout<<std::fixed<<std::setprecision(3)<<"SCENE_TIMING fps="<<fps<<" frameMs="<<frameMs<<" queueMs="<<queueMs
                <<" endFrameMs="<<presentMs<<" fenceWaitMs="<<fenceMs<<" renderPresentMs="<<renderPresentMs<<" vsync="<<(display.vsync?1:0)<<" nodes="<<visibleNodes<<" draws="<<draws.size()<<" rooms="<<(vis.unrestricted?indoor.rooms.size():vis.rooms.size())
                <<" vis="<<(optimize?"on":"off")<<" lights="<<(dynamicLights?"on":"off")<<" maps="<<(lightmaps?"on":"off")
                <<" eye="<<cam.eye[0]<<","<<cam.eye[1]<<","<<cam.eye[2]
                <<" dir="<<view.forward()[0]<<","<<view.forward()[1]<<","<<view.forward()[2]
                <<" resolution="<<config.width<<"x"<<config.height<<'\n';
        }
        std::fill(overlay.pixels.begin(),overlay.pixels.end(),uint8_t(0));
        if(!gameplay||debugHud||showNavigation){
        reluva::font::drawText(overlay,8,8,std::string(gameplaySound?"RETROGIVA M9.7 AUDIO FX | ":audioDiagnostic?"RETROGIVA M9.5 AUDIO | ":particleDiagnostic?"RETROGIVA M9.3 PARTICLES | ":effectsScene?"RETROGIVA M9.4 FX | ":gameplay?"RETROGIVA M9.2 | ":animated?"RETROGIVA M6.7 | ":walkMode?"RETROGIVA M5.8.1 | ":"RETROGIVA M4.8.1 | ")+std::to_string(fps)+" FPS | DRAWS "+std::to_string(draws.size()),{255,255,255});
        reluva::font::drawText(overlay,8,21,std::string("M LIGHTMAPS ")+(lightmaps?"ON":"OFF")+" | G FOG "+(fog?"ON":"OFF")+" | C CULL "+(cull?"ON":"OFF"),{255,220,160});
        const auto *room=indoor.find(currentRoom);
        reluva::font::drawText(overlay,8,34,std::string("ROOM ")+(worldValid?(room?room->name:"OUTSIDE"):"INVALID WORLD") ,{255,220,160});
        reluva::font::drawText(overlay,8,47,std::string("V VIS ")+(optimize?(vis.unrestricted?"FALLBACK":"ON"):"OFF")+" | ROOMS "+std::to_string(vis.unrestricted?indoor.rooms.size():vis.rooms.size())+"/"+std::to_string(indoor.rooms.size()),{255,220,160});
        reluva::font::drawText(overlay,8,60,"NODES "+std::to_string(visibleNodes)+"/"+std::to_string(a.scene.renderInstances.size()),{255,220,160});
        reluva::font::drawText(overlay,8,73,std::string("H LIGHTS ")+(dynamicLights?"ON":"OFF")+" | SOURCES "+std::to_string(authoredLights.size())+" | MAX/DRAW "+std::to_string(activeLights),{255,220,160});
        reluva::font::drawText(overlay,8,86,std::string("O SHUTTER ")+(shutterControl?(indoor.portal(shutterPortal)->open?"OPEN":"CLOSED"):"N/A")+" | T TIMING "+(reportTiming?"ON":"OFF"),{255,220,160});
        if(walkMode){
            reluva::font::drawText(overlay,8,99,std::string(thirdPerson?(followResult.fallback?"AUTO FIRST PERSON":"THIRD PERSON"):"FIRST PERSON")+" | "+(player.state().grounded?"GROUNDED":"AIRBORNE")+" | "+(movement.stuck?"STUCK":movement.blocked?"BLOCKED":"CLEAR"),{255,220,160});
            reluva::font::drawText(overlay,8,112,std::string("BOOM ")+std::to_string(cameraResult.distance)+" | "+(cameraResult.anchorBlocked?"ANCHOR BLOCKED":cameraResult.obstructed?"OBSTRUCTED":"CLEAR"),{255,220,160});
        }
        if(animated)reluva::font::drawText(overlay,8,125,std::string("ANIM ")+motionName(avatarMotion.motion())+" | "+(showAvatar?"VISIBLE":"HIDDEN")+(followResult.adjusted?" | CAMERA ADJUSTED":""),{255,220,160});
        if(gameplay){
            // Diagnostic overlay: homogeneous clipping before screen rasterization.
            // Intentionally x-ray (no scene depth), never added to collision/render meshes.
            if(showNavigation&&!nav.triangles().empty()){
                auto project=[&](const Vec3& p){
                    std::array<double,4> q{};
                    for(int j=0;j<4;++j)q[j]=vp[j]*p[0]+vp[j+4]*(p[1]+.015f)+vp[j+8]*p[2]+vp[j+12];
                    return q;
                };
                auto line=[&](const Vec3& a,const Vec3& b,size_t component,bool boundary){
                    auto p=project(a),q=project(b);
                    double lo=0,hi=1;
                    auto clip=[&](double x,double y){
                        if(x<0&&y<0)return false;
                        if(x<0)lo=std::max(lo,x/(x-y));
                        if(y<0)hi=std::min(hi,x/(x-y));
                        return lo<=hi;
                    };
                    if(!clip(p[3]-.001,q[3]-.001))return;
                    for(int j=0;j<2;++j)if(!clip(p[3]+p[j],q[3]+q[j])||!clip(p[3]-p[j],q[3]-q[j]))return;
                    auto screen=[&](double t){
                        double z=p[3]+t*(q[3]-p[3]);
                        return std::array<double,2>{( .5+.5*(p[0]+t*(q[0]-p[0]))/z)*(overlay.w-1),
                            (.5-.5*(p[1]+t*(q[1]-p[1]))/z)*(overlay.h-1)};
                    };
                    auto x=screen(lo),y=screen(hi);
                    int steps=int(std::ceil(std::max(std::abs(y[0]-x[0]),std::abs(y[1]-x[1]))));
                    for(int i=0;i<=steps;++i){
                        double t=steps?double(i)/steps:0;
                        int px=int(std::lround(x[0]+t*(y[0]-x[0]))),py=int(std::lround(x[1]+t*(y[1]-x[1])));
                        if(px<0||py<0||px>=overlay.w||py>=overlay.h)continue;
                        auto k=size_t(py)*overlay.pitch+size_t(px)*4;
                        overlay.pixels[k]=component==3?70:component==1?60:255;overlay.pixels[k+1]=component==3?170:boundary?240:155;
                        overlay.pixels[k+2]=component==3?255:component==1?110:70;overlay.pixels[k+3]=255;
                    }
                };
                // Bound debug cost independently of the import budget.
                size_t count=std::min(size_t(2000),nav.triangles().size());
                for(size_t i=0;i<count;++i){
                    const auto& t=nav.triangles()[i];
                    for(size_t j=0;j<3;++j)if(t.neighbours[j]==navigation::noTriangle||t.neighbours[j]>i)
                        line(t.vertices[j],t.vertices[(j+1)%3],t.component,t.neighbours[j]==navigation::noTriangle);
                }
                for(const auto& enemy:enemies)if(enemy.routed){
                    const auto& points=enemy.follower.route().points;
                    size_t first=enemy.follower.waypoint();
                    if(enemy.follower.status()==navigation::RouteStatus::following&&first<points.size()){
                        line(enemy.follower.state().feet,points[first],3,true);
                        for(size_t j=first+1;j<points.size()&&j<first+2000;++j)line(points[j-1],points[j],3,true);
                    }
                    reluva::font::drawText(overlay,8,255,std::string("ROUTE ")+navigation::routeName(enemy.follower.status())+" | 1 LAND 2 HOME 3 ISLAND 4 RIGHT",{160,220,255});
                }
                for(const auto& enemy:enemies)if(enemy.autonomous){
                    const auto& follower=enemy.brain.follower();const auto& points=follower.route().points;size_t first=follower.waypoint();
                    if(follower.status()==navigation::RouteStatus::following&&first<points.size()){
                        line(follower.state().feet,points[first],3,true);
                        for(size_t j=first+1;j<points.size()&&j<first+2000;++j)line(points[j-1],points[j],3,true);
                    }
                }
                std::string status="NAV "+std::to_string(nav.triangles().size())+" TRI / "+std::to_string(nav.components())+" ISLANDS | ";
                status+=navLocation?"ON MESH "+std::to_string(navLocation->component):"OFF MESH";
                reluva::font::drawText(overlay,8,242,status,{160,255,180});
            }
            // Screen-centred crosshair, with a dark outline for contrast.
            // Green means the actual eye-origin pulse reaches a living target.
            // Amber marks an obstructing world hit; white indicates empty space.
            if(aimValid){
                int cx=overlay.w/2,cy=overlay.h/2;
                auto pixel=[&](int px,int py,int red,int green,int blue){
                    if(px<0||py<0||px>=overlay.w||py>=overlay.h)return;
                    auto i=size_t(py)*overlay.pitch+size_t(px)*4;
                    overlay.pixels[i]=uint8_t(red);overlay.pixels[i+1]=uint8_t(green);overlay.pixels[i+2]=uint8_t(blue);overlay.pixels[i+3]=255;
                };
                int red=230,green=245,blue=230;
                if(currentAim.preview.kind==game::HitKind::target){red=85;green=255;blue=125;}
                else if(currentAim.preview.kind==game::HitKind::world){red=255;green=190;blue=80;}
                for(int k=3;k<=8;++k){
                    for(int o=-1;o<=1;++o){
                        pixel(cx-k,cy+o,15,15,15);pixel(cx+k,cy+o,15,15,15);
                        pixel(cx+o,cy-k,15,15,15);pixel(cx+o,cy+k,15,15,15);
                    }
                }
                for(int k=3;k<=7;++k){
                    pixel(cx-k,cy,red,green,blue);pixel(cx+k,cy,red,green,blue);
                    pixel(cx,cy-k,red,green,blue);pixel(cx,cy+k,red,green,blue);
                }
                pixel(cx,cy,red,green,blue);
                if(currentAim.preview.kind==game::HitKind::target){
                    const auto* target=entities->registry.get(currentAim.preview.target);
                    const auto* hp=health.find(entities->registry,currentAim.preview.target);
                    if(target&&hp)reluva::font::drawText(overlay,8,281,target->spec.name+" HP "+std::to_string(hp->current),{160,255,180});
                }
            }
            if(interaction.entity){
                auto* target=entities->registry.get(interaction.entity);
                reluva::font::drawText(overlay,8,138,std::string("E: ")+(doors.find(interaction.entity)?(doors.find(interaction.entity)->elevator?(doors.find(interaction.entity)->openRequested?"LOWER":"RAISE"):doors.find(interaction.entity)->locked?"LOCKED":doors.find(interaction.entity)->openRequested?"CLOSE":"OPEN"):game::interactionVerb(target->spec.kind))+" "+target->spec.name,{160,255,180});
            }
            if(shoulderAim&&thirdPerson)reluva::font::drawText(overlay,8,307,shoulderClear?"SHOULDER AIM | X CAMERA":"AIM CAMERA FALLBACK | X CAMERA",{160,220,255});
            int aiRow=255;
            for(const auto& enemy:enemies)if(enemy.autonomous&&aiRow<config.height-45){
                reluva::font::drawText(overlay,8,aiRow,entities->registry.get(enemy.id)->spec.name+" "+game::brainName(enemy.brain.state()),{160,220,255});
                aiRow+=13;
            }
            const auto* hp=health.find(entities->registry,actor);
            reluva::font::drawText(overlay,8,203,"HP "+std::to_string(hp->current)+"/"+std::to_string(hp->maximum)+" | J DAMAGE / N HEAL",{255,220,160});
            std::string ammo="PULSE "+std::to_string(weapon.state().loaded)+"/"+std::to_string(weapon.state().reserve)+" | LMB FIRE / F RELOAD";
            if(weapon.state().reloadLeft>0)ammo+=" RELOADING";
            reluva::font::drawText(overlay,8,216,ammo,{255,220,160});
            if(now<weaponFeedbackUntil&&playerAlive())reluva::font::drawText(overlay,8,229,weaponFeedback,{160,255,180});
            if(integrated&&!completed&&playerAlive()){
                size_t remaining=0;for(auto id:entities->registry.snapshot(game::EntityKind::enemy))if(health.canAct(entities->registry,id))++remaining;
                reluva::font::drawText(overlay,8,294,"AUTOMATA REMAINING "+std::to_string(remaining),{255,220,160});
            }
            if(hp->dead())reluva::font::drawText(overlay,8,190,"PLAYER DEAD - R RESTART",{255,100,100});
            else if(completed)reluva::font::drawText(overlay,8,190,"OBJECTIVE COMPLETE - EXIT REACHED",{160,255,180});
            std::string keys="KEYCARDS "+std::to_string(inventory.keys().size())+":";
            for(const auto& key:inventory.keys()){
                if(keys.size()+key.size()+1>48){keys+=" ...";break;}
                keys+=" "+key;
            }
            if(inventory.keys().empty())keys+=" NONE";
            reluva::font::drawText(overlay,8,177,keys,{255,220,160});
            for(const auto& door:doors.states())if(door.blocked){
                reluva::font::drawText(overlay,8,164,door.elevator?"LIFT BLOCKED - CLEAR PATH":"DOOR BLOCKED - CLEAR PATH",{255,160,100});break;
            }
            if(now<feedbackUntil&&!interactionFeedback.empty())reluva::font::drawText(overlay,8,151,interactionFeedback,{255,220,160});
        }
        reluva::font::drawText(overlay,8,config.height-28,gameplay?"WASD WALK / E INTERACT / B CAMERA / R RESET":walkMode?"WASD WALK / B CAMERA / MOUSE LOOK / R RESET":"WASD FLY / Q E DOWN UP / MOUSE LOOK / R RESET",{255,255,255});
        reluva::font::drawText(overlay,8,config.height-15,"P COLOR / K CAPTURE / U FULLSCREEN / TAB / ESC",{255,255,255});
        if(particleDiagnostic){
            reluva::font::drawText(overlay,8,112,"PARTICLES "+std::to_string(particlePool.live().size())+" / "+std::to_string(particlePool.capacity())+" | BATCHES "+std::to_string(particleDraws),{160,255,180});
            reluva::font::drawText(overlay,8,125,"Z SHOW | I EMIT | L BURST | 8 STRESS | R RESET",{160,255,180});
        }
        if(effectsScene)reluva::font::drawText(overlay,8,320,"FX "+std::to_string(effects.pool().live().size())+" / 1024 | Z SHOW | I EMIT",{160,255,180});
        if(audioDiagnostic){reluva::font::drawText(overlay,8,112,"VOICES "+std::to_string(soundSpace.voices().size())+" / 32 | "+(soundSpace.muted()?"MUTED":"AUDIBLE"),{160,255,180});
            reluva::font::drawText(overlay,8,125,"Z MUTE | I LOOPS | L PING | 8 STRESS | R RESET",{160,255,180});}
        if(gameplaySound)reluva::font::drawText(overlay,8,333,std::string("AUDIO ")+(audioGuard.active?(soundSpace.muted()?"MUTED":"ON"):"UNAVAILABLE")+" | 6 MUTE | 7 AMBIENT",{160,255,180});
        }
        if(gameplay){
            const auto* hp=health.find(entities->registry,actor);
            if(hudPreviousHp>=0&&hp->current<hudPreviousHp)hudDamage=1;
            else hudDamage=std::max(0.,hudDamage-dt/.35);
            hudPreviousHp=hp->current;
            if(!debugHud&&!showNavigation){
                hud::State model;model.hp=hp->current;model.maxHp=hp->maximum;model.dead=hp->dead();model.complete=completed;model.damageFlash=hudDamage;
                const auto& ws=weapon.state();model.loaded=ws.loaded;model.reserve=ws.reserve;model.capacity=weapon.config().capacity;
                model.reloadLeft=ws.reloadLeft;model.reloadSeconds=weapon.config().reloadSeconds;
                model.keys.assign(inventory.keys().begin(),inventory.keys().end());
                model.muted=gameplaySound&&soundSpace.muted();model.audioUnavailable=gameplaySound&&!audioGuard.active;
                auto playerRoom=indoor.locate(player.state().feet,world::noRoom);if(const auto* room=indoor.find(playerRoom))model.room=room->name;
                size_t remaining=0;for(auto id:entities->registry.snapshot(game::EntityKind::enemy))if(health.canAct(entities->registry,id))++remaining;
                if(entities->registry.find("finish_zone")){
                    const auto* security=doors.find(entities->registry.find("security_gate"));
                    if(integrated&&remaining)model.objective="DEFEAT AUTOMATA: "+std::to_string(remaining)+" REMAINING";
                    else if(!inventory.has("red"))model.objective="FIND THE RED ACCESS KEY";
                    else if(security&&security->locked)model.objective="UNLOCK SECURITY GATE";
                    else model.objective="REACH THE CONTROL ROOM EXIT";
                }else model.objective=remaining?"DEFEAT AUTOMATA: "+std::to_string(remaining)+" REMAINING":"EXPLORE THE FACILITY";
                if(aimValid)model.aim=currentAim.preview.kind==game::HitKind::target?hud::Aim::target:currentAim.preview.kind==game::HitKind::world?hud::Aim::world:hud::Aim::clear;
                if(interaction.entity){const auto* target=entities->registry.get(interaction.entity);const auto* door=doors.find(interaction.entity);
                    if(target)model.prompt=std::string("E - ")+(door?(door->elevator?(door->openRequested?"LOWER":"RAISE"):door->locked?"LOCKED":door->openRequested?"CLOSE":"OPEN"):game::interactionVerb(target->spec.kind))+" "+target->spec.name;
                }
                if(now<feedbackUntil)model.feedback=interactionFeedback;
                else if(now<weaponFeedbackUntil)model.feedback=weaponFeedback;
                for(const auto& door:doors.states())if(door.blocked){model.feedback=door.elevator?"LIFT BLOCKED - CLEAR PATH":"DOOR BLOCKED - CLEAR PATH";break;}
                if(completed)model.objective="OBJECTIVE COMPLETE";
                if(!hud::draw(overlay,model)){std::cerr<<"HUD ERROR\n";return 1;}
            }
        }
        if(gameplay&&now<saveUntil)reluva::font::drawText(overlay,8,config.height/2-42,saveNotice,{255,220,160});
        if(capture)r->captureNextFrame();
        auto presentStart=Clock::now();r->endFrame(&overlay);auto presentEnd=Clock::now();
        if(capture){
            capture=false;std::vector<uint8_t> pixels;std::filesystem::path p;
            do{p="scene-capture-"+std::to_string(++captures)+".ppm";}while(std::filesystem::exists(p));
            if(r->takeCapture(pixels)&&retro::writePpm(p,config.width,config.height,pixels))std::cout<<"Captured "<<p.string()<<'\n';else std::cerr<<"Capture failed\n";
        }
        if(display.vsync)sys.delayMillis(1);
        // CPU timings include capture overhead when capture is requested.
        auto frameEnd=Clock::now();
        using Millis=std::chrono::duration<double,std::milli>;
        frameSum+=Millis(frameEnd-frameStart).count();queueSum+=Millis(queueEnd-queueStart).count();
        presentSum+=Millis(presentEnd-presentStart).count();const auto gpuTiming=r->frameTiming();fenceSum+=gpuTiming.fenceWaitMs;renderPresentSum+=gpuTiming.renderPresentMs;++sampleCount;
        if(bench&&frameStart>=measureStart){
            if(benchmarkSamples.size()>=benchmark::maxSamples){std::cerr<<"BENCHMARK ABORT sample limit\n";return 1;}
            if(benchmarkSamples.empty())firstMeasured=frameStart;
            lastMeasured=frameEnd;
            benchmarkSamples.push_back({Millis(frameEnd-frameStart).count(),Millis(queueEnd-queueStart).count(),
                Millis(presentEnd-presentStart).count(),gpuTiming.fenceWaitMs,gpuTiming.renderPresentMs,
                draws.size(),visibleNodes,vis.unrestricted?indoor.rooms.size():vis.rooms.size(),
                Millis(frameStart-firstMeasured).count(),cam.yaw,
                 Millis(visibilityEnd-visibilityStart).count(),Millis(queueStart-visibilityEnd).count(),
                 Millis(sceneDrawEnd-queueStart).count(),Millis(queueEnd-sceneDrawEnd).count(),Millis(submitEnd-queueEnd).count(),
                 sceneTiming.lightingMs,sceneTiming.materialMs,sceneTiming.orderingMs,
                 Millis(beginFrameEnd-queueEnd).count(),submission.drawPrepareMs,submission.drawFlushMs,submission.drawPipelineMs,submission.drawBindingMs,submission.uniformPackMs,submission.uniformPushMs,submission.drawEncodeMs,
                 submission.pipelineLookups,submission.pipelineFastHits,submission.pipelineMapHits,submission.pipelineCreates,submission.pipelineBinds,
                 submission.vertexBinds,submission.vertexRepeatSamePipeline,submission.vertexRepeatAcrossPipeline,submission.indexBinds,submission.indexRepeatSamePipeline,submission.indexRepeatAcrossPipeline,submission.paletteBinds,submission.paletteRepeatSamePipeline,submission.paletteRepeatAcrossPipeline,submission.samplerBinds,submission.samplerRepeatSamePipeline,submission.samplerRepeatAcrossPipeline,
                 submission.samplerSkipSamePipeline,submission.samplerSkipAcrossPipeline,submission.materialPasses,sceneTiming.schedule.eligibleGroups,sceneTiming.schedule.groupedGroups,sceneTiming.schedule.batches,sceneTiming.schedule.groupedDraws});
            if(frameEnd>=measureEnd){benchmarkComplete=true;break;}
        }
    }
    if(bench)std::cerr<<"BENCHMARK SHUTDOWN measurement_finished\n";
    sys.setRelativeMouse(false);
    if(bench){
        if(!benchmarkComplete){std::cerr<<"BENCHMARK ABORT interrupted\n";return 1;}
        benchmark::Summary summary;
        benchmarkInfo.wallMs=std::chrono::duration<double,std::milli>(lastMeasured-firstMeasured).count();
        if(!benchmark::summarize(benchmarkSamples,summary)||!benchmark::write(bench->output,benchmarkSamples,error)||
           !benchmark::writeMetadata(*bench,benchmarkInfo,summary,error)){
            std::cerr<<"BENCHMARK ERROR "<<error<<'\n';return 1;
        }
        std::cout<<std::fixed<<std::setprecision(3)<<"BENCHMARK PASS frames="<<summary.frames<<" measuredMs="<<summary.totalMs<<" fps="<<summary.fps
            <<" wallMs="<<benchmarkInfo.wallMs<<" wallFps="<<1000*summary.frames/benchmarkInfo.wallMs<<" meanMs="<<summary.meanMs<<" p50Ms="<<summary.p50Ms<<" p95Ms="<<summary.p95Ms<<" p99Ms="<<summary.p99Ms
            <<" maxMs="<<summary.maxMs<<" low1Fps="<<summary.low1Fps<<" csv="<<bench->output.string()<<std::endl;
        std::cerr<<"BENCHMARK SHUTDOWN reports_written\n";
        if(audioGuard.active){std::cerr<<"BENCHMARK SHUTDOWN stop_audio_callback\n";sys.stopAudio();audioGuard.active=false;}
        std::cerr<<"BENCHMARK SHUTDOWN drain_gpu_before_resources\n";
        if(!sys.quiesceGraphics())return 1;
        std::cerr<<"BENCHMARK SHUTDOWN release_scene_resources\n";
    }
    return 0;
}
}
