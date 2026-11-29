// SPDX-License-Identifier: GPL-3.0-or-later
#include "assets/gltf.h"
#include <cmath>
#include <iostream>
#include <stdexcept>
#include <string_view>
using namespace retrogiva::assets;
using namespace retrogiva::material;
void check(bool b,const char *m){if(!b)throw std::runtime_error(m);}
void word(std::vector<uint8_t>& b,uint32_t v){for(int i=0;i<4;++i)b.push_back(uint8_t(v>>(8*i)));}
std::vector<uint8_t> glb(std::string fields,std::vector<uint8_t> bin={}){
    std::string j="{\"asset\":{\"version\":\"2.0\"}"+(fields.empty()?"":","+fields)+"}";
    while(j.size()%4)j+=' ';while(bin.size()%4)bin.push_back(0);
    std::vector<uint8_t> b;word(b,0x46546c67);word(b,2);word(b,uint32_t(20+j.size()+(bin.empty()?0:8+bin.size())));
    word(b,uint32_t(j.size()));word(b,0x4e4f534a);b.insert(b.end(),j.begin(),j.end());
    if(!bin.empty()){word(b,uint32_t(bin.size()));word(b,0x004e4942);b.insert(b.end(),bin.begin(),bin.end());}return b;
}
MaterialAssets load(const std::vector<uint8_t>& b){MaterialAssets a;std::string e;if(!importGlbMaterials(b,a,e))throw std::runtime_error(e);return a;}
std::vector<uint8_t> png(){reluva::image::Image i;i.w=2;i.h=1;i.rgba={10,20,30,40,50,60,70,80};return reluva::image::encodePng(i);}
std::vector<uint8_t> jpeg(){return {255,216,255,224,0,16,74,70,73,70,0,1,1,0,0,1,0,1,0,0,255,219,0,67,0,2,1,1,1,1,1,2,1,1,1,2,2,2,2,2,4,3,2,2,2,2,5,4,4,3,4,6,5,6,6,6,5,6,6,6,7,9,8,6,7,9,7,6,6,8,11,8,9,10,10,10,10,10,6,8,11,12,11,10,12,9,10,10,10,255,219,0,67,1,2,2,2,2,2,2,5,3,3,5,10,7,6,7,10,10,10,10,10,10,10,10,10,10,10,10,10,10,10,10,10,10,10,10,10,10,10,10,10,10,10,10,10,10,10,10,10,10,10,10,10,10,10,10,10,10,10,10,10,10,10,10,10,10,255,192,0,17,8,0,1,0,2,3,1,34,0,2,17,1,3,17,1,255,196,0,21,0,1,1,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,6,255,196,0,20,16,1,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,255,196,0,21,1,1,1,0,0,0,0,0,0,0,0,0,0,0,0,0,0,7,8,255,196,0,20,17,1,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,255,218,0,12,3,1,0,2,17,3,17,0,63,0,180,1,66,2,223,255,217};}
std::string imageFields(size_t n,std::string mime="image/png"){
    return "\"buffers\":[{\"byteLength\":"+std::to_string(n)+"}],\"bufferViews\":[{\"buffer\":0,\"byteLength\":"+std::to_string(n)+"}],\"images\":[{\"bufferView\":0,\"mimeType\":\""+mime+"\"}]";
}
void images(){
    auto p=png();auto a=load(glb(imageFields(p.size())+R"(,"textures":[{"source":0},{"source":0}])",p));
    check(a.images.size()==1&&a.textures.size()==2&&a.textures[0].image==0&&a.textures[1].image==0,"shared image");
    check(a.images[0].w==2&&a.images[0].h==1&&a.images[0].rgba==std::vector<uint8_t>{10,20,30,40,50,60,70,80},"PNG pixels");
    auto j=jpeg();a=load(glb(imageFields(j.size(),"image/jpeg"),j));
    check(a.images[0].w==2&&a.images[0].h==1&&a.images[0].rgba[3]==255,"JPEG dimensions/alpha");
    check(std::abs(int(a.images[0].rgba[0])-100)<=3&&std::abs(int(a.images[0].rgba[1])-150)<=3&&std::abs(int(a.images[0].rgba[2])-200)<=3,"JPEG color");
}
void materials(){
    auto p=png();auto a=load(glb(imageFields(p.size())+R"(,"textures":[{"source":0}],"extensionsRequired":["KHR_materials_unlit"],"materials":[{"name":"Opaque","pbrMetallicRoughness":{"baseColorFactor":[0.2,0.4,0.6,0.5],"baseColorTexture":{"index":0}}},{"alphaMode":"MASK","alphaCutoff":0.25,"doubleSided":true},{"alphaMode":"BLEND","extensions":{"KHR_materials_unlit":{}},"pbrMetallicRoughness":{"baseColorFactor":[1,1,1,0.5]}}])",p));
    check(a.materials.size()==3&&a.materials[0].baseTexture==0&&a.materials[0].value.tint[3]==1,"opaque material");
    std::vector<reluva::gfx::TextureId> ids{19};Material m;Instance i;i.mesh=1;i.indexCount=3;
    check(bindMaterial(a,0,ids,m)&&m.base==19&&m.tint[0]==.2f,"texture bind");
    check(bindMaterial(a,1,ids,m)&&m.doubleSided&&m.cutoff==.25f,"mask");
    auto d=passes(m,i,0);check(d[0].state.alphaTest==AlphaTest::kCompare&&d[0].alphaSource==ColorSource::kVertex,"mask alpha");
    check(bindMaterial(a,2,ids,m)&&m.lighting==Lighting::unlit&&m.tint[3]==.5f,"blend unlit");
    d=passes(m,i,0);check(d[0].rgbSource==ColorSource::kVertex&&d[0].alphaSource==ColorSource::kVertex&&!d[0].state.depthWrite,"unlit color and alpha");
    check(bindMaterial(a,-1,ids,m)&&m.base==0&&m.tint[0]==1,"fallback");
    check(!bindMaterial(a,0,{},m)&&!bindMaterial(a,3,ids,m),"missing binding");
}
void samplers(){
    auto p=png();auto a=load(glb(imageFields(p.size())+R"(,"samplers":[{"minFilter":9728,"magFilter":9728,"wrapS":33071,"wrapT":33071},{"minFilter":9985,"magFilter":9729},{"minFilter":9986,"magFilter":9729,"wrapS":33648}],"textures":[{"source":0,"sampler":0},{"source":0,"sampler":1},{"source":0,"sampler":2},{"source":0}])",p));
    auto &x=a.textures;check(x[0].sampler.nearest&&!x[0].sampler.mipmaps&&x[0].sampler.clamp,"nearest clamp");
    check(!x[1].sampler.nearest&&x[1].sampler.mipmaps&&x[1].sampler.mipNearest,"bilinear mip");
    check(x[2].sampler.nearest&&x[2].sampler.mipNearest&&!x[2].sampler.clamp&&!a.warnings.empty(),"approximation");
    check(x[3].sampler.mipmaps&&!x[3].sampler.nearest,"default sampler");
}
void emission(){
    auto a=load(glb(R"("extensionsRequired":["KHR_materials_emissive_strength"],"materials":[{"emissiveFactor":[0.25,0.5,0.75],"extensions":{"KHR_materials_emissive_strength":{"emissiveStrength":2}}},{"emissiveFactor":[1,1,1]},{"alphaMode":"BLEND","emissiveFactor":[1,1,1]}])"));
    check(a.images.size()==1&&a.textures.size()==1&&a.materials[0].emissiveTexture==0&&a.materials[1].emissiveTexture==0,"shared white emission");
    Material m;std::vector<reluva::gfx::TextureId> ids{23};check(bindMaterial(a,0,ids,m),"emission bind");
    Instance i;i.mesh=1;i.indexCount=3;auto d=passes(m,i,0);
    check(d.size()==2&&d[1].texture==23&&d[1].color[0]==.5f&&d[1].color[1]==1&&d[1].color[2]==1,"emission tint");
    check(a.materials[2].emissiveTexture==-1&&!a.warnings.empty(),"nonopaque emission omitted");
    auto p=png();a=load(glb(imageFields(p.size())+R"(,"textures":[{"source":0}],"materials":[{"emissiveTexture":{"index":0},"emissiveFactor":[1,0.5,0.25]}])",p));
    check(a.textures.size()==1&&a.materials[0].emissiveTexture==0,"textured emission");
}
void rejected(){
    auto reject=[](const auto &b){MaterialAssets a;a.materials.resize(1);std::string e;check(!importGlbMaterials(b,a,e)&&a.materials.empty()&&!e.empty(),"reject malformed materials");};
    auto p=png();reject(glb(imageFields(p.size(),"image/jpeg"),p));
    reject(glb(imageFields(p.size()+8),p));reject(glb(R"("images":[{"uri":"external.png"}])"));
    reject(glb(R"("extensionsRequired":["KHR_texture_transform"])"));
    reject(glb(R"("materials":[{"pbrMetallicRoughness":{"baseColorFactor":[2,1,1,1]}}])"));
    reject(glb(imageFields(p.size())+R"(,"textures":[{"source":0}],"materials":[{"pbrMetallicRoughness":{"baseColorTexture":{"index":0,"texCoord":1}}}])",p));
    p[0]=0;reject(glb(imageFields(p.size()),p));
}
int main(int argc,char **argv){try{if(argc!=2)return 2;std::string_view t=argv[1];
    if(t=="images")images();else if(t=="materials")materials();else if(t=="samplers")samplers();else if(t=="emission")emission();else if(t=="rejected")rejected();else return 2;
    return 0;}catch(const std::exception&e){std::cerr<<e.what()<<'\n';return 1;}}
