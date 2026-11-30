// SPDX-License-Identifier: GPL-3.0-or-later
#include "assets/gltf.h"
#include "assets/skinned_glb.h"
#include "cgltf.h"
#include <algorithm>
#include <bit>
#include <cmath>
#include <cstring>
#include <memory>

namespace retrogiva::assets {
namespace {
constexpr size_t maxBytes=64u*1024u*1024u;
constexpr size_t maxVertices=1000000,maxIndices=3000000,maxPrimitives=16384;
uint32_t word(const uint8_t *p,size_t n){
    uint32_t v=0;for(size_t i=0;i<n;++i)v|=uint32_t(p[i])<<(8*i);return v;
}
struct Reader {
    const uint8_t *data=nullptr;
    size_t stride=0,component=0,count=0;
    cgltf_component_type type=cgltf_component_type_invalid;
    bool normalized=false;
    float value(size_t i,size_t c) const {
        auto v=word(data+i*stride+c*component,component);
        if(type==cgltf_component_type_r_32f)return std::bit_cast<float>(v);
        return normalized?float(v)/float(component==1?255:65535):float(v);
    }
    uint32_t index(size_t i)const{return word(data+i*stride,component);}
};
// Validate using subtraction/division before forming addresses; do not call
// cgltf's unchecked accessor readers or load external buffers.
bool reader(const cgltf_accessor *a,const cgltf_data &d,Reader &r){
    if(!a||a->is_sparse||!a->count||!a->buffer_view)return false;
    const auto &v=*a->buffer_view;
    if(v.has_meshopt_compression||v.buffer!=d.buffers||!d.bin)return false;
    const size_t n=cgltf_num_components(a->type),c=cgltf_component_size(a->component_type);
    if(!n||n>4||!c||c>4||v.offset>d.buffers[0].size||v.size>d.buffers[0].size-v.offset)return false;
    const size_t element=n*c,stride=a->stride;
    if(stride<element||stride%c||a->offset%c||v.offset%c||a->offset>v.size||element>v.size-a->offset)return false;
    if(a->count-1>(v.size-a->offset-element)/stride)return false;
    r={static_cast<const uint8_t*>(d.bin)+v.offset+a->offset,stride,c,a->count,a->component_type,a->normalized!=0};
    return true;
}
bool floats(const cgltf_accessor *a,cgltf_type shape){
    return a&&a->type==shape&&a->component_type==cgltf_component_type_r_32f&&!a->normalized;
}
bool normalizedUnsigned(const cgltf_accessor *a){
    return a&&a->normalized&&(a->component_type==cgltf_component_type_r_8u||a->component_type==cgltf_component_type_r_16u);
}
bool finiteValues(const Reader &r,size_t i,float *out,size_t n){
    for(size_t c=0;c<n;++c){out[c]=r.value(i,c);if(!std::isfinite(out[c]))return false;}return true;
}
}
bool importGeometry(std::span<const uint8_t> bytes,StaticGeometry &out,std::string &error,bool allowSkin){
    out={};error.clear();
    auto fail=[&](const char *m){error=m;return false;};
    if(bytes.size()<20||bytes.size()>maxBytes||std::memcmp(bytes.data(),"glTF",4)!=0||
       word(bytes.data()+4,4)!=2||word(bytes.data()+8,4)!=bytes.size())return fail("Invalid GLB header or size");
    cgltf_options opt{};opt.type=cgltf_file_type_glb;
    cgltf_data *raw=nullptr;
    if(cgltf_parse(&opt,bytes.data(),bytes.size(),&raw)!=cgltf_result_success)return fail("GLB parse failed");
    std::unique_ptr<cgltf_data,decltype(&cgltf_free)> d(raw,cgltf_free);
    if(!d->asset.version||std::strcmp(d->asset.version,"2.0")||
       (d->asset.min_version&&std::strcmp(d->asset.min_version,"2.0")))return fail("Unsupported asset version");
    for(size_t i=0;i<d->extensions_required_count;++i){
        const char *ext=d->extensions_required[i];
        if(!ext||(std::strcmp(ext,"KHR_materials_unlit")&&std::strcmp(ext,"KHR_materials_emissive_strength")))
            return fail("Required glTF extensions unsupported");
    }
    if(d->skins_count&&!allowSkin)return fail("Skinned geometry unsupported");
    if(d->buffers_count!=1||d->buffers[0].uri||!d->bin||d->buffers[0].size>d->bin_size||
       d->bin_size-d->buffers[0].size>3)return fail("Expected one embedded GLB buffer");
    if(!d->meshes_count||d->meshes_count>maxPrimitives)return fail("Mesh count outside limits");
    StaticGeometry result;
    size_t totalVertices=0,totalIndices=0,totalPrimitives=0;
    for(size_t mi=0;mi<d->meshes_count;++mi){
        const auto &m=d->meshes[mi];
        if(!m.primitives_count||m.primitives_count>maxPrimitives-totalPrimitives)return fail("Primitive count outside limits");
        totalPrimitives+=m.primitives_count;
        StaticMesh mesh;mesh.name=m.name?m.name:"";
        for(size_t pi=0;pi<m.primitives_count;++pi){
            const auto &p=m.primitives[pi];
            if(p.type!=cgltf_primitive_type_triangles||p.has_draco_mesh_compression||p.targets_count)return fail("Unsupported primitive topology or compression/morph targets");
            const cgltf_accessor *pos=nullptr,*normal=nullptr,*uv=nullptr,*uv2=nullptr,*color=nullptr;
            for(size_t ai=0;ai<p.attributes_count;++ai){
                const auto &a=p.attributes[ai];
                const cgltf_accessor **slot=nullptr;
                if(a.type==cgltf_attribute_type_position)slot=&pos;
                else if(a.type==cgltf_attribute_type_normal)slot=&normal;
                else if(a.type==cgltf_attribute_type_texcoord&&a.index==0)slot=&uv;
                else if(a.type==cgltf_attribute_type_texcoord&&a.index==1)slot=&uv2;
                else if(a.type==cgltf_attribute_type_color&&a.index==0)slot=&color;
                else if((a.type==cgltf_attribute_type_joints||a.type==cgltf_attribute_type_weights)&&!allowSkin)return fail("Skin attributes unsupported");
                if(slot){if(*slot||!a.data)return fail("Duplicate or missing attribute");*slot=a.data;}
            }
            Reader rp,rn,rt,rt2,rc,ri;
            if(!floats(pos,cgltf_type_vec3)||!reader(pos,*d,rp)||rp.count>maxVertices-totalVertices)return fail("Invalid POSITION accessor or vertex budget");
            if(normal&&(!floats(normal,cgltf_type_vec3)||!reader(normal,*d,rn)||rn.count!=rp.count))return fail("Invalid NORMAL accessor");
            if(uv&&(uv->type!=cgltf_type_vec2||(!floats(uv,cgltf_type_vec2)&&!normalizedUnsigned(uv))||!reader(uv,*d,rt)||rt.count!=rp.count))return fail("Invalid TEXCOORD_0 accessor");
            if(uv2&&(uv2->type!=cgltf_type_vec2||(!floats(uv2,cgltf_type_vec2)&&!normalizedUnsigned(uv2))||!reader(uv2,*d,rt2)||rt2.count!=rp.count))return fail("Invalid TEXCOORD_1 accessor");
            if(color&&((color->type!=cgltf_type_vec3&&color->type!=cgltf_type_vec4)||
                (!floats(color,color->type)&&!normalizedUnsigned(color))||!reader(color,*d,rc)||rc.count!=rp.count))return fail("Invalid COLOR_0 accessor");
            size_t indexCount=rp.count;
            if(p.indices){
                const auto *a=p.indices;
                if(a->type!=cgltf_type_scalar||a->normalized||
                   (a->component_type!=cgltf_component_type_r_8u&&a->component_type!=cgltf_component_type_r_16u&&a->component_type!=cgltf_component_type_r_32u)||
                   !reader(a,*d,ri)||ri.stride!=ri.component)return fail("Invalid index accessor");
                indexCount=ri.count;
            }
            if(indexCount%3||indexCount>maxIndices-totalIndices)return fail("Invalid triangle index count or budget");
            totalVertices+=rp.count;totalIndices+=indexCount;
            StaticPrimitive primitive;primitive.hasUv2=uv2!=nullptr;
            if(p.material)primitive.material=int(p.material-d->materials);
            primitive.vertices.resize(rp.count);
            for(size_t i=0;i<rp.count;++i){
                auto &v=primitive.vertices[i];
                if(!finiteValues(rp,i,v.pos,3))return fail("Nonfinite position");
                v.normal[1]=1;
                if(normal&&!finiteValues(rn,i,v.normal,3))return fail("Nonfinite normal");
                if(uv&&!finiteValues(rt,i,v.uv,2))return fail("Nonfinite UV");
                if(uv2&&!finiteValues(rt2,i,v.uv2,2))return fail("Nonfinite secondary UV");
                float rgba[4]={1,1,1,1};
                if(color&&!finiteValues(rc,i,rgba,cgltf_num_components(color->type)))return fail("Nonfinite color");
                for(size_t c=0;c<4;++c)v.color[c]=uint8_t(std::lround(std::clamp(rgba[c],0.f,1.f)*255.f));
                for(size_t c=0;c<3;++c){
                    if(i==0)primitive.minimum[c]=primitive.maximum[c]=v.pos[c];
                    else{primitive.minimum[c]=std::min(primitive.minimum[c],v.pos[c]);primitive.maximum[c]=std::max(primitive.maximum[c],v.pos[c]);}
                }
            }
            primitive.indices.resize(indexCount);
            for(size_t i=0;i<indexCount;++i){
                uint32_t index=p.indices?ri.index(i):uint32_t(i);
                if(index>=rp.count)return fail("Index outside vertex range");
                primitive.indices[i]=index;
            }
            mesh.primitives.push_back(std::move(primitive));
        }
        result.meshes.push_back(std::move(mesh));
    }
    out=std::move(result);return true;
}
bool importStaticGlb(std::span<const uint8_t> bytes,StaticGeometry &out,std::string &error){
    return importGeometry(bytes,out,error,false);
}
}
