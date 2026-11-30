// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once
#include "game/entity.h"
#include "assets/gltf.h"
#include <memory>
namespace retrogiva::game {
// Authored metadata is separate from mutable entity state. Indices refer
// to the immutable source scene; target handles refer to this registry.
struct EntityBinding {
    EntityId entity,target;
    size_t node=0;
    std::optional<size_t> roomNode;
    std::string key,resource;
    bool visible=true;
    reluva::gfx::Mat4 authoredWorld{};
};
struct EntityScene {
    Registry registry;
    std::vector<EntityId> nodeEntities;
    std::vector<EntityBinding> bindings; // sorted by source node
    const EntityBinding* binding(EntityId)const;
};
// Build a fresh world, replacing out only on success. Existing world and
// handles remain usable on validation failure. A successful replacement
// destroys the old registry; callers must discard its handles.
// Input is a resolved active StaticScene; source must outlive node use.
bool importEntities(const assets::StaticScene&,std::unique_ptr<EntityScene>& out,std::string& error);
const char* kindName(EntityKind);
}
