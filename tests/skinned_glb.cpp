// SPDX-License-Identifier: GPL-3.0-or-later
#include "assets/skinned_glb.h"
#include <bit>
#include <cmath>
#include <iostream>
#include <stdexcept>
using namespace retrogiva::assets;
void check(bool b,const char* m){if(!b)throw std::runtime_error(m);}
void word(std::vector<uint8_t>& b,uint32_t v){for(int i=0;i<4;++i)b.push_back(uint8_t(v>>(8*i)));}
void f(std::vector<uint8_t>& b,float v){word(b,std::bit_cast<uint32_t>(v));}
struct Fixture{std::string j;std::vector<uint8_t> b;};
Fixture fixture(){
    Fixture x;
    for(float v:{0.f,0.f,0.f,1.f,0.f,0.f,0.f,1.f,0.f})f(x.b,v);
    for(int i=0;i<3;++i){x.b.insert(x.b.end(),{0,1,0,0});}
    for(int i=0;i<3;++i){x.b.insert(x.b.end(),{128,127,0,0});}
    for(int j=0;j<2;++j)for(int k=0;k<16;++k)f(x.b,k%5==0?1.f:0.f);
    x.j=R"({"asset":{"version":"2.0"},"buffers":[{"byteLength":188}],"bufferViews":[{"buffer":0,"byteLength":36},{"buffer":0,"byteOffset":36,"byteLength":12},{"buffer":0,"byteOffset":48,"byteLength":12},{"buffer":0,"byteOffset":60,"byteLength":128}],"accessors":[{"bufferView":0,"componentType":5126,"count":3,"type":"VEC3"},{"bufferView":1,"componentType":5121,"count":3,"type":"VEC4"},{"bufferView":2,"componentType":5121,"normalized":true,"count":3,"type":"VEC4"},{"bufferView":3,"componentType":5126,"count":2,"type":"MAT4"}],"meshes":[{"primitives":[{"attributes":{"POSITION":0,"JOINTS_0":1,"WEIGHTS_0":2}}]}],"nodes":[{"name":"Mesh","mesh":0,"skin":0},{"name":"Root","children":[2]},{"name":"Helper","children":[3]},{"name":"Tip","translation":[0,1,0]}],"skins":[{"joints":[3,1],"skeleton":1,"inverseBindMatrices":3}],"scenes":[{"nodes":[0,1]}],"scene":0})";
    return x;
}
std::vector<uint8_t> glb(Fixture x){
    while(x.j.size()%4)x.j+=' ';while(x.b.size()%4)x.b.push_back(0);
    std::vector<uint8_t> b;word(b,0x46546c67);word(b,2);word(b,uint32_t(28+x.j.size()+x.b.size()));
    word(b,uint32_t(x.j.size()));word(b,0x4e4f534a);b.insert(b.end(),x.j.begin(),x.j.end());
    word(b,uint32_t(x.b.size()));word(b,0x004e4942);b.insert(b.end(),x.b.begin(),x.b.end());return b;
}
void edit(Fixture& x,std::string_view a,std::string_view b){auto i=x.j.find(a);check(i!=std::string::npos,"fixture edit");x.j.replace(i,a.size(),b);}
void animationTests(){
    auto x=fixture();SkinnedAsset a;std::string e;
    // Two timestamps and two translation keys appended to the skin fixture.
    for(float v:{1.f,3.f,0.f,2.f,0.f,4.f,6.f,0.f})f(x.b,v);
    edit(x,"\"byteLength\":188","\"byteLength\":220");
    edit(x,"\"byteLength\":128}]","\"byteLength\":128},{\"buffer\":0,\"byteOffset\":188,\"byteLength\":8},{\"buffer\":0,\"byteOffset\":196,\"byteLength\":24}]");
    edit(x,"\"type\":\"MAT4\"}]","\"type\":\"MAT4\"},{\"bufferView\":4,\"componentType\":5126,\"count\":2,\"type\":\"SCALAR\"},{\"bufferView\":5,\"componentType\":5126,\"count\":2,\"type\":\"VEC3\"}]");
    edit(x,"\"scene\":0",R"("animations":[{"name":"Walk","samplers":[{"input":4,"output":5,"interpolation":"LINEAR"}],"channels":[{"sampler":0,"target":{"node":3,"path":"translation"}}]}],"scene":0)");
    if(!importSkinnedGlb(glb(x),a,e))throw std::runtime_error(e);
    check(a.clips.size()==1&&a.clips[0].duration==3&&a.clips[0].name=="Walk","clip import");
    std::vector<LocalPose> p;
    auto sample=[&](double time,Playback mode){check(sampleClip(a,0,time,mode,p,e),"sample");};
    sample(2,Playback::clamp);check(p[3].translation[0]==2&&p[3].translation[1]==4&&p[2].scale[0]==1,"linear/default");
    sample(0,Playback::clamp);check(p[3].translation[1]==2,"before first");
    sample(9,Playback::clamp);check(p[3].translation[0]==4,"clamp end");
    sample(5,Playback::loop);check(p[3].translation[0]==2,"loop");
    sample(-1,Playback::loop);check(p[3].translation[0]==2,"negative loop");
    sample(3,Playback::loop);check(p[3].translation[0]==0,"loop boundary");
    auto& ch=a.clips[0].channels[0];
    ch.interpolation=Interpolation::step;sample(2.9,Playback::clamp);check(p[3].translation[0]==0,"step");
    ch.path=ChannelPath::rotation;ch.interpolation=Interpolation::linear;
    ch.values={{0,0,0,1},{0,0,-1,0}};
    sample(2,Playback::clamp);check(std::abs(p[3].rotation[2]+.70710678f)<1e-5,"slerp");
    ch.values={{0,0,0,1},{0,0,0,-1}};
    sample(2,Playback::clamp);check(std::abs(p[3].rotation[3]-1)<1e-6,"shortest arc");
    ch.path=ChannelPath::translation;ch.interpolation=Interpolation::cubicSpline;
    ch.values={{0,0,0,0},{0,0,0,0},{2,0,0,0},{0,0,0,0},{0,0,0,0},{0,0,0,0}};
    sample(2,Playback::clamp);check(std::abs(p[3].translation[0]-.5f)<1e-6,"cubic tangent scaled by interval");
    check(!sampleClip(a,99,0,Playback::clamp,p,e)&&p.empty(),"invalid sample");
    auto reject=[&](Fixture y){check(!importSkinnedGlb(glb(y),a,e)&&a.clips.empty(),"invalid animation");};
    auto y=x;for(int i=0;i<4;++i)y.b[192+i]=y.b[188+i];reject(y);
    y=x;edit(y,"\"path\":\"translation\"","\"path\":\"weights\"");reject(y);
    y=x;edit(y,"\"type\":\"VEC3\"}]","\"type\":\"VEC4\"}]");reject(y);
    y=x;edit(y,"\"interpolation\":\"LINEAR\"","\"interpolation\":\"CUBICSPLINE\"");reject(y);
}
void poseTests(){
    using namespace reluva::gfx;
    auto x=fixture();SkinnedAsset a;std::string e;
    if(!importSkinnedGlb(glb(x),a,e))throw std::runtime_error(e);
    std::vector<LocalPose> p;defaultLocalPose(a,p);
    EvaluatedPose evaluated;JointPalette palette;
    auto eval=[&](){if(!evaluatePose(a,p,evaluated,e))throw std::runtime_error(e);};
    auto pal=[&](size_t k){if(!buildJointPalette(a,evaluated,k,palette,e))throw std::runtime_error(e);};
    auto near=[](float x,float y){return std::abs(x-y)<1e-4f;};
    auto same=[&](const Mat4& m,const Mat4& n){for(size_t i=0;i<16;++i)check(near(m[i],n[i]),"matrix mismatch");};
    // Establish a known bind pose; fixture joints are tip then root.
    a.skins[0].inverseBind[0][13]=-1;
    eval();pal(0);
    same(palette.matrices[0],identity());same(palette.matrices[1],identity());
    // Non-joint helper, rotated/scaled root, mesh instance independent.
    p[1].translation={10,0,0};p[1].rotation={0,0,.70710678f,.70710678f};p[1].scale={2,3,4};
    p[2].translation={2,0,0};p[0].translation={5,0,0};
    eval();pal(0);
    auto tip=transformPoint(evaluated.world[3],{0,0,0});
    check(near(tip[0],7)&&near(tip[1],4),"parent rotation/scale and helper");
    auto local=transformPoint(palette.matrices[0],{0,1,0});
    auto world=transformPoint(evaluated.world[0],local);
    check(near(world[0],7)&&near(world[1],4),"mesh-relative palette");
    check(near(palette.matrices[1][12],5),"palette source order");
    // Nontrivial mesh inverse (rotation, nonuniform scale, reflection).
    p[0].rotation={0,0,.70710678f,.70710678f};p[0].scale={-2,3,4};
    eval();pal(0);
    same(multiply(evaluated.world[0],palette.matrices[0]),multiply(evaluated.world[3],a.skins[0].inverseBind[0]));
    // A second mesh node sharing the same skin needs its own palette.
    a.nodes.push_back(a.nodes[0]);a.parentFirst.push_back(4);
    p.push_back(p[0]);p[4].translation={-2,0,0};
    eval();pal(4);
    same(multiply(evaluated.world[4],palette.matrices[0]),multiply(evaluated.world[3],a.skins[0].inverseBind[0]));
    // Matrix-authored ancestor: preserve shear, do not recompose as TRS.
    a.nodes[2].matrixAuthored=true;p[2].matrixAuthored=true;p[2].matrix=identity();p[2].matrix[4]=.5f;
    eval();same(evaluated.local[2],p[2].matrix);
    // Sampled animation drives the same evaluation path.
    AnimationClip clip;clip.duration=2;AnimationChannel ch;ch.node=3;ch.times={0,2};
    ch.values={{0,1,0,0},{0,3,0,0}};clip.channels.push_back(ch);a.clips.push_back(clip);
    a.nodes[2].local=p[2].matrix;
    check(sampleClip(a,0,1,Playback::clamp,p,e),"sample");
    eval();check(near(evaluated.local[3][13],2),"sampled local");
    auto good=p;
    p[3].scale[0]=0;check(!evaluatePose(a,p,evaluated,e)&&evaluated.world.empty(),"zero scale");
    p=good;p[3].rotation={0,0,0,0};check(!evaluatePose(a,p,evaluated,e),"bad quaternion");
    p=good;p[2].matrix[3]=1;check(!evaluatePose(a,p,evaluated,e),"projective matrix");
    p=good;eval();check(!buildJointPalette(a,evaluated,3,palette,e)&&palette.matrices.empty(),"unbound node");
    a.skins[0].joints[0]=99;check(!buildJointPalette(a,evaluated,0,palette,e),"bad joint");
    a.skins[0].joints[0]=3;
    a.parentFirst={3,0,1,2,4};check(!evaluatePose(a,p,evaluated,e),"parent order");
}
void gpuSkinInputTests(){
    using namespace reluva::gfx;
    SkinnedAsset a;std::string e;
    if(!importSkinnedGlb(glb(fixture()),a,e))throw std::runtime_error(e);
    const auto& prim=a.geometry.meshes[0].primitives[0];
    auto inf=a.influences[0][0];
    check(validSkinMesh(prim.vertices,prim.indices,inf,2),"imported GPU input");
    inf[0].joints[0]=2;check(!validSkinMesh(prim.vertices,prim.indices,inf,2),"bad joint");
    inf=a.influences[0][0];inf[0].weights[0]=0;check(!validSkinMesh(prim.vertices,prim.indices,inf,2),"bad sum");
    inf=a.influences[0][0];inf.pop_back();check(!validSkinMesh(prim.vertices,prim.indices,inf,2),"bad count");
    inf=a.influences[0][0];inf[0].joints[0]=255;check(validSkinMesh(prim.vertices,prim.indices,inf,256),"max joint");
    check(!validSkinMesh(prim.vertices,prim.indices,inf,257),"joint budget");
    auto indices=prim.indices;indices[0]=99;check(!validSkinMesh(prim.vertices,indices,inf,256),"bad index");
    std::vector<Mat4> palette(256,identity());
    check(validSkinPalette(palette,256),"palette");palette[255][0]=-2;check(validSkinPalette(palette,256),"reflection");
    palette[255][0]=0;check(!validSkinPalette(palette,256),"singular");
    palette[255]=identity();palette[255][3]=1;check(!validSkinPalette(palette,256),"projective");
    check(!validSkinPalette(palette,255),"palette count");
}
int main(int argc,char** argv){try{
    if(argc==2&&std::string_view(argv[1])=="gpu-input"){gpuSkinInputTests();return 0;}
    if(argc==2&&std::string_view(argv[1])=="pose"){poseTests();return 0;}
    if(argc==2&&std::string_view(argv[1])=="animation"){animationTests();return 0;}

    auto x=fixture();SkinnedAsset a;std::string e;
    if(!importSkinnedGlb(glb(x),a,e))throw std::runtime_error(e);
    check(a.nodes.size()==4&&a.nodes[3].parent==2&&a.nodes[3].translation[1]==1,"hierarchy");
    check(a.skins[0].joints==std::vector<size_t>{3,1}&&a.skins[0].inverseBind[1][15]==1,"palette order");
    check(a.parentFirst.size()==4&&a.influences[0][0].size()==3,"geometry");
    auto v=a.influences[0][0][0];check(v.joints[1]==1&&std::abs(v.weights[0]-128.f/255)<1e-6,"weights");
    StaticGeometry g;check(!importStaticGlb(glb(x),g,e),"static rejects skin");
    edit(x,",\"inverseBindMatrices\":3","");check(importSkinnedGlb(glb(x),a,e)&&a.skins[0].inverseBind[0][0]==1,"identity default");
    auto reject=[&](Fixture y){check(!importSkinnedGlb(glb(y),a,e)&&a.nodes.empty()&&!e.empty(),"transactional rejection");};
    x=fixture();x.b[36]=2;reject(x);
    x=fixture();x.b[48]=x.b[49]=0;reject(x);
    x=fixture();edit(x,"\"joints\":[3,1]","\"joints\":[3,3]");reject(x);
    x=fixture();edit(x,"\"skeleton\":1","\"skeleton\":0");reject(x);
    x=fixture();edit(x,"\"WEIGHTS_0\":2","\"WEIGHTS_1\":2");reject(x);
    x=fixture();x.b[62]=128;x.b[63]=127;reject(x);
    x=fixture();edit(x,"\"byteLength\":128","\"byteLength\":127");reject(x);
    return 0;
}catch(const std::exception& e){std::cerr<<e.what()<<'\n';return 1;}}
