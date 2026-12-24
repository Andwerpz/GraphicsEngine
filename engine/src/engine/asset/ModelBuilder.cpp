#include "ModelBuilder.h"
#include <engine/util/error.h>

namespace engine::asset {

ModelBuilder::ModelBuilder(ModelLoadOptions options) :
    options(options)
{
    // do nothing
}

void ModelBuilder::add_mesh(MeshInput&& input) {
    // there should be at least one vertex in the input mesh
    uint32_t nr_vertices = input.mesh_data.positions.size();
    if(nr_vertices == 0) {
        engine::util::throw_error("number of vertices should be non-zero");
    }

    // bone indices and weights should be populated together
    const bool has_bones = !input.mesh_data.bones.empty();
    const bool has_weights = !input.mesh_data.bone_weights.empty();
    if (has_bones != has_weights) {
        engine::util::throw_error(
            std::string("mesh has bone ") + (has_bones ? "indices but no weights" : "weights but no indices")
        );
    }

    auto iter_channels = [](
        Model::MeshData& old,
        Model::MeshData& input,
        auto&& f
    ) {
        f("positions",    old.positions,    input.positions);
        f("normals",      old.normals,      input.normals);
        f("tangents",     old.tangents,     input.tangents);
        for(size_t i = 0; i < Model::MeshData::MAX_UV_CHANNELS; ++i) {
            f("uvs[" + std::to_string(i) + "]", old.uvs[i], input.uvs[i]);
        }
        f("bones",        old.bones,        input.bones);
        f("bone_weights", old.bone_weights, input.bone_weights);
    };

    // all vertex channels should be empty or hold nr_vertices elements
    iter_channels(mesh_data, input.mesh_data, [&](const std::string& name, const auto& old, const auto& input) {
        if(input.size() != 0 && input.size() != nr_vertices) {
            engine::util::throw_error(
                "channel \"" + name + "\" has incorrect number of elements, expected : " + 
                std::to_string(nr_vertices) + " got : " + std::to_string(input.size())
            );
        }
    });

    // the number of indices should be non-zero and divisible by 3
    uint32_t nr_indices = input.mesh_data.indices.size();
    if(nr_indices == 0) {
        engine::util::throw_error("number of indices should be non-zero");
    }
    if(nr_indices % 3 != 0) {
        engine::util::throw_error("number of indices should be divisible by 3");
    }
    uint32_t nr_tris = nr_indices / 3;

    // all indices should be in range
    for(uint32_t ind : input.mesh_data.indices) {
        if(ind >= nr_vertices) {
            engine::util::throw_error("index out of range : " + std::to_string(ind));
        }
    }

    // create new mesh
    uint32_t first_vertex = mesh_data.positions.size();
    uint32_t first_tri = mesh_data.indices.size() / 3;
    meshes.emplace_back(Model::Mesh {
        .name = input.name,
        .first_vertex = first_vertex,
        .nr_vertices = nr_vertices,
        .first_tri = first_tri,
        .nr_tris = nr_tris,
        .material_index = input.material_index
    });

    // TODO generate tangents / normals

    // add to existing mesh data
    // for channels that don't appear in input but have appeared, zero-fill them 
    //   (or whatever equivalent neutral value)
    iter_channels(mesh_data, input.mesh_data, [&](const std::string& name, auto& dst, auto& src) {
        using T = typename std::decay_t<decltype(dst)>::value_type;
        T filler = T(name == "bones" ? -1 : 0);

        // nobody uses this channel
        if(dst.empty() && src.empty()) return;

        // channel appears for the first time, earlier meshes get filler
        if(dst.empty()) dst.resize(first_vertex, filler);

        if(src.empty()) {
            // this mesh lacks a channel that others have
            dst.resize(first_vertex + nr_vertices, filler);
        }
        else {
            dst.insert(dst.end(), src.begin(), src.end());
        }
    });
    mesh_data.indices.reserve(mesh_data.indices.size() + nr_indices);
    for(uint32_t ind : input.mesh_data.indices) {
        mesh_data.indices.push_back(first_vertex + ind);
    }
}

void ModelBuilder::add_bone(Model::Bone&& bone) {
    bones.emplace_back(std::move(bone));
}

void ModelBuilder::add_material(Model::Material&& material) {
    materials.emplace_back(std::move(material));
}

void ModelBuilder::add_node(Model::Node&& node) {
    if(nodes.size() == 0) {
        // if this is the first node, it should have parent -1 to indicate it is the root
        if(node.parent != -1) {
            engine::util::throw_error("node 0 should be the root");
        }
    }
    else {
        // otherwise, it should specify a parent node out of the nodes that already exist
        if(node.parent == -1) {
            engine::util::throw_error("non-root node should have a parent");
        }
        if(node.parent >= nodes.size()) {
            engine::util::throw_error("node should specify a parent node that already exists");
        }
    }

    nodes.emplace_back(std::move(node));
}

Model ModelBuilder::create_model() && {
    // check mesh data
    {
        uint32_t nr_vertices = mesh_data.positions.size();

        // check bone channels
        if(mesh_data.bones.size() != 0) {
            // make sure vertices refer to existing bones
            // make sure bone weights are in range [0, 1]
            // make sure bone weights of non-existing bone indexes are 0
            // make sure bone weight sum of existing bones sums close to 1
            for(uint32_t i = 0; i < nr_vertices; i++) {
                glm::ivec4 bone_vec = mesh_data.bones[i];
                glm::vec4 weight_vec = mesh_data.bone_weights[i];

                // if vertex has no bones, falls back to rendering based off of node
                if(bone_vec == glm::ivec4(-1)) {
                    continue;
                }

                float weight_sum = 0;
                for(int i = 0; i < 4; i++) {
                    int bone = bone_vec[i];
                    float weight = weight_vec[i];
                    if(weight < 0 || weight > 1) {
                        engine::util::throw_error("bone weight should be in range [0, 1]");
                    }
                    if(bone == -1) {
                        if(weight != 0.0f) {
                            engine::util::throw_error("bone weight of unpopulated bone index should be 0");
                        }
                        continue;
                    }
                    if(bone >= bones.size()) {
                        engine::util::throw_error("mesh vertex refers to bone index out of range");
                    }
                    weight_sum += weight;
                }
                if(std::abs(1.0f - weight_sum) > 0.001) {
                    engine::util::throw_error("bone weights do not sum to 1");
                }
            }
        }
    }

    // check meshes
    for(const Model::Mesh& mesh : meshes) {
        // make sure meshes refer to existing materials
        if(mesh.material_index >= materials.size()) {
            engine::util::throw_error("mesh refers to material out of range");
        }
    }
    
    // check bones
    for(const Model::Bone& bone : bones) {
        // make sure bones refer to existing nodes
        if(bone.node >= nodes.size()) {
            engine::util::throw_error("bone refers to node out of range");
        }
    }

    // check nodes
    {
        // there should be at least one node
        if(nodes.size() == 0) {
            engine::util::throw_error("there should be at least one node");
        }

        // make sure nodes refer to existing meshes
        for(const Model::Node& node : nodes) {
            for(uint32_t mesh : node.meshes) {
                if(mesh >= meshes.size()) {
                    engine::util::throw_error("node refers mesh out of range");
                }
            }
        }
    }

    return Model(
        std::move(mesh_data),
        std::move(meshes),
        std::move(bones),
        std::move(materials),
        std::move(nodes)
    );
}

}