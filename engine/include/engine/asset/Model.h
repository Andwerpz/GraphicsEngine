#pragma once
#include <engine/asset/Asset.h>
#include <engine/asset/Image.h>
#include <glm/glm.hpp>
#include <vector>
#include <cstdint>
#include <optional>
#include <memory>

namespace engine::asset {

class ModelBuilder;

enum class ModelLoadOptions : uint64_t {
    None                    = 0,
    GenerateNormals         = 1 << 0,   // generate vertex normals if not present
    GenerateTangents        = 1 << 1,   // generate vertex tangents if not present
    BakeNodeTransforms      = 1 << 2,   // bakes all node transforms into a single mesh per material
                                        // the node graph should consist of a single node with the identity transform
                                        // all data related to the graph, like bone and animation data, will be discarded
};

class Model : public Asset {
    // used to make assimp compatible with asset namespaces
    class AssetIOStream;
    class AssetIOSystem;

    friend class ModelBuilder;
    
public:
    // container for all geometry data
    // it's assumed that the underlying primitive is just triangles
    struct MeshData {
        static constexpr size_t MAX_UV_CHANNELS = 8;

        // each index represents one vertex
        // the size of positions indicates the number of vertices
        // if empty, indicates that the channel is not there
        // if non-empty, should hold exactly the same number of elements as positions
        std::vector<glm::vec3> positions;
        std::vector<glm::vec3> normals;
        std::array<std::vector<glm::vec2>, MAX_UV_CHANNELS> uvs;    // one for each UV channel
        std::vector<glm::vec4> tangents;                            // handedness in w
        std::vector<glm::ivec4> bones;                              // index into model bones, -1 indicates no bone
        std::vector<glm::vec4> bone_weights;                        // corresponding weight of bones on vertex

        // indices into the above vertex buffers
        std::vector<uint32_t> indices;
    };

    struct Mesh {
        std::string name;

        // specifies range into vertex arrays
        uint32_t first_vertex;
        uint32_t nr_vertices;

        // specifies range into index array
        uint32_t first_tri;
        uint32_t nr_tris;

        // index into model materials
        uint32_t material_index;
    };

    struct Bone {
        std::string name;

        // transform to place vertex into space of node this bone references
        // the position a bone wants to place a vertex is
        //   node_transform * bone_transform * vertex_pos
        glm::mat4 transform;

        // what node each bone references
        uint32_t node;
    };

    struct Material {
        std::string name;

        // flat tint on top of associated textures
        glm::vec4 albedo = glm::vec4(1);
        float metallic = 1.0f;
        float roughness = 1.0f;
        glm::vec3 emissive = glm::vec3(0);

        // image textures
        std::optional<Image> albedo_img;
        std::optional<Image> metallic_roughness_img;
        std::optional<Image> emissive_img;
        std::optional<Image> normal_img;
    };

    struct Node {
        std::string name;

        // parent node of this node. -1 indicates a root node
        int32_t parent;

        // transform relative to parent node
        glm::mat4 transform;

        // list of meshes belonging to this node
        std::vector<uint32_t> meshes;

        // list of children belonging to this node
        std::vector<uint32_t> children;
    };

    static Model load(
        std::string_view addr, 
        ModelLoadOptions options = ModelLoadOptions::None
    );

    const MeshData& get_mesh_data() const {
        return mesh_data;
    }
    const std::vector<Mesh>& get_meshes() const {
        return meshes;
    }
    const std::vector<Bone>& get_bones() const {
        return bones;
    }
    const std::vector<Material>& get_materials() const {
        return materials;
    }
    const std::vector<Node>& get_nodes() const {
        return nodes;
    }

    const Mesh& get_mesh(uint32_t idx) const {
        if(idx >= meshes.size()) {
            engine::util::throw_error("mesh index out of range");
        }
        return meshes[idx];
    }
    const Bone& get_bone(uint32_t idx) const {
        if(idx >= bones.size()) {
            engine::util::throw_error("bone index out of range");
        }
        return bones[idx];
    }
    const Material& get_material(uint32_t idx) const {
        if(idx >= materials.size()) {
            engine::util::throw_error("material index out of range");
        }
        return materials[idx];
    }
    const Node& get_node(uint32_t idx) const {
        if(idx >= nodes.size()) {
            engine::util::throw_error("node index out of range");
        }
        return nodes[idx];
    }
    const Node& get_root_node() const {
        return get_node(0);
    }

private:
    Model(
        MeshData&& mesh_data,
        std::vector<Mesh>&& meshes,
        std::vector<Bone>&& bones,
        std::vector<Material>&& materials,
        std::vector<Node>&& nodes
    );

    MeshData mesh_data; 
    std::vector<Mesh> meshes;
    std::vector<Bone> bones;
    std::vector<Material> materials;

    // nodes should be a pre-order traversal of the tree
    // specifically, node 0 should be the root
    std::vector<Node> nodes;
};

}