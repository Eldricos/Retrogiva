// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once
#include "game/weapon.h"
#include <filesystem>
#include <string>
#include <vector>
namespace retrogiva::game::save {
// Stable authored identifiers, never registry slots or pointers.
struct Actor {std::string id;Position feet{};int hp=100;};
struct Mechanism {std::string id;double fraction=0;bool requested=false,locked=false;};
struct Trigger {std::string id;bool inside=false,fired=false;};
struct Snapshot {
    std::string scene;
    Actor player;
    float yaw=0,pitch=0;
    bool thirdPerson=true,complete=false;
    WeaponState weapon;
    std::vector<Actor> enemies;
    std::vector<Mechanism> mechanisms;
    std::vector<Trigger> triggers;
    std::vector<std::string> pickups,keys;
};
constexpr size_t maxBytes=1024*1024,maxRecords=4096;
// Codec validation is structural. Runtime must separately validate scene membership,
// authored constraints and collision clearance before applying a snapshot.
bool encode(const Snapshot&,std::string&,std::string&);
bool decode(std::string_view,std::string_view expectedScene,Snapshot&,std::string&);
bool write(const std::filesystem::path&,const Snapshot&,std::string&);
bool read(const std::filesystem::path&,std::string_view expectedScene,Snapshot&,std::string&);
bool fingerprint(const std::filesystem::path&,std::string&,std::string&);
bool validate(std::string&);
// Creates and removes only an isolated, uniquely reserved temporary directory.
bool validateFilesystem(std::string&);
}
