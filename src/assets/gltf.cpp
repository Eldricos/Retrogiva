// SPDX-License-Identifier: GPL-3.0-or-later
#include "assets/gltf.h"
#include "cgltf.h"
#include <cstring>
#include <memory>

namespace retrogiva::assets {
namespace {
constexpr size_t maxInput=64u*1024u*1024u;
const char* resultName(cgltf_result r){
    switch(r){
    case cgltf_result_data_too_short:return "truncated input";
    case cgltf_result_unknown_format:return "unknown format";
    case cgltf_result_invalid_json:return "invalid JSON";
    case cgltf_result_invalid_gltf:return "invalid glTF";
    case cgltf_result_out_of_memory:return "out of memory";
    case cgltf_result_legacy_gltf:return "legacy glTF";
    default:return "parser error";
    }
}
}
bool inspectGltf(std::span<const uint8_t> bytes,GltfInfo &out,std::string &error){
    out={};error.clear();
    if(bytes.size()<12||bytes.size()>maxInput){error="glTF input size outside probe limits";return false;}
    if(std::memcmp(bytes.data(),"glTF",4)==0){
        uint32_t size=uint32_t(bytes[8])|(uint32_t(bytes[9])<<8)|(uint32_t(bytes[10])<<16)|(uint32_t(bytes[11])<<24);
        if(size!=bytes.size()){error="GLB declared length mismatch";return false;}
    }
    cgltf_options options{};
    cgltf_data* raw=nullptr;
    auto result=cgltf_parse(&options,bytes.data(),bytes.size(),&raw);
    if(result!=cgltf_result_success){error=resultName(result);return false;}
    std::unique_ptr<cgltf_data,decltype(&cgltf_free)> data(raw,cgltf_free);
    if(!data->asset.version||std::strcmp(data->asset.version,"2.0")!=0){
        error="Only glTF 2.0 supported";return false;
    }
    if(data->asset.min_version&&std::strcmp(data->asset.min_version,"2.0")!=0){
        error="Unsupported glTF minimum version";return false;
    }
    // No cgltf_load_buffers or cgltf_validate here: inspection never reads
    // external resources or interprets binary accessors.
    out.format=data->file_type==cgltf_file_type_glb?GltfFormat::binary:GltfFormat::json;
    out.scenes=data->scenes_count;out.nodes=data->nodes_count;out.meshes=data->meshes_count;
    out.materials=data->materials_count;out.accessors=data->accessors_count;out.buffers=data->buffers_count;
    out.images=data->images_count;out.animations=data->animations_count;out.skins=data->skins_count;
    return true;
}
}
