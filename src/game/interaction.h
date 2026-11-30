// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once
#include "game/entity_scene.h"
#include "collision/bvh.h"
namespace retrogiva::game {
struct InteractionConfig {
    std::span<const collision::Source> sources{}; // BVH source order; optional door self-occlusion exclusion
    double reach=2.0;
    double minAlignment=.5; // cosine of horizontal half-angle (60 degrees)
};
struct InteractionTarget {
    EntityId entity;
    double distance=0,alignment=0;
};
struct InteractionEvent {
    EntityId actor,target;
    EntityKind kind=EntityKind::generic;
};
bool interactable(EntityKind);
const char* interactionVerb(EntityKind);
// Player chest origin, horizontal look direction. Uses entity origin as
// authored interaction point, not camera position or mesh bounds.
// False = invalid query; successful miss clears output.
bool selectInteraction(const Registry&,const collision::Bvh&,const Position& origin,
                       const Position& direction,const InteractionConfig&,InteractionTarget&);
// Requery on press; no trust in a stale HUD selection. No gameplay mutation.
bool requestInteraction(const Registry&,const collision::Bvh&,EntityId actor,
                        const Position& origin,const Position& direction,
                        const InteractionConfig&,std::optional<InteractionEvent>&);
}
