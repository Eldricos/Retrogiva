// SPDX-License-Identifier: GPL-3.0-or-later
#include "graphics/pipeline_lookup.h"
#include <iostream>
#include <unordered_map>
using reluva::gfx::RecentPipelineLookup;
int main(){
    RecentPipelineLookup<int*> cache;
    int a=1,b=2,*out=&b;
    if(cache.find(0,out)||out!=&b)return 1;
    cache.remember(0,&a);
    if(!cache.find(0,out)||out!=&a)return 2;
    cache.remember(0,nullptr);
    if(!cache.find(0,out)||out!=nullptr)return 3;
    cache.clear();
    if(cache.find(0,out))return 4;
    // Exercise the full effective key, including high state bits, and
    // collision/eviction without falsely returning a different handle.
    std::unordered_map<uint32_t,int*> reference;
    for(uint32_t key=0;key<4096;++key){
        const uint32_t full=(key*0x9e3779b1u)&0x03ffffffu;
        int* value=key%3==0?nullptr:key%3==1?&a:&b;
        reference[full]=value;
        cache.remember(full,value);
        if(!cache.find(full,out)||out!=value)return 5;
        for(const auto& [old,expected]:reference)
            if(cache.find(old,out)&&out!=expected)return 6;
    }
    cache.clear();
    for(const auto& [key,value]:reference)if(cache.find(key,out))return 7;
    cache.remember(0,&b);
    if(!cache.find(0,out)||out!=&b)return 8;
    std::cout<<"PIPELINE LOOKUP TEST PASS\n";
}
