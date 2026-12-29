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
    if(!parse(good,o,error)||o.width!=800||o.height!=600||!o.visibility||o.warmup!=10||o.seconds!=30||!o.reuseQueue||!o.pipelineFastPath||o.samplerReuse||o.uniformReuse)return 1;
    const std::string_view bad[]={"640x480","off","0","0","result.csv"};
    if(parse(bad,o,error)||o.width!=800)return 2;
    const std::string_view overflow[]={"640x480","off","99999999999999999","30","result.csv"};
    if(parse(overflow,o,error))return 3;
    std::vector<Sample> samples(100);
    for(size_t i=0;i<100;++i)samples[i].frameMs=double(i+1);
    for(auto& f:samples){f.visibilityMs=.125;f.maskMs=.25;f.sceneDrawMs=.5;f.extraDrawMs=1;f.submitMs=2;f.lightingMs=.125;f.materialMs=.25;f.orderingMs=.0625;f.fenceWaitMs=.125;f.beginFrameMs=.25;f.drawPrepareMs=.125;f.drawFlushMs=.125;f.drawPipelineMs=.125;f.drawBindingMs=.125;f.uniformPackMs=.125;f.uniformPushMs=.125;f.drawEncodeMs=.125;f.draws=10;f.pipelineLookups=9;f.pipelineFastHits=6;f.pipelineMapHits=2;f.pipelineCreates=1;f.pipelineBinds=4;f.vertexBinds=5;f.vertexRepeatSamePipeline=1;f.vertexRepeatAcrossPipeline=2;f.indexBinds=4;f.indexRepeatSamePipeline=1;f.indexRepeatAcrossPipeline=1;f.paletteBinds=3;f.paletteRepeatSamePipeline=1;f.paletteRepeatAcrossPipeline=1;f.samplerBinds=9;f.samplerRepeatSamePipeline=2;f.samplerRepeatAcrossPipeline=5;f.materialPasses.draws[0]=9;f.materialPasses.initialBinds[0]=1;f.materialPasses.switches[0][0]=3;}
    Summary s;
    if(!summarize(samples,s)||s.frames!=100||s.totalMs!=5050||s.meanMs!=50.5||s.p50Ms!=50||s.p95Ms!=95||s.p99Ms!=99||s.maxMs!=100||s.low1Fps!=10||std::abs(s.fps-1000/50.5)>1e-9)return 4;
    if(s.meanVisibilityMs!=.125||s.meanMaskMs!=.25||s.meanSceneDrawMs!=.5||s.meanExtraDrawMs!=1||s.meanSubmitMs!=2)return 10;
    if(s.meanLightingMs!=.125||s.meanMaterialMs!=.25||s.meanOrderingMs!=.0625)return 14;
    if(s.meanBeginFrameMs!=.25||s.meanDrawPrepareMs!=.125||s.meanDrawFlushMs!=.125||s.meanDrawPipelineMs!=.125||s.meanDrawBindingMs!=.125||s.meanUniformPackMs!=.125||s.meanUniformPushMs!=.125||s.meanDrawEncodeMs!=.125)return 25;
    std::ostringstream out;if(!csv(out,samples)||!out.str().starts_with("frame,frameMs,queueMs,")||out.str().find("100,100.000000,")==std::string::npos)return 5;
    const std::string_view sweep[]={"640x480","off","0","30","result.csv","sweep"};
    if(!parse(sweep,o,error)||!o.sweep||sweepYaw(0)!=0||sweepYaw(10)!=0||std::abs(sweepYaw(5)-3.141592653589793)>1e-9)return 7;
    const std::string_view retired[]={"640x480","on","0","30","result.csv","spawn","cache-off"};
    if(parse(retired,o,error)||!o.sweep)return 19;
    const std::string_view fresh[]={"640x480","on","0","30","result.csv","spawn","queue-fresh"};
    const std::string_view reuse[]={"640x480","on","0","30","result.csv","sweep","queue-reuse"};
    const std::string_view unknown[]={"640x480","on","0","30","result.csv","spawn","queue-other"};
    if(!parse(fresh,o,error)||o.reuseQueue||o.sweep||parse(unknown,o,error)||o.reuseQueue)return 21;
    if(!parse(reuse,o,error)||!o.reuseQueue||!o.sweep)return 22;
    const std::string_view mapMode[]={"640x480","on","0","30","result.csv","spawn","queue-reuse","pipeline-map"};
    const std::string_view fastMode[]={"640x480","on","0","30","result.csv","spawn","queue-reuse","pipeline-fast"};
    const std::string_view wrongMode[]={"640x480","on","0","30","result.csv","spawn","queue-reuse","pipeline-other"};
    if(!parse(mapMode,o,error)||o.pipelineFastPath||parse(wrongMode,o,error)||o.pipelineFastPath)return 30;
    if(!parse(fastMode,o,error)||!o.pipelineFastPath)return 31;
    if(s.totalPipelineLookups!=900||s.totalPipelineFastHits!=600||s.totalPipelineMapHits!=200||s.totalPipelineCreates!=100||s.totalPipelineBinds!=400)return 32;
    if(s.totalVertexBinds!=500||s.totalVertexRepeatSamePipeline!=100||s.totalVertexRepeatAcrossPipeline!=200||s.totalIndexBinds!=400||s.totalIndexRepeatSamePipeline!=100||s.totalIndexRepeatAcrossPipeline!=100||s.totalPaletteBinds!=300||s.totalPaletteRepeatSamePipeline!=100||s.totalPaletteRepeatAcrossPipeline!=100||s.totalSamplerBinds!=900||s.totalSamplerRepeatSamePipeline!=200||s.totalSamplerRepeatAcrossPipeline!=500)return 41;
    RunInfo info;info.wallMs=5100;info.gpu="quote\"slash\\";
    std::ostringstream json;if(!metadata(json,o,info,s)||json.str().find("\"wallFps\"")==std::string::npos||json.str().find("quote\\\"slash\\\\")==std::string::npos)return 8;
    if(json.str().find("\"schema\":14")==std::string::npos||json.str().find("\"meanSubmitMs\":2.000000")==std::string::npos||out.str().find("yaw,visibilityMs,maskMs,sceneDrawMs,extraDrawMs,submitMs")==std::string::npos)return 11;
    if(json.str().find("\"meanLightingMs\":0.125000")==std::string::npos||json.str().find("\"meanMaterialMs\":0.250000")==std::string::npos||json.str().find("\"meanOrderingMs\":0.062500")==std::string::npos||out.str().find("submitMs,lightingMs,materialMs,orderingMs,beginFrameMs,drawPrepareMs,drawFlushMs,drawPipelineMs,drawBindingMs,uniformPackMs,uniformPushMs,drawEncodeMs,pipelineLookups,pipelineFastHits,pipelineMapHits,pipelineCreates,pipelineBinds,vertexBinds,vertexRepeatSamePipeline,vertexRepeatAcrossPipeline,indexBinds,indexRepeatSamePipeline,indexRepeatAcrossPipeline,paletteBinds,paletteRepeatSamePipeline,paletteRepeatAcrossPipeline,samplerBinds,samplerRepeatSamePipeline,samplerRepeatAcrossPipeline,samplerSkipSamePipeline,samplerSkipAcrossPipeline,passDrawsOther,passDrawsOpaqueBase")==std::string::npos)return 15;
    if(out.str().find("cacheEligible")!=std::string::npos||json.str().find("\"materialCache\"")!=std::string::npos||json.str().find("\"totalCacheHits\"")!=std::string::npos)return 20;
    if(json.str().find("\"queueReuse\":true")==std::string::npos)return 23;
    std::ostringstream freshJson;
    if(!parse(fresh,o,error)||!metadata(freshJson,o,info,s)||freshJson.str().find("\"queueReuse\":false")==std::string::npos)return 24;
    if(json.str().find("\"meanBeginFrameMs\":0.250000")==std::string::npos||json.str().find("\"meanDrawPrepareMs\":0.125000")==std::string::npos||json.str().find("\"meanDrawFlushMs\":0.125000")==std::string::npos||json.str().find("\"meanDrawPipelineMs\":0.125000")==std::string::npos||json.str().find("\"meanDrawBindingMs\":0.125000")==std::string::npos||json.str().find("\"meanUniformPackMs\":0.125000")==std::string::npos||json.str().find("\"meanUniformPushMs\":0.125000")==std::string::npos||json.str().find("\"meanDrawEncodeMs\":0.125000")==std::string::npos)return 26;
    if(json.str().find("\"pipelineFastPath\":true")==std::string::npos||json.str().find("\"totalPipelineLookups\":900")==std::string::npos||json.str().find("\"totalPipelineFastHits\":600")==std::string::npos||json.str().find("\"totalPipelineMapHits\":200")==std::string::npos||json.str().find("\"totalPipelineCreates\":100")==std::string::npos||json.str().find("\"totalPipelineBinds\":400")==std::string::npos)return 33;
    if(json.str().find("\"totalVertexBinds\":500")==std::string::npos||json.str().find("\"totalVertexRepeatSamePipeline\":100")==std::string::npos||json.str().find("\"totalVertexRepeatAcrossPipeline\":200")==std::string::npos||json.str().find("\"totalIndexBinds\":400")==std::string::npos||json.str().find("\"totalIndexRepeatSamePipeline\":100")==std::string::npos||json.str().find("\"totalIndexRepeatAcrossPipeline\":100")==std::string::npos||json.str().find("\"totalPaletteBinds\":300")==std::string::npos||json.str().find("\"totalPaletteRepeatSamePipeline\":100")==std::string::npos||json.str().find("\"totalPaletteRepeatAcrossPipeline\":100")==std::string::npos||json.str().find("\"totalSamplerBinds\":900")==std::string::npos||json.str().find("\"totalSamplerRepeatSamePipeline\":200")==std::string::npos||json.str().find("\"totalSamplerRepeatAcrossPipeline\":500")==std::string::npos)return 42;
    if(!parse(mapMode,o,error)||metadata(json,o,info,s))return 34;
    auto mapSamples=samples;
    for(auto& sample:mapSamples){sample.pipelineFastHits=0;sample.pipelineMapHits=8;}
    Summary mapSummary;std::ostringstream mapJson;
    if(!summarize(mapSamples,mapSummary)||!metadata(mapJson,o,info,mapSummary)||mapJson.str().find("\"pipelineFastPath\":false")==std::string::npos)return 35;
    if(!parse(fastMode,o,error))return 36;
    samples[0].pipelineFastHits=10;if(summarize(samples,s)||csv(out,samples))return 37;
    samples[0].pipelineFastHits=6;samples[0].pipelineCreates=2;if(summarize(samples,s)||csv(out,samples))return 38;
    samples[0].pipelineCreates=1;samples[0].pipelineBinds=10;if(summarize(samples,s)||csv(out,samples))return 39;
    samples[0].pipelineBinds=4;samples[0].draws=8;if(summarize(samples,s)||csv(out,samples))return 40;
    samples[0].draws=10;
    // Binding calls and repeated binding subsets must be consistent.
    uint64_t Sample::* bindFields[]={&Sample::vertexBinds,&Sample::vertexRepeatSamePipeline,&Sample::vertexRepeatAcrossPipeline,&Sample::indexBinds,&Sample::indexRepeatSamePipeline,&Sample::indexRepeatAcrossPipeline,&Sample::paletteBinds,&Sample::paletteRepeatSamePipeline,&Sample::paletteRepeatAcrossPipeline,&Sample::samplerBinds,&Sample::samplerRepeatSamePipeline,&Sample::samplerRepeatAcrossPipeline};
    for(auto field:bindFields){
        const auto saved=samples[0].*field;
        samples[0].*field=10;
        if(summarize(samples,s)||csv(out,samples))return 43;
        samples[0].*field=saved;
    }
    samples[0].samplerRepeatSamePipeline=5;
    if(summarize(samples,s)||csv(out,samples))return 44;
    samples[0].samplerRepeatSamePipeline=2;
    const std::string_view samplerOn[]={"640x480","on","0","30","result.csv","spawn","queue-reuse","pipeline-fast","sampler-on"};
    const std::string_view samplerOff[]={"640x480","on","0","30","result.csv","spawn","queue-reuse","pipeline-fast","sampler-off"};
    const std::string_view samplerBad[]={"640x480","on","0","30","result.csv","spawn","queue-reuse","pipeline-fast","sampler-invalid"};
    if(!parse(samplerOn,o,error)||!o.samplerReuse||parse(samplerBad,o,error)||!o.samplerReuse)return 45;
    auto reused=samples;
    for(auto& sample:reused){sample.samplerBinds=2;sample.samplerRepeatSamePipeline=0;sample.samplerRepeatAcrossPipeline=0;sample.samplerSkipSamePipeline=2;sample.samplerSkipAcrossPipeline=5;}
    Summary reuseSummary;std::ostringstream reuseJson;
    if(!summarize(reused,reuseSummary)||reuseSummary.totalSamplerBinds!=200||reuseSummary.totalSamplerSkipSamePipeline!=200||
       reuseSummary.totalSamplerSkipAcrossPipeline!=500||!metadata(reuseJson,o,info,reuseSummary)||
       reuseJson.str().find("\"samplerReuse\":true")==std::string::npos||
       reuseJson.str().find("\"totalSamplerSkipSamePipeline\":200")==std::string::npos||
       reuseJson.str().find("\"totalSamplerSkipAcrossPipeline\":500")==std::string::npos)return 46;
    if(!parse(samplerOff,o,error)||o.samplerReuse||metadata(reuseJson,o,info,reuseSummary))return 47;
    reused[0].samplerSkipAcrossPipeline=6;
    if(summarize(reused,reuseSummary)||csv(out,reused))return 48;
    reused[0].samplerSkipAcrossPipeline=UINT64_MAX;
    if(summarize(reused,reuseSummary)||csv(out,reused))return 49;
    if(json.str().find("\"samplerReuse\":false")==std::string::npos||json.str().find("\"totalSamplerSkipAcrossPipeline\":0")==std::string::npos)return 50;
    const std::string_view uniformOn[]={"640x480","on","0","30","result.csv","spawn","queue-reuse","pipeline-fast","sampler-off","uniform-on"};
    const std::string_view uniformOff[]={"640x480","on","0","30","result.csv","spawn","queue-reuse","pipeline-fast","sampler-off","uniform-off"};
    const std::string_view uniformBad[]={"640x480","on","0","30","result.csv","spawn","queue-reuse","pipeline-fast","sampler-off","uniform-invalid"};
    Summary uniformSummary;std::ostringstream uniformJson;
    if(!parse(uniformOn,o,error)||!o.uniformReuse||parse(uniformBad,o,error)||!o.uniformReuse||
       !summarize(samples,uniformSummary)||!metadata(uniformJson,o,info,uniformSummary)||
       uniformJson.str().find("\"uniformReuse\":true")==std::string::npos)return 51;
    if(!parse(uniformOff,o,error)||o.uniformReuse||json.str().find("\"uniformReuse\":false")==std::string::npos)return 52;
    if(summarize(samples,s)==false||s.totalMaterialPasses.draws[0]!=900||
       s.totalMaterialPasses.initialBinds[0]!=100||s.totalMaterialPasses.switches[0][0]!=300)return 53;
    if(json.str().find("\"totalPassDrawsOther\":900")==std::string::npos||
       json.str().find("\"totalPassInitialBindsOther\":100")==std::string::npos||
       json.str().find("\"totalPassSwitchOtherToOther\":300")==std::string::npos||
       out.str().find("passSwitchFogOverlayToFogOverlay,scheduleEligibleGroups,scheduleGroupedGroups,scheduleBatches,scheduleGroupedDraws\n")==std::string::npos)return 54;
    samples[0].materialPasses.draws[0]=8;if(summarize(samples,s)||csv(out,samples))return 55;
    samples[0].materialPasses.draws[0]=9;
    samples[0].materialPasses.initialBinds[0]=2;if(summarize(samples,s)||csv(out,samples))return 56;
    samples[0].materialPasses.initialBinds[0]=1;
    samples[0].materialPasses.switches[0][1]=1;if(summarize(samples,s)||csv(out,samples))return 57;
    samples[0].materialPasses.switches[0][1]=0;
    const std::string_view scheduleOn[]={"640x480","on","0","30","result.csv","spawn","queue-reuse","pipeline-fast","sampler-off","uniform-off","schedule-on"};
    const std::string_view scheduleOff[]={"640x480","on","0","30","result.csv","spawn","queue-reuse","pipeline-fast","sampler-off","uniform-off","schedule-off"};
    const std::string_view scheduleBad[]={"640x480","on","0","30","result.csv","spawn","queue-reuse","pipeline-fast","sampler-off","uniform-off","schedule-bad"};
    auto scheduled=samples;for(auto& sample:scheduled){sample.scheduleEligibleGroups=3;sample.scheduleGroupedGroups=2;sample.scheduleBatches=1;sample.scheduleGroupedDraws=4;}
    Summary ss;std::ostringstream sj;
    if(!parse(scheduleOn,o,error)||!o.passScheduling||parse(scheduleBad,o,error)||!o.passScheduling||
       !summarize(scheduled,ss)||ss.totalScheduleEligibleGroups!=300||ss.totalScheduleGroupedGroups!=200||
       ss.totalScheduleBatches!=100||ss.totalScheduleGroupedDraws!=400||!metadata(sj,o,info,ss)||
       sj.str().find("\"passScheduling\":true")==std::string::npos||sj.str().find("\"totalScheduleGroupedDraws\":400")==std::string::npos)return 58;
    if(!parse(scheduleOff,o,error)||o.passScheduling||metadata(sj,o,info,ss))return 59;
    scheduled[0].scheduleGroupedGroups=4;if(summarize(scheduled,ss)||csv(out,scheduled))return 60;
    scheduled[0].scheduleGroupedGroups=2;scheduled[0].scheduleBatches=0;
    if(summarize(scheduled,ss)||csv(out,scheduled))return 61;
    // Every new stage rejects negative/nonfinite values; enforce nesting.
    double Sample::* stages[]={&Sample::beginFrameMs,&Sample::drawPrepareMs,&Sample::drawFlushMs,&Sample::drawPipelineMs,&Sample::drawBindingMs,&Sample::uniformPackMs,&Sample::uniformPushMs,&Sample::drawEncodeMs};
    for(auto stage:stages){
        const double saved=samples[0].*stage;
        for(double invalid:{-1.,std::numeric_limits<double>::infinity(),std::numeric_limits<double>::quiet_NaN()}){
            samples[0].*stage=invalid;if(summarize(samples,s)||csv(out,samples))return 27;
        }
        samples[0].*stage=saved;
    }
    samples[0].drawEncodeMs=2;if(summarize(samples,s)||csv(out,samples))return 28;
    samples[0].drawEncodeMs=.125;
    samples[0].fenceWaitMs=.5;if(summarize(samples,s)||csv(out,samples))return 29;
    samples[0].fenceWaitMs=.125;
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
