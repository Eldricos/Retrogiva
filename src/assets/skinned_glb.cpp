// SPDX-License-Identifier: GPL-3.0-or-later
#include "assets/skinned_glb.h"
#include "cgltf.h"
#include <algorithm>
#include <bit>
#include <cmath>
#include <cstring>
#include <memory>
namespace retrogiva::assets {
namespace {
using reluva::gfx::Mat4;
struct Access {
    const uint8_t* p=nullptr;size_t stride=0,component=0;
    uint32_t word(size_t i,size_t j)const{
        uint32_t v=0;for(size_t k=0;k<component;++k)v|=uint32_t(p[i*stride+j*component+k])<<(8*k);return v;
    }
};
bool access(const cgltf_data& d,const cgltf_accessor* a,cgltf_type shape,Access& out){
    if(!a||a->type!=shape||!a->count||a->is_sparse||!a->buffer_view)return false;
    const auto& v=*a->buffer_view;
    size_t c=cgltf_component_size(a->component_type),n=cgltf_num_components(shape);
    if(!c||!n||v.has_meshopt_compression||v.buffer!=d.buffers||
       v.offset>d.buffers[0].size||v.size>d.buffers[0].size-v.offset)return false;
    size_t element=c*n;
    if(a->stride<element||a->stride%c||v.offset%c||a->offset%c||
       a->offset>v.size||element>v.size-a->offset||
       a->count-1>(v.size-a->offset-element)/a->stride)return false;
    out={static_cast<const uint8_t*>(d.bin)+v.offset+a->offset,a->stride,c};return true;
}
bool affine(const Mat4& m){
    return std::all_of(m.begin(),m.end(),[](float v){return std::isfinite(v);})&&
        m[3]==0&&m[7]==0&&m[11]==0&&m[15]==1;
}
bool invertible(const Mat4& m){
    double a=m[0],b=m[4],c=m[8],d=m[1],e=m[5],f=m[9],g=m[2],h=m[6],i=m[10];
    double det=a*(e*i-f*h)-b*(d*i-f*g)+c*(d*h-e*g);
    return std::isfinite(det)&&det!=0;
}
bool unsignedType(const cgltf_accessor* a){
    return a&&(a->component_type==cgltf_component_type_r_8u||a->component_type==cgltf_component_type_r_16u);
}
}
bool importSkinnedGlb(std::span<const uint8_t> bytes,SkinnedAsset& out,std::string& error){
    out={};error.clear();SkinnedAsset result;
    auto fail=[&](const char* m){error=m;return false;};
    if(!importGeometry(bytes,result.geometry,error,true))return false;
    cgltf_options opt{};opt.type=cgltf_file_type_glb;cgltf_data* raw=nullptr;
    if(cgltf_parse(&opt,bytes.data(),bytes.size(),&raw)!=cgltf_result_success)return fail("Skin parse failed");
    std::unique_ptr<cgltf_data,decltype(&cgltf_free)> d(raw,cgltf_free);
    if(!d->skins_count||d->skins_count>256||!d->nodes_count||d->nodes_count>65536)return fail("Skin/node count outside limits");
    result.nodes.resize(d->nodes_count);
    std::vector<size_t> pending;
    for(size_t k=0;k<d->nodes_count;++k){
        const auto& src=d->nodes[k];auto& n=result.nodes[k];
        n.name=src.name?src.name:"";
        if(src.parent)n.parent=int(src.parent-d->nodes);else pending.push_back(k);
        if(src.mesh)n.mesh=int(src.mesh-d->meshes);
        if(src.skin)n.skin=int(src.skin-d->skins);
        if(src.skin&&!src.mesh)return fail("Skin requires mesh");
        if(src.has_mesh_gpu_instancing)return fail("GPU instancing unsupported");
        if(src.has_matrix&&(src.has_translation||src.has_rotation||src.has_scale))return fail("Matrix and TRS coexist");
        n.matrixAuthored=src.has_matrix;
        if(src.has_translation)std::copy_n(src.translation,3,n.translation.begin());
        if(src.has_scale)std::copy_n(src.scale,3,n.scale.begin());
        if(src.has_rotation)std::copy_n(src.rotation,4,n.rotation.begin());
        double q=0;for(float x:n.rotation)q+=double(x)*x;
        if(!std::isfinite(q)||std::abs(q-1)>.001)return fail("Invalid quaternion");
        cgltf_node_transform_local(&src,n.local.data());
        if(!affine(n.local)||!invertible(n.local))return fail("Invalid node transform");
        for(size_t j=0;j<src.children_count;++j)
            if(src.children[j]->parent!=&src)return fail("Invalid child relationship");
    }
    std::vector<bool> seen(d->nodes_count,false);
    while(!pending.empty()){
        size_t k=pending.back();pending.pop_back();
        if(seen[k])return fail("Repeated node or cycle");
        seen[k]=true;result.parentFirst.push_back(k);
        const auto& src=d->nodes[k];
        for(size_t j=0;j<src.children_count;++j)pending.push_back(size_t(src.children[j]-d->nodes));
    }
    if(result.parentFirst.size()!=d->nodes_count)return fail("Node cycle");
    for(size_t k=0;k<d->skins_count;++k){
        const auto& src=d->skins[k];Skin skin;skin.name=src.name?src.name:"";
        if(!src.joints_count||src.joints_count>256)return fail("Joint count outside limits");
        if(src.skeleton)skin.skeletonRoot=int(src.skeleton-d->nodes);
        std::vector<bool> used(d->nodes_count,false);
        for(size_t j=0;j<src.joints_count;++j){
            size_t node=size_t(src.joints[j]-d->nodes);
            if(node>=used.size()||used[node])return fail("Duplicate or invalid joint");
            used[node]=true;skin.joints.push_back(node);
            if(skin.skeletonRoot>=0){
                int p=int(node);
                while(p>=0&&p!=skin.skeletonRoot)p=result.nodes[size_t(p)].parent;
                if(p<0)return fail("Skeleton root not ancestor");
            }
        }
        skin.inverseBind.assign(src.joints_count,reluva::gfx::identity());
        if(const auto* a=src.inverse_bind_matrices){
            Access rd;
            if(a->component_type!=cgltf_component_type_r_32f||a->normalized||
               a->count!=src.joints_count||!access(*d,a,cgltf_type_mat4,rd))return fail("Invalid inverse bind accessor");
            for(size_t j=0;j<src.joints_count;++j){
                auto& m=skin.inverseBind[j];
                for(size_t i=0;i<16;++i)m[i]=std::bit_cast<float>(rd.word(j,i));
                if(!affine(m)||!invertible(m))return fail("Invalid inverse bind matrix");
            }
        }
        result.skins.push_back(std::move(skin));
    }
    std::vector<size_t> palette(d->meshes_count,0);
    std::vector<bool> unskinned(d->meshes_count,false);
    bool bound=false;
    for(const auto& n:result.nodes)if(n.mesh>=0){
        auto k=size_t(n.mesh);
        if(n.skin<0)unskinned[k]=true;
        else{
            size_t count=result.skins[size_t(n.skin)].joints.size();bound=true;
            palette[k]=palette[k]?std::min(palette[k],count):count;
        }
    }
    if(!bound)return fail("No skinned mesh instance");
    result.influences.resize(d->meshes_count);
    for(size_t k=0;k<d->meshes_count;++k){
        const auto& mesh=d->meshes[k];auto& dst=result.influences[k];dst.resize(mesh.primitives_count);
        if(palette[k]&&unskinned[k])return fail("Mixed skinned/unskinned mesh instances unsupported");
        for(size_t p=0;p<mesh.primitives_count;++p){
            const auto& prim=mesh.primitives[p];const cgltf_accessor *joints=nullptr,*weights=nullptr;
            for(size_t i=0;i<prim.attributes_count;++i){
                const auto& attr=prim.attributes[i];
                if(attr.type==cgltf_attribute_type_joints){
                    if(attr.index!=0||joints)return fail("Only JOINTS_0 supported");joints=attr.data;
                }else if(attr.type==cgltf_attribute_type_weights){
                    if(attr.index!=0||weights)return fail("Only WEIGHTS_0 supported");weights=attr.data;
                }
            }
            if(!palette[k]){
                if(joints||weights)return fail("Unbound skin attributes");continue;
            }
            Access jr,wr;size_t count=result.geometry.meshes[k].primitives[p].vertices.size();
            if(!unsignedType(joints)||joints->normalized||!access(*d,joints,cgltf_type_vec4,jr)||
               joints->count!=count||!weights||weights->count!=count||
               !access(*d,weights,cgltf_type_vec4,wr))return fail("Invalid skin attribute accessor");
            bool floating=weights->component_type==cgltf_component_type_r_32f&&!weights->normalized;
            if(!floating&&!(unsignedType(weights)&&weights->normalized))return fail("Invalid weight encoding");
            auto& influences=dst[p];influences.resize(count);
            for(size_t i=0;i<count;++i){
                auto& v=influences[i];double sum=0;
                for(size_t j=0;j<4;++j){
                    auto id=jr.word(i,j);if(id>=palette[k])return fail("Joint index outside palette");
                    v.joints[j]=uint16_t(id);
                    float weight=floating?std::bit_cast<float>(wr.word(i,j)):float(wr.word(i,j))/(wr.component==1?255.f:65535.f);
                    if(!std::isfinite(weight)||weight<0||weight>1)return fail("Invalid weight");
                    v.weights[j]=weight;sum+=weight;
                }
                if(sum<=1e-8||std::abs(sum-1)>.02)return fail("Invalid weight sum");
                for(float& weight:v.weights)weight=float(weight/sum);
            }
        }
    }
    if(d->animations_count>1024)return fail("Animation count outside limits");
    size_t totalKeys=0,totalChannels=0;
    for(size_t k=0;k<d->animations_count;++k){
        const auto& src=d->animations[k];AnimationClip clip;clip.name=src.name?src.name:"";
        if(!src.channels_count||src.channels_count>65536-totalChannels)return fail("Animation channel budget");
        totalChannels+=src.channels_count;
        std::vector<unsigned> paths(d->nodes_count,0);
        for(size_t i=0;i<src.channels_count;++i){
            const auto& ch=src.channels[i];AnimationChannel channel;
            if(!ch.target_node||!ch.sampler)return fail("Missing animation target or sampler");
            channel.node=size_t(ch.target_node-d->nodes);
            if(channel.node>=result.nodes.size()||result.nodes[channel.node].matrixAuthored)return fail("Invalid animation target");
            switch(ch.target_path){
            case cgltf_animation_path_type_translation:channel.path=ChannelPath::translation;break;
            case cgltf_animation_path_type_rotation:channel.path=ChannelPath::rotation;break;
            case cgltf_animation_path_type_scale:channel.path=ChannelPath::scale;break;
            default:return fail("Unsupported animation target path");
            }
            unsigned bit=1u<<unsigned(channel.path);
            if(paths[channel.node]&bit)return fail("Duplicate animation target");
            paths[channel.node]|=bit;
            const auto& sampler=*ch.sampler;
            size_t multiplier=1;
            switch(sampler.interpolation){
            case cgltf_interpolation_type_step:channel.interpolation=Interpolation::step;break;
            case cgltf_interpolation_type_linear:channel.interpolation=Interpolation::linear;break;
            case cgltf_interpolation_type_cubic_spline:channel.interpolation=Interpolation::cubicSpline;multiplier=3;break;
            default:return fail("Unsupported interpolation");
            }
            const auto* input=sampler.input;const auto* output=sampler.output;
            Access tr,vr;
            bool rotation=channel.path==ChannelPath::rotation;
            if(!input||input->component_type!=cgltf_component_type_r_32f||input->normalized||
               !access(*d,input,cgltf_type_scalar,tr)||input->count>1000000-totalKeys||
               (multiplier==3&&input->count<2))return fail("Invalid animation time accessor");
            totalKeys+=input->count;
            if(!output||output->component_type!=cgltf_component_type_r_32f||output->normalized||
               output->count!=input->count*multiplier||
               !access(*d,output,rotation?cgltf_type_vec4:cgltf_type_vec3,vr))return fail("Invalid animation value accessor");
            channel.times.resize(input->count);channel.values.resize(output->count);
            for(size_t j=0;j<input->count;++j){
                float time=std::bit_cast<float>(tr.word(j,0));
                if(!std::isfinite(time)||time<0||(j&&time<=channel.times[j-1]))return fail("Invalid animation timestamp");
                channel.times[j]=time;
            }
            for(size_t j=0;j<output->count;++j){
                auto& value=channel.values[j];double norm=0;
                for(size_t q=0;q<(rotation?4u:3u);++q){
                    value[q]=std::bit_cast<float>(vr.word(j,q));
                    if(!std::isfinite(value[q]))return fail("Nonfinite animation value");
                    norm+=double(value[q])*value[q];
                }
                if(rotation&&(multiplier==1||j%3==1)){
                    if(std::abs(norm-1)>.002)return fail("Invalid animation quaternion");
                    for(float& v:value)v=float(v/std::sqrt(norm));
                }
            }
            clip.duration=std::max(clip.duration,channel.times.back());
            clip.channels.push_back(std::move(channel));
        }
        result.clips.push_back(std::move(clip));
    }
    out=std::move(result);return true;
}
}
