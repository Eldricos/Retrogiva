// SPDX-License-Identifier: GPL-3.0-or-later
#include "assets/gltf.h"
#include "cgltf.h"
#define STBI_NO_STDIO
#include "stb_image.h"
#include <algorithm>
#include <cmath>
#include <cstring>
#include <memory>
namespace retrogiva::assets {
bool parseLightmapExtra(std::string_view,int&);
namespace {
using namespace reluva::gfx;
constexpr size_t maxBytes=64u*1024u*1024u,maxDecoded=128u*1024u*1024u,maxSlots=4096;
constexpr int maxDimension=4096;
uint32_t le32(const uint8_t *p){return uint32_t(p[0])|(uint32_t(p[1])<<8)|(uint32_t(p[2])<<16)|(uint32_t(p[3])<<24);}
bool unit(float v){return std::isfinite(v)&&v>=0&&v<=1;}
bool supported(const char *s){return s&&(!std::strcmp(s,"KHR_materials_unlit")||!std::strcmp(s,"KHR_materials_emissive_strength"));}
bool sampler(const cgltf_sampler *s,TextureParams &p,std::vector<std::string>& warnings){
    // Renderer has shared S/T wrap and min/mag filter. Prefer explicit min.
    p={};p.mipmaps=true;
    if(!s)return true;
    auto wrap=[](cgltf_wrap_mode m){return m==cgltf_wrap_mode_repeat||m==cgltf_wrap_mode_clamp_to_edge||m==cgltf_wrap_mode_mirrored_repeat;};
    if(!wrap(s->wrap_s)||!wrap(s->wrap_t))return false;
    p.clamp=s->wrap_s==cgltf_wrap_mode_clamp_to_edge&&s->wrap_t==cgltf_wrap_mode_clamp_to_edge;
    if(s->wrap_s!=s->wrap_t||s->wrap_s==cgltf_wrap_mode_mirrored_repeat||s->wrap_t==cgltf_wrap_mode_mirrored_repeat)
        warnings.push_back("Mixed or mirrored wrapping approximated as repeat");
    if(s->mag_filter!=cgltf_filter_type_undefined&&s->mag_filter!=cgltf_filter_type_nearest&&s->mag_filter!=cgltf_filter_type_linear)return false;
    switch(s->min_filter){
    case cgltf_filter_type_undefined:p.nearest=s->mag_filter==cgltf_filter_type_nearest;break;
    case cgltf_filter_type_nearest:p.nearest=true;p.mipmaps=false;break;
    case cgltf_filter_type_linear:p.mipmaps=false;break;
    case cgltf_filter_type_nearest_mipmap_nearest:p.nearest=true;p.mipNearest=true;break;
    case cgltf_filter_type_linear_mipmap_nearest:p.mipNearest=true;break;
    case cgltf_filter_type_nearest_mipmap_linear:p.nearest=true;p.mipNearest=true;warnings.push_back("Nearest with linear mip blend approximated as nearest mip");break;
    case cgltf_filter_type_linear_mipmap_linear:break;
    default:return false;
    }
    if(s->min_filter!=cgltf_filter_type_undefined&&s->mag_filter!=cgltf_filter_type_undefined&&
        p.nearest!=(s->mag_filter==cgltf_filter_type_nearest))warnings.push_back("Different min/mag filters approximated using min filter");
    return true;
}
bool textureSlot(const cgltf_texture_view &v,const cgltf_data &d,int &out){
    out=-1;if(!v.texture)return true;
    if(v.texcoord!=0||v.has_transform)return false;
    out=int(v.texture-d.textures);return out>=0&&size_t(out)<d.textures_count;
}
}
bool importGlbMaterials(std::span<const uint8_t> bytes,MaterialAssets &out,std::string &error){
    out={};error.clear();auto fail=[&](const char *m){error=m;return false;};
    if(bytes.size()<20||bytes.size()>maxBytes||std::memcmp(bytes.data(),"glTF",4)||
        le32(bytes.data()+4)!=2||le32(bytes.data()+8)!=bytes.size())return fail("Invalid GLB header or size");
    cgltf_options opt{};opt.type=cgltf_file_type_glb;cgltf_data *raw=nullptr;
    if(cgltf_parse(&opt,bytes.data(),bytes.size(),&raw)!=cgltf_result_success)return fail("Material GLB parse failed");
    std::unique_ptr<cgltf_data,decltype(&cgltf_free)> d(raw,cgltf_free);
    if(!d->asset.version||std::strcmp(d->asset.version,"2.0")||
        (d->asset.min_version&&std::strcmp(d->asset.min_version,"2.0")))return fail("Unsupported asset version");
    for(size_t i=0;i<d->extensions_required_count;++i)if(!supported(d->extensions_required[i]))return fail("Required extension unsupported");
    if(d->images_count>maxSlots||d->textures_count>maxSlots||d->materials_count>maxSlots)return fail("Material asset count outside limits");
    MaterialAssets result;result.fallback.value.name="gltf-default";result.fallback.value.vertexAlpha=true;
    if(d->images_count&&(d->buffers_count!=1||d->buffers[0].uri||!d->bin||
       d->buffers[0].size>d->bin_size||d->bin_size-d->buffers[0].size>3))return fail("Expected embedded image buffer");
    size_t total=0;
    for(size_t i=0;i<d->images_count;++i){
        const auto &im=d->images[i];
        if(im.uri||!im.buffer_view||!im.mime_type)return fail("External or data URI images unsupported");
        const auto &v=*im.buffer_view;
        if(v.buffer!=d->buffers||v.has_meshopt_compression||v.offset>d->buffers[0].size||
           v.size>d->buffers[0].size-v.offset||!v.size)return fail("Image buffer range invalid");
        const auto *p=static_cast<const uint8_t*>(d->bin)+v.offset;
        const uint8_t png[]={137,80,78,71,13,10,26,10};
        bool isPng=!std::strcmp(im.mime_type,"image/png")&&v.size>=8&&!std::memcmp(p,png,8);
        bool isJpeg=!std::strcmp(im.mime_type,"image/jpeg")&&v.size>=3&&p[0]==255&&p[1]==216&&p[2]==255;
        if(!isPng&&!isJpeg)return fail("Unsupported image MIME type or signature");
        int w=0,h=0,c=0;
        if(!stbi_info_from_memory(p,int(v.size),&w,&h,&c)||w<=0||h<=0||w>maxDimension||h>maxDimension)
            return fail("Image dimensions outside limits or invalid");
        size_t decoded=size_t(w)*size_t(h)*4;
        if(decoded>maxDecoded-total)return fail("Decoded image budget exceeded");
        reluva::image::Image image;
        auto e=reluva::image::decode(std::vector<uint8_t>(p,p+v.size),image);
        if(e||image.w!=w||image.h!=h||image.rgba.size()!=decoded)return fail("Image decoding failed");
        total+=decoded;result.images.push_back(std::move(image));
    }
    for(size_t i=0;i<d->textures_count;++i){
        const auto &t=d->textures[i];
        if(!t.image)return fail("Texture missing core image");
        ImportedTexture texture;texture.image=int(t.image-d->images);
        if(texture.image<0||size_t(texture.image)>=result.images.size()||!sampler(t.sampler,texture.sampler,result.warnings))return fail("Invalid texture or sampler");
        if(t.has_basisu||t.has_webp)result.warnings.push_back("Compressed texture extension ignored in favor of core image");
        result.textures.push_back(texture);
    }
    int white=-1;
    // Lightmap variants share image bytes but always use clamp and bilinear
    // without mipmaps to avoid atlas bleed. Cache by decoded image index.
    std::vector<int> lightmapSlots(result.images.size(),-1);
    for(size_t i=0;i<d->materials_count;++i){
        const auto &src=d->materials[i];ImportedMaterial m;auto &v=m.value;
        v.name="gltf-"+std::to_string(i)+(src.name?std::string("-")+src.name:"");
        m.gltfUnlit=src.unlit!=0;v.lighting=m.gltfUnlit?material::Lighting::unlit:material::Lighting::vertexColor;
        v.unlitVertexColor=m.gltfUnlit;v.vertexAlpha=true;v.doubleSided=src.double_sided!=0;
        const auto &p=src.pbr_metallic_roughness;
        for(int k=0;k<4;++k){if(!unit(p.base_color_factor[k]))return fail("Invalid base color factor");v.tint[k]=p.base_color_factor[k];}
        switch(src.alpha_mode){
        case cgltf_alpha_mode_opaque:v.surface=material::SurfaceMode::opaque;v.tint[3]=1;break;
        case cgltf_alpha_mode_mask:v.surface=material::SurfaceMode::cutout;break;
        case cgltf_alpha_mode_blend:v.surface=material::SurfaceMode::translucent;break;
        default:return fail("Invalid alpha mode");
        }
        if(!std::isfinite(src.alpha_cutoff)||src.alpha_cutoff<0)return fail("Invalid alpha cutoff");
        v.cutoff=std::min(1.f,src.alpha_cutoff);
        if(src.alpha_cutoff>1)result.warnings.push_back("Alpha cutoff above one clamped to one");
        if(!textureSlot(p.base_color_texture,*d,m.baseTexture))return fail("Base texture requires unsupported UV set or transform");
        // Explicit authoring convention: material name starts RG_LM_ and
        // core occlusionTexture carries a baked RGB multiplier on UV1.
        // Ordinary glTF AO remains ignored, never silently treated as RGB light.
        const bool lightmapped=src.name&&std::strncmp(src.name,"RG_LM_",6)==0;
        int rgbSlot=-1;
        if(src.extras.data&&!parseLightmapExtra(src.extras.data,rgbSlot))return fail("Invalid RGB lightmap extra");
        if(rgbSlot>=0&&!lightmapped)return fail("RGB lightmap requires RG_LM_ material");
        if(lightmapped){
            const auto &lm=src.occlusion_texture;
            if(v.surface!=material::SurfaceMode::opaque||m.gltfUnlit)return fail("Lightmap material must be opaque and lit");
            if(rgbSlot>=0&&lm.texture)return fail("Conflicting RGB lightmap and legacy occlusion texture");
            if(rgbSlot<0&&(!lm.texture||lm.texcoord!=1||lm.has_transform||lm.scale!=1.f))
                return fail("RG_LM_ requires RGB lightmap extra or legacy occlusionTexture on TEXCOORD_1");
            const auto slot=rgbSlot>=0?size_t(rgbSlot):size_t(lm.texture-d->textures);
            if(slot>=d->textures_count)return fail("Invalid lightmap texture slot");
            const int image=result.textures[slot].image;
            if(image<0||size_t(image)>=lightmapSlots.size())return fail("Invalid lightmap image");
            if(rgbSlot>=0){
                const auto &source=d->images[size_t(image)];
                if(!source.mime_type||std::strcmp(source.mime_type,"image/png"))return fail("RGB lightmap requires embedded PNG");
                const auto &view=*source.buffer_view;
                const auto *data=static_cast<const uint8_t*>(d->bin)+view.offset;
                if(view.size<33||std::memcmp(data+12,"IHDR",4)||data[24]!=8||(data[25]!=2&&data[25]!=6))
                    return fail("RGB lightmap requires 8-bit RGB/RGBA PNG");
            }
            auto &cached=lightmapSlots[size_t(image)];
            if(cached<0){
                ImportedTexture tex;tex.image=image;tex.sampler.clamp=true;tex.sampler.mipmaps=false;
                cached=int(result.textures.size());result.textures.push_back(tex);
            }
            m.lightmapTexture=cached;
        }
        if(src.has_pbr_specular_glossiness||src.has_transmission||src.has_volume||src.has_clearcoat||src.has_sheen||
            src.has_specular||src.has_ior||src.has_iridescence||src.has_anisotropy||src.has_dispersion||src.has_diffuse_transmission||
            src.normal_texture.texture||(!lightmapped&&src.occlusion_texture.texture)||p.metallic_roughness_texture.texture)
            result.warnings.push_back("Material "+std::to_string(i)+": PBR properties not mapped");
        float strength=src.has_emissive_strength?src.emissive_strength.emissive_strength:1.f;
        if(!std::isfinite(strength)||strength<0)return fail("Invalid emissive strength");
        bool emits=false,clipped=false;
        for(int k=0;k<3;++k){
            if(!unit(src.emissive_factor[k]))return fail("Invalid emissive factor");
            double f=double(src.emissive_factor[k])*strength;
            clipped|=f>1;v.emissionTint[k]=float(std::min(1.0,f));emits|=v.emissionTint[k]>0;
        }
        if(clipped)result.warnings.push_back("Emissive strength clipped to retro color range");
        if(emits&&!m.gltfUnlit&&v.surface==material::SurfaceMode::opaque){
            if(!textureSlot(src.emissive_texture,*d,m.emissiveTexture))return fail("Emissive texture requires unsupported UV set or transform");
            if(m.emissiveTexture<0){
                if(white<0){
                    reluva::image::Image image;image.w=image.h=1;image.rgba={255,255,255,255};
                    ImportedTexture tex;tex.image=int(result.images.size());tex.sampler.mipmaps=false;
                    white=int(result.textures.size());result.images.push_back(std::move(image));result.textures.push_back(tex);
                }
                m.emissiveTexture=white;
            }
        }else if(emits&&!m.gltfUnlit)result.warnings.push_back("Emissive layer omitted on nonopaque material");
        if(!material::valid(v))return fail("Converted material invalid");
        result.materials.push_back(std::move(m));
    }
    out=std::move(result);return true;
}
bool bindMaterial(const MaterialAssets &assets,int index,std::span<const reluva::gfx::TextureId> ids,material::Material &out){
    out={};if(index< -1||(index>=0&&size_t(index)>=assets.materials.size()))return false;
    const auto &m=index<0?assets.fallback:assets.materials[size_t(index)];
    auto v=m.value;
    auto bind=[&](int slot,TextureId &id){
        id=0;if(slot==-1)return true;
        if(slot<0||size_t(slot)>=assets.textures.size()||size_t(slot)>=ids.size()||!ids[size_t(slot)])return false;
        id=ids[size_t(slot)];return true;
    };
    if(!bind(m.baseTexture,v.base)||!bind(m.emissiveTexture,v.emissive)||!bind(m.lightmapTexture,v.lightmap)||!material::valid(v))return false;
    out=std::move(v);return true;
}
bool importStaticAsset(std::span<const uint8_t> bytes,StaticAsset &out,std::string &error,int sceneIndex){
    out={};StaticAsset result;
    if(!importStaticScene(bytes,result.scene,error,sceneIndex)||!importGlbMaterials(bytes,result.surfaces,error))return false;
    for(const auto &mesh:result.scene.geometry.meshes)for(const auto &p:mesh.primitives){
        if(p.material< -1||(p.material>=0&&size_t(p.material)>=result.surfaces.materials.size())){error="Invalid primitive material index";return false;}
        if(p.material>=0&&result.surfaces.materials[size_t(p.material)].lightmapTexture>=0){
            if(!p.hasUv2){error="Lightmapped primitive missing TEXCOORD_1";return false;}
            for(const auto &v:p.vertices)for(float uv:v.uv2)if(uv<0||uv>1){error="Lightmap UV outside unit atlas";return false;}
        }
    }
    out=std::move(result);return true;
}
}
