// SPDX-License-Identifier: GPL-3.0-or-later
#include "graphics/binding_observation.h"
#include <array>
#include <utility>
#include <iostream>
using namespace reluva::gfx;
int main(){
    BindingObservation<std::pair<int,int>> sampler;
    uint64_t calls=0,same=0,across=0;
    auto observe=[&](int texture,int samplerId){
        countBinding(sampler,std::pair{texture,samplerId},calls,same,across);
    };
    observe(0,0);observe(0,0);
    if(calls!=2||same!=1||across!=0)return 1;
    sampler.pipelineChanged();sampler.pipelineChanged();
    observe(0,0);
    if(across!=1||same!=1)return 2;
    observe(0,1);observe(1,1);
    if(same!=1||across!=1)return 3;
    sampler.pipelineChanged();sampler.clear();observe(1,1);
    if(same!=1||across!=1)return 4;
    observe(1,1);
    if(calls!=7||same!=2||across!=1)return 5;
    // Two vertex slots: either handle or offset changes the full key.
    using Key=std::array<std::pair<int,unsigned>,2>;
    BindingObservation<Key> vertex;
    Key a{{{1,0},{2,4}}},b=a;
    if(vertex.observe(a)!=BindingRepeat::changed)return 6;
    if(vertex.observe(a)!=BindingRepeat::samePipeline)return 7;
    b[1].second=8;
    if(vertex.observe(b)!=BindingRepeat::changed)return 8;
    vertex.pipelineChanged();
    if(vertex.observe(b)!=BindingRepeat::acrossPipeline)return 9;
    b[0].first=3;
    if(vertex.observe(b)!=BindingRepeat::changed)return 10;
    vertex.clear();
    if(vertex.observe(b)!=BindingRepeat::changed)return 11;
    BindingObservation<int*> palette;
    int handle=0;
    if(palette.observe(&handle)!=BindingRepeat::changed)return 12;
    palette.pipelineChanged();
    if(palette.observe(&handle)!=BindingRepeat::acrossPipeline)return 13;
    palette.clear();
    if(palette.observe(&handle)!=BindingRepeat::changed)return 14;
    std::cout<<"BINDING OBSERVATION TEST PASS\n";
}
