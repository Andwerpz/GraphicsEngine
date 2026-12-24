#include <engine/asset/Model.h>
#include <engine/util/error.h>
#include "ModelBuilder.h"

#include <cgltf.h>
#include <glm/glm.hpp>

#include <cstdlib>
#include <cstring>
#include <iostream>

namespace engine::asset {

namespace {

// RAII wrapper for cgltf_data
struct GltfFile {
    cgltf_data* data = nullptr;
    GltfFile() = default;
    ~GltfFile() {
        if(data) cgltf_free(data);
    }
};

static void* alloc_cb(void*, cgltf_size size) {
    return std::malloc(size);
}
static void free_cb(void*, void* data) {
    std::free(data);
}
static cgltf_result read_cb(
    const cgltf_memory_options* mem,
    const cgltf_file_options*,
    const char* path,
    cgltf_size* size,
    void** data
) {
    try {
        std::vector<std::byte> bytes = engine::asset::Asset::load(path);
        void* buf = mem->alloc_func(mem->user_data, bytes.size());
        if (!buf) return cgltf_result_out_of_memory;
        if(bytes.size() > 0) std::memcpy(buf, bytes.data(), bytes.size());
        *size = bytes.size();
        *data = buf;
        return cgltf_result_success;
    }
    catch (...) {
        return cgltf_result_file_not_found;
    }
}
static void release_cb(
    const cgltf_memory_options* mem,
    const cgltf_file_options*,
    void* data
) {
    mem->free_func(mem->user_data, data);
}

cgltf_options make_options() {
    cgltf_options o{};
    o.file.read = read_cb;
    o.file.release = release_cb;
    o.memory.alloc_func = alloc_cb;
    o.memory.free_func = free_cb;
    return o;
}

void read_mesh(
    const cgltf_mesh& c_mesh,
    ModelBuilder& builder
) {
    ModelBuilder::MeshInput mesh;
    if(c_mesh.name != nullptr) mesh.name = c_mesh.name;
    
    uint32_t nr_faces = c_mesh.primitives_count;
    for(uint32_t i = 0; i < nr_faces; i++) {

    }

    // indices

}

}   // namespace

Model load_gltf(
    std::string_view addr,
    ModelLoadOptions options
) {
    // load file
    GltfFile file;
    cgltf_options c_options = make_options();
    if(cgltf_parse_file(&c_options, addr.data(), &file.data) != cgltf_result_success) {
        engine::util::throw_error("cgltf failed to parse file : " + std::string(addr));
    }
    if(cgltf_load_buffers(&c_options, file.data, addr.data()) != cgltf_result_success) {
        engine::util::throw_error("cgltf failed to load buffers : " + std::string(addr));
    }

    const cgltf_data& c_data = *file.data;
    ModelBuilder builder(options);

    for(int i = 0; i < c_data.meshes_count; i++) {
        const cgltf_mesh& c_mesh = c_data.meshes[i];
        read_mesh(c_mesh, builder);
    }

    engine::util::throw_error("GLTF Loader WIP");
    assert(false); 

    return std::move(builder).create_model();
}

}
