#pragma once
#include <engine/asset/Model.h>

namespace engine::asset {

// utility class to more easily build models
class ModelBuilder {
public:
    ModelBuilder(ModelLoadOptions);

    struct MeshInput {
        std::string name;
        uint32_t material_index;
        Model::MeshData mesh_data;
    };
    void add_mesh(MeshInput&& input);

    void add_bone(Model::Bone&& bone);

    void add_material(Model::Material&& material);

    // the first node to be added will always be the root node
    // every other node must refer to a node that already exists as their parent
    void add_node(Model::Node&& node);

    // creates a model with whatever data stored inside
    // can only be used once
    Model create_model() &&;

    ModelLoadOptions options;
    Model::MeshData mesh_data;
    std::vector<Model::Mesh> meshes;
    std::vector<Model::Bone> bones;
    std::vector<Model::Material> materials;
    std::vector<Model::Node> nodes;
};

}