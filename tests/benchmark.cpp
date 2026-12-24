// SPDX-License-Identifier: GPL-3.0-or-later
#include "viewer/benchmark.h"
#include <cmath>
#include <iostream>
#include <limits>
#include <sstream>
using namespace retrogiva::benchmark;
int main(){
    Options o;std::string error;
    const std::string_view good[]={"800x600","on","10","30","result.csv"};
    if(!parse(good,o,error)||o.width!=800||o.height!=600||!o.visibility||o.warmup!=10||o.seconds!=30)return 1;
    const std::string_view bad[]={"640x480","off","0","0","result.csv"};
    if(parse(bad,o,error)||o.width!=800)return 2;
    const std::string_view overflow[]={"640x480","off","99999999999999999","30","result.csv"};
    if(parse(overflow,o,error))return 3;
    std::vector<Sample> samples(100);
    for(size_t i=0;i<100;++i)samples[i].frameMs=double(i+1);
    for(auto& f:samples){f.visibilityMs=.125;f.maskMs=.25;f.sceneDrawMs=.5;f.extraDrawMs=1;f.submitMs=2;f.lightingMs=.125;f.materialMs=.25;f.orderingMs=.0625;f.cacheVisible=8;f.cacheEligible=5;f.cacheHits=4;f.cacheRebuilds=1;f.cacheFallbacks=3;f.cacheTemplateBytes=1024;}
    Summary s;
    if(!summarize(samples,s)||s.frames!=100||s.totalMs!=5050||s.meanMs!=50.5||s.p50Ms!=50||s.p95Ms!=95||s.p99Ms!=99||s.maxMs!=100||s.low1Fps!=10||std::abs(s.fps-1000/50.5)>1e-9)return 4;
    if(s.meanVisibilityMs!=.125||s.meanMaskMs!=.25||s.meanSceneDrawMs!=.5||s.meanExtraDrawMs!=1||s.meanSubmitMs!=2)return 10;
    if(s.meanLightingMs!=.125||s.meanMaterialMs!=.25||s.meanOrderingMs!=.0625)return 14;
    std::ostringstream out;if(!csv(out,samples)||!out.str().starts_with("frame,frameMs,queueMs,")||out.str().find("100,100.000000,")==std::string::npos)return 5;
    const std::string_view sweep[]={"640x480","off","0","30","result.csv","sweep"};
    if(!parse(sweep,o,error)||!o.sweep||sweepYaw(0)!=0||sweepYaw(10)!=0||std::abs(sweepYaw(5)-3.141592653589793)>1e-9)return 7;
    const std::string_view cacheOff[]={"640x480","on","0","30","result.csv","spawn","cache-off"};
    const std::string_view cacheBad[]={"640x480","on","0","30","result.csv","spawn","cache-unknown"};
    if(!parse(cacheOff,o,error)||o.materialCache||parse(cacheBad,o,error)||o.materialCache)return 19;
    if(s.totalCacheVisible!=800||s.totalCacheEligible!=500||s.totalCacheHits!=400||s.totalCacheRebuilds!=100||s.totalCacheFallbacks!=300||s.peakCacheTemplateBytes!=1024)return 20;
    RunInfo info;info.wallMs=5100;info.gpu="quote\"slash\\";
    std::ostringstream json;if(!metadata(json,o,info,s)||json.str().find("\"wallFps\"")==std::string::npos||json.str().find("quote\\\"slash\\\\")==std::string::npos)return 8;
    if(json.str().find("\"schema\":5")==std::string::npos||json.str().find("\"meanSubmitMs\":2.000000")==std::string::npos||out.str().find("yaw,visibilityMs,maskMs,sceneDrawMs,extraDrawMs,submitMs")==std::string::npos)return 11;
    if(json.str().find("\"meanLightingMs\":0.125000")==std::string::npos||json.str().find("\"meanMaterialMs\":0.250000")==std::string::npos||json.str().find("\"meanOrderingMs\":0.062500")==std::string::npos||out.str().find("submitMs,lightingMs,materialMs,orderingMs,cacheVisible,cacheEligible,cacheHits,cacheRebuilds,cacheFallbacks,cacheTemplateBytes\n")==std::string::npos)return 15;
    if(json.str().find("\"materialCache\":false")==std::string::npos||json.str().find("\"totalCacheHits\":400")==std::string::npos||json.str().find("\"peakCacheTemplateBytes\":1024")==std::string::npos)return 21;
    samples[0].cacheFallbacks=4;if(summarize(samples,s)||csv(out,samples))return 22;
    samples[0].cacheFallbacks=3;
    samples[0].lightingMs=-1;if(summarize(samples,s)||csv(out,samples))return 16;
    samples[0].lightingMs=.125;samples[0].materialMs=std::numeric_limits<double>::quiet_NaN();if(summarize(samples,s)||csv(out,samples))return 17;
    samples[0].materialMs=.25;samples[0].orderingMs=std::numeric_limits<double>::infinity();if(summarize(samples,s)||csv(out,samples))return 18;
    samples[0].orderingMs=.0625;
    samples[0].visibilityMs=-1;if(summarize(samples,s)||csv(out,samples))return 12;
    samples[0].visibilityMs=.125;samples[0].submitMs=std::numeric_limits<double>::infinity();if(summarize(samples,s)||csv(out,samples))return 13;
    samples[0].submitMs=2;
    info.wallMs=1;if(metadata(json,o,info,s))return 9;
    samples[0].frameMs=std::numeric_limits<double>::quiet_NaN();
    if(summarize(samples,s)||csv(out,samples)||summarize({},s))return 6;
    std::cout<<"BENCHMARK TEST PASS\n";return 0;
}
