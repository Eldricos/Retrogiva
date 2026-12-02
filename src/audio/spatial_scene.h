// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once
#include "audio/spatial.h"
#include "assets/gltf.h"
namespace retrogiva::spatial {
struct Authored {std::string id,preset;Source source;};
inline bool import(const assets::StaticScene& scene,std::vector<Authored>& out,std::string& error){
    std::vector<Authored> next;
    for(const auto& n:scene.nodes){
        if(!n.active||n.metadata.kind!=assets::ObjectKind::audio_emitter)continue;
        if(n.mesh>=0||n.metadata.visible||(n.metadata.resource!="tone_low"&&n.metadata.resource!="tone_high")||next.size()>=maxVoices){
            error="Invalid diagnostic audio emitter "+n.metadata.id;return false;
        }
        Source s{{n.world[12],n.world[13],n.world[14]},.4f,1,7};Mix m;
        if(!evaluate({},s,m)){error="Invalid audio emitter position";return false;}
        next.push_back({n.metadata.id,n.metadata.resource,s});
    }
    out=std::move(next);return true;
}
inline bool setup(Space& space){
    return space.add("tone_low",diagnosticTone(220,true))&&space.add("tone_high",diagnosticTone(660,true))&&space.add("ping",diagnosticTone(880,false));
}
}
