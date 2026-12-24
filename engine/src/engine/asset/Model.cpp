#include <engine/asset/Model.h>
#include "Model_assimp.h"
#include "Model_gltf.h"

namespace engine::asset {

Model Model::load(
    std::string_view addr,
    ModelLoadOptions options
) {
    // returns the extension with the preceding '.'
    auto get_ext = [](std::string_view addr) -> std::string_view {
        return addr.substr(addr.rfind('.'));
    };
    std::string_view ext = get_ext(addr);

    auto to_lower = [](char c) {
        if(c >= 'A' && c <= 'Z') c += 'a' - 'A';
        return c;
    };
    auto is_ext = [&ext, &to_lower](std::string_view a) {
        if(ext.size() != a.size()) return false;
        for(int i = 0; i < a.size(); i++) {
            if(to_lower(ext[i]) != to_lower(a[i])) return false;
        }
        return true;
    };

    if(is_ext(".gltf") || is_ext(".glb")) {
        return load_gltf(addr, options);
    }
    return load_assimp(addr, options);
}

Model::Model(
    MeshData&& mesh_data,
    std::vector<Mesh>&& meshes,
    std::vector<Bone>&& bones,
    std::vector<Material>&& materials,
    std::vector<Node>&& nodes
) : mesh_data(std::move(mesh_data)),
    meshes(std::move(meshes)),
    bones(std::move(bones)),
    materials(std::move(materials)),
    nodes(std::move(nodes))
{
    // do nothing
}

}