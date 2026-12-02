// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once
#include "common/types.h"
namespace retrogiva::hud {
enum class Aim { none,clear,world,target };
struct State {
    int hp=100,maxHp=100,loaded=6,reserve=24,capacity=6;
    double reloadLeft=0,reloadSeconds=1.2,damageFlash=0;
    bool dead=false,complete=false,muted=false,audioUnavailable=false;
    Aim aim=Aim::none;
    std::string room,objective,prompt,feedback;
    std::vector<std::string> keys;
};
// Presentation only: no gameplay mutation, no GPU resources or draw calls.
bool draw(reluva::Surface&,const State&);
bool validate(std::string&);
}
