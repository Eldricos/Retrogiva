// SPDX-License-Identifier: GPL-3.0-or-later
#include "assets/gltf.h"
#include "cgltf.h"
#include <algorithm>
#include <cmath>
#include <limits>
#include <memory>
namespace retrogiva::assets {
namespace {
using namespace reluva::gfx;
constexpr size_t maxNodes=65536,maxScenes=4096,maxInstancePrimitives=1000000;
bool finite(const Mat4 &m){return std::all_of(m.begin(),m.end(),[](float v){return std::isfinite(v);});}
bool affine(const Mat4 &m){return finite(m)&&m[3]==0&&m[7]==0&&m[11]==0&&m[15]==1;}
bool normalTransform(const Mat4 &m,Mat4 &n,bool &mirrored){
    // Cofactors of the upper-left 3x3, in column-major order.
    const double a=m[0],b=m[4],c=m[8],d=m[1],e=m[5],f=m[9],g=m[2],h=m[6],i=m[10];
    const double cof[]={e*i-f*h,c*h-b*i,b*f-c*e, f*g-d*i,a*i-c*g,c*d-a*f, d*h-e*g,b*g-a*h,a*e-b*d};
    const double det=a*cof[0]+b*cof[3]+c*cof[6];
    if(!std::isfinite(det)||det==0)return false;
    mirrored=det<0;n=identity();
    for(int col=0;col<3;++col)for(int row=0;row<3;++row){
        double v=cof[col*3+row]/det;
        if(!std::isfinite(v)||std::abs(v)>std::numeric_limits<float>::max())return false;
        n[col*4+row]=float(v);
    }
    return true;
}
void include(Vec3 p,Vec3 &lo,Vec3 &hi,bool &has){
    if(!has){lo=hi=p;has=true;return;}
    for(int i=0;i<3;++i){lo[i]=std::min(lo[i],p[i]);hi[i]=std::max(hi[i],p[i]);}
}
}
bool importStaticScene(std::span<const uint8_t> bytes,StaticScene &out,std::string &error,int sceneIndex){
    out={};error.clear();
    auto fail=[&](const char *m){error=m;return false;};
    StaticScene result;
    if(!importStaticGlb(bytes,result.geometry,error))return false;
    // Reparse metadata for now; no external IO. Geometry owns all converted data.
    cgltf_options opt{};opt.type=cgltf_file_type_glb;cgltf_data *raw=nullptr;
    if(cgltf_parse(&opt,bytes.data(),bytes.size(),&raw)!=cgltf_result_success)return fail("Scene parse failed");
    std::unique_ptr<cgltf_data,decltype(&cgltf_free)> d(raw,cgltf_free);
    if(d->nodes_count>maxNodes||d->scenes_count>maxScenes)return fail("Scene count outside limits");
    if(sceneIndex< -1||(sceneIndex>=0&&size_t(sceneIndex)>=d->scenes_count))return fail("Scene index outside range");
    result.nodes.resize(d->nodes_count);
    std::vector<size_t> roots;
    for(size_t k=0;k<d->nodes_count;++k){
        const auto &src=d->nodes[k];auto &n=result.nodes[k];
        n.name=src.name?src.name:"";
        if(src.extras.data&&!parseObjectMetadata(src.extras.data,n.metadata,error)){
            error="Node "+std::to_string(k)+": "+error;return false;
        }
        if(src.has_mesh_gpu_instancing)return fail("GPU instancing extension unsupported");
        if(src.parent)n.parent=int(src.parent-d->nodes);else roots.push_back(k);
        if(src.mesh)n.mesh=int(src.mesh-d->meshes);
        if(src.has_matrix&&(src.has_translation||src.has_rotation||src.has_scale))return fail("Matrix and TRS cannot coexist");
        if(src.has_rotation){
            double len=0;for(float v:src.rotation)len+=double(v)*v;
            if(!std::isfinite(len)||std::abs(len-1)>0.001)return fail("Invalid rotation quaternion");
        }
        cgltf_node_transform_local(&src,n.local.data());
        if(!affine(n.local))return fail("Invalid local transform");
        for(size_t j=0;j<src.children_count;++j){
            size_t child=size_t(src.children[j]-d->nodes);
            if(child>=result.nodes.size()||src.children[j]->parent!=&src)return fail("Invalid child relationship");
            n.children.push_back(child);
        }
    }
    // Traverse every parentless tree, including nodes outside selected scene.
    // Any unvisited node indicates a cycle; no recursive traversal.
    std::vector<size_t> pending=roots;
    std::vector<bool> visited(result.nodes.size(),false);
    size_t count=0;
    while(!pending.empty()){
        size_t k=pending.back();pending.pop_back();auto &n=result.nodes[k];
        if(visited[k])return fail("Repeated node or cycle");
        visited[k]=true;++count;
        n.world=n.parent<0?n.local:multiply(result.nodes[size_t(n.parent)].world,n.local);
        if(!affine(n.world))return fail("Invalid world transform");
        if(n.mesh>=0&&!normalTransform(n.world,n.normalMatrix,n.mirrored))return fail("Singular or invalid mesh transform");
        pending.insert(pending.end(),n.children.begin(),n.children.end());
    }
    if(count!=result.nodes.size())return fail("Cycle in scene hierarchy");
    // All scene roots must be unique and parentless, even in unselected scenes.
    std::vector<size_t> rootStamp(result.nodes.size(),0);
    size_t totalRoots=0;
    for(size_t s=0;s<d->scenes_count;++s){
        const auto &scene=d->scenes[s];
        if(scene.nodes_count>maxInstancePrimitives-totalRoots)return fail("Scene root budget exceeded");
        totalRoots+=scene.nodes_count;
        for(size_t j=0;j<scene.nodes_count;++j){
            size_t k=size_t(scene.nodes[j]-d->nodes);
            if(k>=result.nodes.size()||result.nodes[k].parent>=0||rootStamp[k]==s+1)return fail("Invalid or duplicate scene root");
            rootStamp[k]=s+1;
        }
    }
    if(d->scenes_count){
        result.sceneIndex=sceneIndex>=0?sceneIndex:d->scene?int(d->scene-d->scenes):0;
        const auto &s=d->scenes[result.sceneIndex];result.name=s.name?s.name:"";
        for(size_t i=0;i<s.nodes_count;++i)result.roots.push_back(size_t(s.nodes[i]-d->nodes));
    }else result.roots=roots;
    pending.assign(result.roots.rbegin(),result.roots.rend());
    size_t primitiveBudget=0;
    while(!pending.empty()){
        size_t k=pending.back();pending.pop_back();auto &n=result.nodes[k];
        n.active=true;
        if(n.mesh>=0){
            const auto &mesh=result.geometry.meshes[size_t(n.mesh)];
            if(mesh.primitives.size()>maxInstancePrimitives-primitiveBudget)return fail("Instance primitive budget exceeded");
            primitiveBudget+=mesh.primitives.size();
            result.instances.push_back(k);
            for(const auto &p:mesh.primitives)for(unsigned corner=0;corner<8;++corner){
                Vec3 v{};for(unsigned axis=0;axis<3;++axis)v[axis]=(corner&(1u<<axis))?p.maximum[axis]:p.minimum[axis];
                v=transformPoint(n.world,v);
                for(float x:v)if(!std::isfinite(x))return fail("Nonfinite world bounds");
                include(v,n.minimum,n.maximum,n.hasBounds);
                include(v,result.minimum,result.maximum,result.hasBounds);
            }
        }
        pending.insert(pending.end(),n.children.rbegin(),n.children.rend());
    }
    if(!resolveObjectMetadata(result,error))return false;
    out=std::move(result);return true;
}
}
