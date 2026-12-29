// SPDX-License-Identifier: GPL-3.0-or-later
#include "graphics/pass_profile.h"
#include <iostream>
using namespace reluva::gfx;
int main(){
    PassObserver o;PassProfile p;
    auto emit=[&](MaterialPass pass,bool bound){o.observe(p,pass,bound);};
    const auto a=materialPassIndex(MaterialPass::opaqueBase),b=materialPassIndex(MaterialPass::lightmap);
    emit(MaterialPass::opaqueBase,true);
    emit(MaterialPass::lightmap,true);
    emit(MaterialPass::opaqueBase,true);
    emit(MaterialPass::opaqueBase,false);
    emit(MaterialPass::opaqueBase,true);
    o.reset();
    emit(MaterialPass::lightmap,true);
    emit(static_cast<MaterialPass>(255),true);
    if(!p.valid(7,6)||p.draws[a]!=4||p.draws[b]!=2||p.draws[0]!=1||
       p.initialBinds[a]!=1||p.initialBinds[b]!=1||p.switches[a][b]!=1||
       p.switches[b][a]!=1||p.switches[a][a]!=1||p.switches[b][0]!=1)return 1;
    if(p.valid(6,6)||p.valid(7,5))return 2;
    auto bad=p;bad.switches[materialPassIndex(MaterialPass::emissive)][a]=1;if(bad.valid(7,7))return 3;
    bad=p;bad.switches[0][a]=std::numeric_limits<uint64_t>::max();if(bad.valid(7,6))return 4;
    PassProfile total;if(!total.add(p)||!total.add(p)||!total.valid(14,12))return 5;
    total.draws[0]=std::numeric_limits<uint64_t>::max();if(total.add(p))return 6;
    PassProfile empty;if(!empty.valid(0,0))return 7;
    std::cout<<"PASS PROFILE TEST PASS\n";return 0;
}
