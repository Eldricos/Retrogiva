// SPDX-License-Identifier: GPL-3.0-or-later
#include "viewer/benchmark.h"
#include <algorithm>
#include <charconv>
#include <cmath>
#include <fstream>
#include <iomanip>
#include <locale>
namespace retrogiva::benchmark {
bool parse(std::span<const std::string_view> args,Options& out,std::string& error){
    Options o;
    auto fail=[&](const char* message){error=message;return false;};
    if(args.size()<5||args.size()>11)return fail("Expected resolution, visibility, warmup seconds, measured seconds, CSV path");
    if(args[0]=="640x480"){}else if(args[0]=="800x600"){o.width=800;o.height=600;}else return fail("Invalid benchmark resolution");
    if(args[1]=="on")o.visibility=true;else if(args[1]!="off")return fail("Invalid benchmark visibility");
    auto number=[](std::string_view s,unsigned& n){
        if(s.empty())return false;
        const auto result=std::from_chars(s.data(),s.data()+s.size(),n);
        return result.ec==std::errc{}&&result.ptr==s.data()+s.size();
    };
    if(!number(args[2],o.warmup)||o.warmup>60)return fail("Warmup must be 0..60 seconds");
    if(!number(args[3],o.seconds)||o.seconds<1||o.seconds>120)return fail("Measurement must be 1..120 seconds");
    if(args[4].empty())return fail("Missing CSV path");
    o.output=std::filesystem::path(std::string(args[4]));
    if(o.output.extension()!=".csv")return fail("Output must have .csv extension");
    if(args.size()>=6){if(args[5]=="sweep")o.sweep=true;else if(args[5]!="spawn")return fail("Invalid workload (spawn or sweep)");}
    if(args.size()>=7){if(args[6]=="queue-fresh")o.reuseQueue=false;else if(args[6]!="queue-reuse")return fail("Invalid queue mode (queue-fresh or queue-reuse)");}
    if(args.size()>=8){if(args[7]=="pipeline-map")o.pipelineFastPath=false;else if(args[7]!="pipeline-fast")return fail("Invalid pipeline mode (pipeline-fast or pipeline-map)");}
    if(args.size()>=9){if(args[8]=="sampler-on")o.samplerReuse=true;else if(args[8]!="sampler-off")return fail("Invalid sampler mode (sampler-off or sampler-on)");}
    if(args.size()>=10){if(args[9]=="uniform-on")o.uniformReuse=true;else if(args[9]!="uniform-off")return fail("Invalid uniform mode (uniform-off or uniform-on)");}
    if(args.size()==11){if(args[10]=="schedule-on")o.passScheduling=true;else if(args[10]!="schedule-off")return fail("Invalid scheduling mode (schedule-off or schedule-on)");}
    out=std::move(o);error.clear();return true;
}
static bool valid(const Sample& s){
    // Each successful draw reaching sampler selection binds or skips exactly once.
    if(s.samplerBinds>s.pipelineLookups||s.samplerSkipSamePipeline>s.pipelineLookups-s.samplerBinds||
       s.samplerSkipAcrossPipeline>s.pipelineLookups-s.samplerBinds-s.samplerSkipSamePipeline)return false;
    const auto samplerRequests=s.samplerBinds+s.samplerSkipSamePipeline+s.samplerSkipAcrossPipeline;
    if(!s.materialPasses.valid(samplerRequests,s.pipelineBinds))return false;
    if(s.scheduleEligibleGroups>s.draws/2||s.scheduleGroupedGroups>s.scheduleEligibleGroups||
       s.scheduleBatches>s.scheduleGroupedGroups/2||s.scheduleGroupedDraws>s.draws||
       s.scheduleGroupedGroups>s.scheduleGroupedDraws/2||
       (s.scheduleBatches==0)!=(s.scheduleGroupedGroups==0)||
       (s.scheduleGroupedGroups==0)!=(s.scheduleGroupedDraws==0)||
       (s.scheduleGroupedGroups/8+(s.scheduleGroupedGroups%8!=0))>s.scheduleBatches)return false;
    return std::isfinite(s.frameMs)&&s.frameMs>0&&
        std::isfinite(s.queueMs)&&s.queueMs>=0&&std::isfinite(s.endFrameMs)&&s.endFrameMs>=0&&
        std::isfinite(s.fenceWaitMs)&&s.fenceWaitMs>=0&&std::isfinite(s.renderPresentMs)&&s.renderPresentMs>=0&&std::isfinite(s.elapsedMs)&&s.elapsedMs>=0&&std::isfinite(s.yaw)&&
        std::isfinite(s.visibilityMs)&&s.visibilityMs>=0&&
        std::isfinite(s.maskMs)&&s.maskMs>=0&&
        std::isfinite(s.sceneDrawMs)&&s.sceneDrawMs>=0&&
        std::isfinite(s.extraDrawMs)&&s.extraDrawMs>=0&&
        std::isfinite(s.submitMs)&&s.submitMs>=0&&
        std::isfinite(s.lightingMs)&&s.lightingMs>=0&&
        std::isfinite(s.materialMs)&&s.materialMs>=0&&
        std::isfinite(s.orderingMs)&&s.orderingMs>=0&&
        std::isfinite(s.beginFrameMs)&&s.beginFrameMs>=0&&
        std::isfinite(s.drawPrepareMs)&&s.drawPrepareMs>=0&&
        std::isfinite(s.drawFlushMs)&&s.drawFlushMs>=0&&
        std::isfinite(s.drawPipelineMs)&&s.drawPipelineMs>=0&&
        std::isfinite(s.drawBindingMs)&&s.drawBindingMs>=0&&
        std::isfinite(s.uniformPackMs)&&s.uniformPackMs>=0&&
        std::isfinite(s.uniformPushMs)&&s.uniformPushMs>=0&&
        std::isfinite(s.drawEncodeMs)&&s.drawEncodeMs>=0&&
        s.fenceWaitMs<=s.beginFrameMs+1e-9&&
        s.beginFrameMs+s.drawPrepareMs+s.drawFlushMs+s.drawPipelineMs+s.drawBindingMs+s.uniformPackMs+s.uniformPushMs+s.drawEncodeMs<=s.submitMs+1e-9&&
        s.pipelineLookups<=s.draws&&s.pipelineFastHits<=s.pipelineLookups&&
        s.pipelineMapHits<=s.pipelineLookups-s.pipelineFastHits&&
        s.pipelineCreates==s.pipelineLookups-s.pipelineFastHits-s.pipelineMapHits&&
        s.pipelineBinds<=s.pipelineLookups&&
        s.pipelineBinds<=samplerRequests&&
        s.vertexBinds<=samplerRequests&&s.indexBinds<=s.vertexBinds&&s.paletteBinds<=samplerRequests&&
        s.vertexRepeatSamePipeline<=s.vertexBinds&&s.vertexRepeatAcrossPipeline<=s.vertexBinds-s.vertexRepeatSamePipeline&&
        s.indexRepeatSamePipeline<=s.indexBinds&&s.indexRepeatAcrossPipeline<=s.indexBinds-s.indexRepeatSamePipeline&&
        s.paletteRepeatSamePipeline<=s.paletteBinds&&s.paletteRepeatAcrossPipeline<=s.paletteBinds-s.paletteRepeatSamePipeline&&
        s.samplerRepeatSamePipeline<=s.samplerBinds&&s.samplerRepeatAcrossPipeline<=s.samplerBinds-s.samplerRepeatSamePipeline;
}
bool summarize(std::span<const Sample> samples,Summary& out){
    if(samples.empty()||samples.size()>maxSamples)return false;
    Summary s;std::vector<double> times;times.reserve(samples.size());
    for(const auto& f:samples){if(!valid(f))return false;times.push_back(f.frameMs);s.totalMs+=f.frameMs;
        s.meanVisibilityMs+=f.visibilityMs; s.meanMaskMs+=f.maskMs; s.meanSceneDrawMs+=f.sceneDrawMs; s.meanExtraDrawMs+=f.extraDrawMs; s.meanSubmitMs+=f.submitMs;
        s.meanLightingMs+=f.lightingMs; s.meanMaterialMs+=f.materialMs; s.meanOrderingMs+=f.orderingMs;
        s.meanBeginFrameMs+=f.beginFrameMs; s.meanDrawPrepareMs+=f.drawPrepareMs; s.meanDrawFlushMs+=f.drawFlushMs; s.meanDrawPipelineMs+=f.drawPipelineMs; s.meanDrawBindingMs+=f.drawBindingMs; s.meanUniformPackMs+=f.uniformPackMs; s.meanUniformPushMs+=f.uniformPushMs; s.meanDrawEncodeMs+=f.drawEncodeMs;
        if(f.pipelineLookups>UINT64_MAX-s.totalPipelineLookups)return false;
        s.totalPipelineLookups+=f.pipelineLookups;
        if(f.pipelineFastHits>UINT64_MAX-s.totalPipelineFastHits)return false;
        s.totalPipelineFastHits+=f.pipelineFastHits;
        if(f.pipelineMapHits>UINT64_MAX-s.totalPipelineMapHits)return false;
        s.totalPipelineMapHits+=f.pipelineMapHits;
        if(f.pipelineCreates>UINT64_MAX-s.totalPipelineCreates)return false;
        s.totalPipelineCreates+=f.pipelineCreates;
        if(f.pipelineBinds>UINT64_MAX-s.totalPipelineBinds)return false;
        s.totalPipelineBinds+=f.pipelineBinds;
        if(f.vertexBinds>UINT64_MAX-s.totalVertexBinds)return false;
        s.totalVertexBinds+=f.vertexBinds;
        if(f.vertexRepeatSamePipeline>UINT64_MAX-s.totalVertexRepeatSamePipeline)return false;
        s.totalVertexRepeatSamePipeline+=f.vertexRepeatSamePipeline;
        if(f.vertexRepeatAcrossPipeline>UINT64_MAX-s.totalVertexRepeatAcrossPipeline)return false;
        s.totalVertexRepeatAcrossPipeline+=f.vertexRepeatAcrossPipeline;
        if(f.indexBinds>UINT64_MAX-s.totalIndexBinds)return false;
        s.totalIndexBinds+=f.indexBinds;
        if(f.indexRepeatSamePipeline>UINT64_MAX-s.totalIndexRepeatSamePipeline)return false;
        s.totalIndexRepeatSamePipeline+=f.indexRepeatSamePipeline;
        if(f.indexRepeatAcrossPipeline>UINT64_MAX-s.totalIndexRepeatAcrossPipeline)return false;
        s.totalIndexRepeatAcrossPipeline+=f.indexRepeatAcrossPipeline;
        if(f.paletteBinds>UINT64_MAX-s.totalPaletteBinds)return false;
        s.totalPaletteBinds+=f.paletteBinds;
        if(f.paletteRepeatSamePipeline>UINT64_MAX-s.totalPaletteRepeatSamePipeline)return false;
        s.totalPaletteRepeatSamePipeline+=f.paletteRepeatSamePipeline;
        if(f.paletteRepeatAcrossPipeline>UINT64_MAX-s.totalPaletteRepeatAcrossPipeline)return false;
        s.totalPaletteRepeatAcrossPipeline+=f.paletteRepeatAcrossPipeline;
        if(f.samplerBinds>UINT64_MAX-s.totalSamplerBinds)return false;
        s.totalSamplerBinds+=f.samplerBinds;
        if(f.samplerRepeatSamePipeline>UINT64_MAX-s.totalSamplerRepeatSamePipeline)return false;
        s.totalSamplerRepeatSamePipeline+=f.samplerRepeatSamePipeline;
        if(f.samplerRepeatAcrossPipeline>UINT64_MAX-s.totalSamplerRepeatAcrossPipeline)return false;
        s.totalSamplerRepeatAcrossPipeline+=f.samplerRepeatAcrossPipeline;
        if(f.samplerSkipSamePipeline>UINT64_MAX-s.totalSamplerSkipSamePipeline)return false;
        s.totalSamplerSkipSamePipeline+=f.samplerSkipSamePipeline;
        if(f.samplerSkipAcrossPipeline>UINT64_MAX-s.totalSamplerSkipAcrossPipeline)return false;
        s.totalSamplerSkipAcrossPipeline+=f.samplerSkipAcrossPipeline;
        if(!s.totalMaterialPasses.add(f.materialPasses))return false;
        if(f.scheduleEligibleGroups>UINT64_MAX-s.totalScheduleEligibleGroups)return false;
        s.totalScheduleEligibleGroups+=f.scheduleEligibleGroups;
        if(f.scheduleGroupedGroups>UINT64_MAX-s.totalScheduleGroupedGroups)return false;
        s.totalScheduleGroupedGroups+=f.scheduleGroupedGroups;
        if(f.scheduleBatches>UINT64_MAX-s.totalScheduleBatches)return false;
        s.totalScheduleBatches+=f.scheduleBatches;
        if(f.scheduleGroupedDraws>UINT64_MAX-s.totalScheduleGroupedDraws)return false;
        s.totalScheduleGroupedDraws+=f.scheduleGroupedDraws;
    }
    if(!std::isfinite(s.totalMs))return false;
    std::sort(times.begin(),times.end());
    auto percentile=[&](double p){return times[size_t(std::ceil(p*times.size()))-1];};
    s.frames=times.size();
    s.meanVisibilityMs/=s.frames; s.meanMaskMs/=s.frames; s.meanSceneDrawMs/=s.frames; s.meanExtraDrawMs/=s.frames; s.meanSubmitMs/=s.frames;
    s.meanLightingMs/=s.frames; s.meanMaterialMs/=s.frames; s.meanOrderingMs/=s.frames;
    s.meanBeginFrameMs/=s.frames; s.meanDrawPrepareMs/=s.frames; s.meanDrawFlushMs/=s.frames; s.meanDrawPipelineMs/=s.frames; s.meanDrawBindingMs/=s.frames; s.meanUniformPackMs/=s.frames; s.meanUniformPushMs/=s.frames; s.meanDrawEncodeMs/=s.frames;
    s.meanMs=s.totalMs/s.frames;s.fps=1000/s.meanMs;
    s.p50Ms=percentile(.50);s.p95Ms=percentile(.95);s.p99Ms=percentile(.99);s.maxMs=times.back();
    size_t slow=(s.frames+99)/100;double sum=0;
    for(size_t i=s.frames-slow;i<s.frames;++i)sum+=times[i];
    s.low1Fps=1000/(sum/slow);out=s;return true;
}
bool csv(std::ostream& out,std::span<const Sample> samples){
    if(samples.empty()||samples.size()>maxSamples)return false;
    for(const auto& s:samples)if(!valid(s))return false;
    out.imbue(std::locale::classic());out<<std::fixed<<std::setprecision(6);
    out<<"frame,frameMs,queueMs,endFrameMs,fenceWaitMs,renderPresentMs,draws,nodes,rooms,elapsedMs,yaw,visibilityMs,maskMs,sceneDrawMs,extraDrawMs,submitMs,lightingMs,materialMs,orderingMs,beginFrameMs,drawPrepareMs,drawFlushMs,drawPipelineMs,drawBindingMs,uniformPackMs,uniformPushMs,drawEncodeMs,pipelineLookups,pipelineFastHits,pipelineMapHits,pipelineCreates,pipelineBinds,vertexBinds,vertexRepeatSamePipeline,vertexRepeatAcrossPipeline,indexBinds,indexRepeatSamePipeline,indexRepeatAcrossPipeline,paletteBinds,paletteRepeatSamePipeline,paletteRepeatAcrossPipeline,samplerBinds,samplerRepeatSamePipeline,samplerRepeatAcrossPipeline,samplerSkipSamePipeline,samplerSkipAcrossPipeline";
    using reluva::gfx::materialPassNames;
    for(auto name:materialPassNames)out<<",passDraws"<<name;
    for(auto name:materialPassNames)out<<",passInitialBinds"<<name;
    for(auto from:materialPassNames)for(auto to:materialPassNames)out<<",passSwitch"<<from<<"To"<<to;
    out<<",scheduleEligibleGroups,scheduleGroupedGroups,scheduleBatches,scheduleGroupedDraws\n";
    size_t i=0;for(const auto& s:samples){out<<++i<<','<<s.frameMs<<','<<s.queueMs<<','<<s.endFrameMs<<','<<s.fenceWaitMs<<','<<s.renderPresentMs<<','<<s.draws<<','<<s.nodes<<','<<s.rooms<<','<<s.elapsedMs<<','<<s.yaw<<','<<s.visibilityMs<<','<<s.maskMs<<','<<s.sceneDrawMs<<','<<s.extraDrawMs<<','<<s.submitMs<<','<<s.lightingMs<<','<<s.materialMs<<','<<s.orderingMs<<','<<s.beginFrameMs<<','<<s.drawPrepareMs<<','<<s.drawFlushMs<<','<<s.drawPipelineMs<<','<<s.drawBindingMs<<','<<s.uniformPackMs<<','<<s.uniformPushMs<<','<<s.drawEncodeMs<<','<<s.pipelineLookups<<','<<s.pipelineFastHits<<','<<s.pipelineMapHits<<','<<s.pipelineCreates<<','<<s.pipelineBinds<<','<<s.vertexBinds<<','<<s.vertexRepeatSamePipeline<<','<<s.vertexRepeatAcrossPipeline<<','<<s.indexBinds<<','<<s.indexRepeatSamePipeline<<','<<s.indexRepeatAcrossPipeline<<','<<s.paletteBinds<<','<<s.paletteRepeatSamePipeline<<','<<s.paletteRepeatAcrossPipeline<<','<<s.samplerBinds<<','<<s.samplerRepeatSamePipeline<<','<<s.samplerRepeatAcrossPipeline<<','<<s.samplerSkipSamePipeline<<','<<s.samplerSkipAcrossPipeline;
        for(auto n:s.materialPasses.draws)out<<','<<n;
        for(auto n:s.materialPasses.initialBinds)out<<','<<n;
        for(const auto& row:s.materialPasses.switches)for(auto n:row)out<<','<<n;
        out<<','<<s.scheduleEligibleGroups<<','<<s.scheduleGroupedGroups<<','<<s.scheduleBatches<<','<<s.scheduleGroupedDraws<<'\n';
    }
    return bool(out);
}
bool write(const std::filesystem::path& path,std::span<const Sample> samples,std::string& error){
    std::error_code ec;
    if(std::filesystem::exists(path,ec)||ec){error="Benchmark output already exists or cannot be checked";return false;}
    // Single process, user-selected output. Do not overwrite a preexisting report.
    std::ofstream out(path,std::ios::out|std::ios::binary);
    if(!out){error="Cannot create benchmark CSV";return false;}
    bool ok=csv(out,samples);out.close();
    if(!ok||!out){error="Benchmark CSV write failed (partial output may remain)";return false;}
    error.clear();return true;
}

double sweepYaw(double seconds){
    // One full revolution every ten seconds, independent of frame count.
    return std::fmod(std::max(0.,seconds),10.)*0.6283185307179586477;
}
static void quoted(std::ostream& out,std::string_view value){
    constexpr char hex[]="0123456789abcdef";
    out<<'"';
    for(unsigned char c:value){
        if(c=='"'||c=='\\')out<<'\\'<<char(c);
        else if(c<32)out<<"\\u00"<<hex[c>>4]<<hex[c&15];
        else out<<char(c);
    }
    out<<'"';
}
bool metadata(std::ostream& out,const Options& o,const RunInfo& i,const Summary& s){
    if((!o.passScheduling&&(s.totalScheduleEligibleGroups||s.totalScheduleGroupedGroups||s.totalScheduleBatches||s.totalScheduleGroupedDraws))||(!o.samplerReuse&&(s.totalSamplerSkipSamePipeline||s.totalSamplerSkipAcrossPipeline))||(!o.pipelineFastPath&&s.totalPipelineFastHits!=0)||!s.frames||!std::isfinite(i.wallMs)||i.wallMs<s.totalMs||!std::isfinite(s.fps))return false;
    out.imbue(std::locale::classic());out<<std::fixed<<std::setprecision(6);
    out<<"{\n  \"schema\":14,\n  \"workload\":\""<<(o.sweep?"sweep":"spawn")<<"\",\n  \"width\":"<<o.width<<",\"height\":"<<o.height
       <<",\"visibility\":"<<(o.visibility?"true":"false")<<",\"queueReuse\":"<<(o.reuseQueue?"true":"false")<<",\"pipelineFastPath\":"<<(o.pipelineFastPath?"true":"false")<<",\"samplerReuse\":"<<(o.samplerReuse?"true":"false")<<",\"uniformReuse\":"<<(o.uniformReuse?"true":"false")<<",\"passScheduling\":"<<(o.passScheduling?"true":"false")<<",\"vsyncRequested\":false,\"warmupSeconds\":"<<o.warmup<<",\"seconds\":"<<o.seconds;
    auto field=[&](const char* name,std::string_view value){out<<",\n  \""<<name<<"\":";quoted(out,value);};
    field("scene",i.scene);field("avatar",i.avatar);field("gpu",i.gpu);field("platform",i.platform);field("presentation",i.presentation);
    field("sceneFingerprint",i.sceneFingerprint);field("avatarFingerprint",i.avatarFingerprint);
    out<<",\n  \"cpuThreads\":"<<i.cpuThreads<<",\"ramMiB\":"<<i.ramMiB<<",\"windowWidth\":"<<i.windowWidth<<",\"windowHeight\":"<<i.windowHeight
       <<",\"audioAvailable\":"<<(i.audio?"true":"false")<<",\n  \"frames\":"<<s.frames<<",\"frameSumMs\":"<<s.totalMs<<",\"wallMs\":"<<i.wallMs
       <<",\"wallFps\":"<<1000*s.frames/i.wallMs<<",\"processingFps\":"<<s.fps<<",\"interFrameMs\":"<<i.wallMs-s.totalMs
       <<",\"meanMs\":"<<s.meanMs<<",\"p50Ms\":"<<s.p50Ms<<",\"p95Ms\":"<<s.p95Ms<<",\"p99Ms\":"<<s.p99Ms<<",\"maxMs\":"<<s.maxMs<<",\"low1Fps\":"<<s.low1Fps
       <<",\"meanVisibilityMs\":"<<s.meanVisibilityMs
       <<",\"meanMaskMs\":"<<s.meanMaskMs
       <<",\"meanSceneDrawMs\":"<<s.meanSceneDrawMs
       <<",\"meanExtraDrawMs\":"<<s.meanExtraDrawMs
       <<",\"meanSubmitMs\":"<<s.meanSubmitMs
       <<",\"meanLightingMs\":"<<s.meanLightingMs
       <<",\"meanMaterialMs\":"<<s.meanMaterialMs
       <<",\"meanOrderingMs\":"<<s.meanOrderingMs
       <<",\"meanBeginFrameMs\":"<<s.meanBeginFrameMs
       <<",\"meanDrawPrepareMs\":"<<s.meanDrawPrepareMs
       <<",\"meanDrawFlushMs\":"<<s.meanDrawFlushMs
       <<",\"meanDrawPipelineMs\":"<<s.meanDrawPipelineMs
       <<",\"meanDrawBindingMs\":"<<s.meanDrawBindingMs
       <<",\"meanUniformPackMs\":"<<s.meanUniformPackMs
       <<",\"meanUniformPushMs\":"<<s.meanUniformPushMs
       <<",\"meanDrawEncodeMs\":"<<s.meanDrawEncodeMs
       <<",\"totalPipelineLookups\":"<<s.totalPipelineLookups
       <<",\"totalPipelineFastHits\":"<<s.totalPipelineFastHits
       <<",\"totalPipelineMapHits\":"<<s.totalPipelineMapHits
       <<",\"totalPipelineCreates\":"<<s.totalPipelineCreates
       <<",\"totalPipelineBinds\":"<<s.totalPipelineBinds
       <<",\"totalVertexBinds\":"<<s.totalVertexBinds
       <<",\"totalVertexRepeatSamePipeline\":"<<s.totalVertexRepeatSamePipeline
       <<",\"totalVertexRepeatAcrossPipeline\":"<<s.totalVertexRepeatAcrossPipeline
       <<",\"totalIndexBinds\":"<<s.totalIndexBinds
       <<",\"totalIndexRepeatSamePipeline\":"<<s.totalIndexRepeatSamePipeline
       <<",\"totalIndexRepeatAcrossPipeline\":"<<s.totalIndexRepeatAcrossPipeline
       <<",\"totalPaletteBinds\":"<<s.totalPaletteBinds
       <<",\"totalPaletteRepeatSamePipeline\":"<<s.totalPaletteRepeatSamePipeline
       <<",\"totalPaletteRepeatAcrossPipeline\":"<<s.totalPaletteRepeatAcrossPipeline
       <<",\"totalSamplerBinds\":"<<s.totalSamplerBinds
       <<",\"totalSamplerRepeatSamePipeline\":"<<s.totalSamplerRepeatSamePipeline
       <<",\"totalSamplerRepeatAcrossPipeline\":"<<s.totalSamplerRepeatAcrossPipeline
       <<",\"totalSamplerSkipSamePipeline\":"<<s.totalSamplerSkipSamePipeline
       <<",\"totalSamplerSkipAcrossPipeline\":"<<s.totalSamplerSkipAcrossPipeline;
    using reluva::gfx::materialPassNames;
    using reluva::gfx::materialPassCount;
    for(size_t j=0;j<materialPassCount;++j)
        out<<",\"totalPassDraws"<<materialPassNames[j]<<"\":"<<s.totalMaterialPasses.draws[j];
    for(size_t j=0;j<materialPassCount;++j)
        out<<",\"totalPassInitialBinds"<<materialPassNames[j]<<"\":"<<s.totalMaterialPasses.initialBinds[j];
    for(size_t from=0;from<materialPassCount;++from)for(size_t to=0;to<materialPassCount;++to)
        out<<",\"totalPassSwitch"<<materialPassNames[from]<<"To"<<materialPassNames[to]<<"\":"<<s.totalMaterialPasses.switches[from][to];
    out<<",\"totalScheduleEligibleGroups\":"<<s.totalScheduleEligibleGroups
       <<",\"totalScheduleGroupedGroups\":"<<s.totalScheduleGroupedGroups
       <<",\"totalScheduleBatches\":"<<s.totalScheduleBatches
       <<",\"totalScheduleGroupedDraws\":"<<s.totalScheduleGroupedDraws<<"\n}\n";
    return bool(out);
}
bool writeMetadata(const Options& o,const RunInfo& i,const Summary& s,std::string& error){
    auto path=o.output;path.replace_extension(".json");
    std::error_code ec;
    if(std::filesystem::exists(path,ec)||ec){error="Benchmark metadata already exists or cannot be checked";return false;}
    std::ofstream out(path,std::ios::binary);
    if(!out){error="Cannot create benchmark metadata";return false;}
    bool ok=metadata(out,o,i,s);out.close();
    if(!ok||!out){error="Benchmark metadata write failed (partial files may remain)";return false;}
    return true;
}
}
