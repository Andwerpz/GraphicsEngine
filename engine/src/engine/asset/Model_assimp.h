#include <engine/asset/Model.h>
#include <engine/util/error.h>
#include "ModelBuilder.h"

#include <assimp/Importer.hpp>
#include <assimp/scene.h>
#include <assimp/postprocess.h>
#include <assimp/IOSystem.hpp>
#include <assimp/IOStream.hpp>

#include <functional>
#include <iostream>
#include <map>
#include <set>
#include <span>
#include <utility>
#include <cmath>
#include <algorithm>
#include <queue>

#include <glm/glm.hpp>
#include <glm/gtc/matrix_inverse.hpp>

namespace engine::asset {

class AssetIOStream : public Assimp::IOStream {
public:
    AssetIOStream(std::vector<std::byte>&& bytes) :
        bytes_(std::move(bytes))
    {
        // do nothing
    }
    size_t Read(void* dst, size_t size, size_t count) override {
        size_t n = std::min(count, (bytes_.size() - pos_) / size);
        std::memcpy(dst, bytes_.data() + pos_, n * size);
        pos_ += n * size;
        return n;
    }
    size_t Write(const void*, size_t, size_t) override {
        return 0;   // read only
    }
    aiReturn Seek(size_t offset, aiOrigin origin) override {
        size_t base = origin == aiOrigin_SET ? 0 : origin == aiOrigin_CUR ? pos_ : bytes_.size();
        // bounds check, then:
        pos_ = base + offset;
        return aiReturn_SUCCESS;
    }
    size_t Tell() const override {
        return pos_;
    }
    size_t FileSize() const override {
        return bytes_.size();
    }
    void Flush() override {
        // do nothing
    }
private:
    std::vector<std::byte> bytes_;
    size_t pos_ = 0;
};

class AssetIOSystem : public Assimp::IOSystem {
public:
    bool Exists(const char* path) const override {
        return Asset::exists(path);
    }
    char getOsSeparator() const override {
        return '/';
    }
    Assimp::IOStream* Open(const char* path, const char* mode) override {
        auto bytes = Asset::load(path);
        return new AssetIOStream(std::move(bytes));
    }
    void Close(Assimp::IOStream* s) override {
        delete s;
    }
};

namespace {

glm::vec3 to_vec3(const aiVector3D& v) {
    return {v.x, v.y, v.z};
}

glm::vec2 to_vec2(const aiVector2D& v) {
    return {v.x, v.y};
}

// assimp matrices are row-major, glm expects column major
glm::mat4 to_mat4(const aiMatrix4x4& m) {
    return glm::mat4(
        m.a1, m.b1, m.c1, m.d1,
        m.a2, m.b2, m.c2, m.d2,
        m.a3, m.b3, m.c3, m.d3,
        m.a4, m.b4, m.c4, m.d4
    );
}

void read_mesh(
    const aiMesh* ai_mesh,
    ModelBuilder& builder,
    std::map<const aiNode*, uint32_t>& node_map
) {
    if(!(ai_mesh->mPrimitiveTypes & aiPrimitiveType_TRIANGLE)) {
        engine::util::throw_error("currently only support mesh triangle primitives");
    }

    Model::MeshData mesh_data;
    const uint32_t nr_vertices = ai_mesh->mNumVertices;
    const uint32_t nr_faces = ai_mesh->mNumFaces;

    // vertices
    {
        // positions
        if(!ai_mesh->HasPositions()) {
            engine::util::throw_error("vertices should always have position data");
        }
        for(size_t i = 0; i < nr_vertices; i++) {
            mesh_data.positions.push_back(to_vec3(ai_mesh->mVertices[i]));
        }

        // normals
        if(ai_mesh->HasNormals()) {
            for(size_t i = 0; i < nr_vertices; i++) {
                mesh_data.normals.push_back(to_vec3(ai_mesh->mNormals[i]));
            }
        }

        // uvs
        const size_t nr_uv_channels = ai_mesh->GetNumUVChannels();
        if(nr_uv_channels > Model::MeshData::MAX_UV_CHANNELS) {
            engine::util::throw_error("Only support up to " + std::to_string(Model::MeshData::MAX_UV_CHANNELS) + " UV channels");
        }
        // currently only support meshes with 2 UV components
        for(size_t ch = 0; ch < nr_uv_channels; ch++) {
            const size_t nr_uv_components = ai_mesh->mNumUVComponents[ch];
            if(nr_uv_components != 2) {
                engine::util::throw_error("Only support exactly 2 UV components");
            }
        }
        for(size_t ch = 0; ch < nr_uv_channels; ch++) {
            for(size_t i = 0; i < nr_vertices; i++) {
                glm::vec2 uv = to_vec3(ai_mesh->mTextureCoords[ch][i]);
                mesh_data.uvs[ch].push_back(uv);
            }
        }

        // tangents
        if(ai_mesh->HasNormals() && ai_mesh->HasTangentsAndBitangents()) {
            for(size_t i = 0; i < nr_vertices; i++) {
                glm::vec3 N = to_vec3(ai_mesh->mNormals[i]);
                glm::vec3 T = to_vec3(ai_mesh->mTangents[i]);
                glm::vec3 B = to_vec3(ai_mesh->mBitangents[i]);
                float w = glm::dot(glm::cross(N, T), B) < 0.0f ? -1.0f : 1.0f;
                mesh_data.tangents.push_back(glm::vec4(T, w));
            }
        }

        // bones
        if(ai_mesh->HasBones()) {
            std::cout << "HAS BONES : " << ai_mesh->mName.C_Str() << std::endl;

            // for each vertex, determine the contribution each bone has
            std::vector<std::vector<std::pair<float, uint32_t>>> weights(nr_vertices);     // {weight, bone ind}
            for(size_t i = 0; i < ai_mesh->mNumBones; i++) {
                const aiBone* ai_bone = ai_mesh->mBones[i];
                const aiNode* ai_node = ai_bone->mNode;
                if(!node_map.contains(ai_node)) {
                    engine::util::throw_error("bone : \"" + std::string(ai_bone->mName.C_Str()) + "\" refers to unknown node");
                }

                // store bone
                uint32_t bone_ind = builder.bones.size();
                Model::Bone bone = {
                    .name = ai_bone->mName.C_Str(),
                    .transform = to_mat4(ai_bone->mOffsetMatrix),
                    .node = node_map.at(ai_node)
                };
                builder.add_bone(std::move(bone));

                // calculate influence on vertices
                for(size_t j = 0; j < ai_bone->mNumWeights; j++) {
                    const aiVertexWeight& ai_weight = ai_bone->mWeights[j];
                    assert(ai_weight.mVertexId < nr_vertices);
                    weights[ai_weight.mVertexId].push_back({ai_weight.mWeight, bone_ind});
                }
            }

            // populate per-vertex bone information
            for(size_t i = 0; i < nr_vertices; i++) {
                // sort weight in descending order
                std::sort(weights[i].begin(), weights[i].end());
                std::reverse(weights[i].begin(), weights[i].end());
                const int nr_bones = std::min(4, (int) weights[i].size());

                // normalize to at most the first 4 bones
                float sum = 0.0f;
                for(int j = 0; j < nr_bones; j++) sum += weights[i][j].first;
                if(sum <= 0.05) engine::util::throw_error("weight sum too small");
                for(int j = 0; j < nr_bones; j++) weights[i][j].first /= sum;

                // populate info
                glm::ivec4 bones = glm::ivec4(-1);
                glm::vec4 bone_weights = glm::vec4(0);
                for(int j = 0; j < nr_bones; j++) {
                    bones[j] = weights[i][j].second;
                    bone_weights[j] = weights[i][j].first;
                }
                mesh_data.bones.push_back(bones);
                mesh_data.bone_weights.push_back(bone_weights);
            }
        }
    }
    if(mesh_data.positions.size() > std::numeric_limits<uint32_t>::max()) {
        engine::util::throw_error("too many vertices, number of vertices must fit within a 32 bit unsigned integer");
    }

    // indices
    // aiProcess_Triangulate should guarantee that every face has 3 vertices
    for(size_t i = 0; i < ai_mesh->mNumFaces; i++) {
        const aiFace& ai_face = ai_mesh->mFaces[i];
        if(ai_face.mNumIndices != 3) {
            engine::util::throw_error("faces should all have 3 vertices");
        }
        for(size_t j = 0; j < 3; j++) {
            mesh_data.indices.push_back(ai_face.mIndices[j]);
        }
    }
    if(mesh_data.indices.size() > std::numeric_limits<uint32_t>::max()) {
        engine::util::throw_error("too many indices, number of indices must fit within a 32 bit unsigned integer");
    }

    builder.add_mesh(ModelBuilder::MeshInput {
        .name = ai_mesh->mName.C_Str(),
        .material_index = ai_mesh->mMaterialIndex,
        .mesh_data = std::move(mesh_data)
    });
}

void read_material(
    const aiMaterial* ai_material,
    ModelBuilder& builder,
    const aiScene* ai_scene
) {
    Model::Material material;
    material.name = ai_material->GetName().C_Str();

    // base material
    if(aiColor4D c; ai_material->Get(AI_MATKEY_BASE_COLOR, c) == AI_SUCCESS) {
        material.albedo = {c.r, c.g, c.b, c.a};
    }
    ai_material->Get(AI_MATKEY_METALLIC_FACTOR, material.metallic);
    ai_material->Get(AI_MATKEY_ROUGHNESS_FACTOR, material.roughness);
    if(aiColor3D c; ai_material->Get(AI_MATKEY_COLOR_EMISSIVE, c) == AI_SUCCESS) {
        material.emissive = {c.r, c.g, c.b};
    }

    // textures
    auto read_texture = [&ai_scene, &ai_material](aiTextureType type) -> std::optional<Image> {
        aiString path;
        if(ai_material->GetTexture(type, 0, &path) != AI_SUCCESS) {
            return std::nullopt;
        }

        Image image = [&]() {
            if(const aiTexture* emb = ai_scene->GetEmbeddedTexture(path.C_Str())) {
                std::string_view name = emb->mFilename.length > 0 ? emb->mFilename.C_Str() : path.C_Str();

                // see if the image file still needs to be decoded
                if(emb->mHeight == 0) {
                    const auto* bytes = reinterpret_cast<const std::byte*>(emb->pcData);
                    return Image::load_memory(name, std::span<const std::byte>(bytes, emb->mWidth));
                }

                // image file stored as raw pixel bytes
                uint32_t width = emb->mWidth;
                uint32_t height = emb->mHeight;
                std::vector<std::byte> rgba((size_t) width * (size_t) height * 4);
                for(size_t i = 0; i < (size_t) width * (size_t) height; i++) {
                    const aiTexel& texel = emb->pcData[i];
                    rgba[i * 4 + 0] = std::byte(texel.r);
                    rgba[i * 4 + 1] = std::byte(texel.g);
                    rgba[i * 4 + 2] = std::byte(texel.b);
                    rgba[i * 4 + 3] = std::byte(texel.a);
                }
                return Image::load_rgba8(name, width, height, std::move(rgba));
            }
            engine::util::throw_error("currently only support embedded textures");
        }();
        return image;
    };
    if(auto img = read_texture(aiTextureType_BASE_COLOR)) {
        material.albedo_img.emplace(std::move(*img));
    }
    else if(auto img = read_texture(aiTextureType_DIFFUSE)) {
        material.albedo_img.emplace(std::move(*img));
    }
    if(auto img = read_texture(aiTextureType_GLTF_METALLIC_ROUGHNESS)) {
        material.metallic_roughness_img.emplace(std::move(*img));
    }
    if(auto img = read_texture(aiTextureType_NORMALS)) {
        material.normal_img.emplace(std::move(*img));
    }
    if(auto img = read_texture(aiTextureType_EMISSIVE)) {
        material.emissive_img.emplace(std::move(*img));
    }

    builder.add_material(std::move(material));
};

} // namespace

// TODO have an option to bake node graph transforms into mesh data
//   it should turn the model into one big mesh and a single node
inline Model load_assimp(
    std::string_view addr,
    ModelLoadOptions options
) {
    constexpr bool debug = true;

    Assimp::Importer ai_importer;
    ai_importer.SetIOHandler(new AssetIOSystem());
    auto ai_import_flags = 
        aiProcess_Triangulate |
        aiProcess_JoinIdenticalVertices |
        aiProcess_GenSmoothNormals |
        aiProcess_CalcTangentSpace |
        aiProcess_SortByPType |
        aiProcess_FlipUVs |                 // should make it so that top left is the origin
        aiProcess_EmbedTextures |           // replaces all externally referenced textures with an embedded one
        aiProcess_PopulateArmatureData |    // associates bones to nodes
                                            // Note that if a bone refers to a node name in which there are multiple nodes,
                                            //   then assimp will simply guess as to which one it's referring to.
                                            // This is a limitation of assimp, and for formats that actually store this information
                                            //   (like glTF), assimp is actually throwing away information.
                                            // The solution to this is to just create a dedicated loader for these formats. 
        aiProcess_ImproveCacheLocality;
    const aiScene* ai_scene = ai_importer.ReadFile(std::string(addr), ai_import_flags);

    if(!ai_scene || (ai_scene->mFlags & AI_SCENE_FLAGS_INCOMPLETE) || !ai_scene->mRootNode) {
        engine::util::throw_error(ai_importer.GetErrorString());
    }

    ModelBuilder builder(options);

    std::map<const aiNode*, uint32_t> node_map;     // mapping from aiNode* to node index
    {   
        // do BFS on node tree
        uint32_t idptr = 0;
        std::queue<std::tuple<const aiNode*, uint32_t>> q;  // {aiNode*, node index}
        q.push({ai_scene->mRootNode, idptr ++});
        while(q.size() != 0) {
            const aiNode* ai_node = std::get<0>(q.front());
            uint32_t node_ind = std::get<1>(q.front());
            q.pop();
            node_map.emplace(ai_node, node_ind);
            Model::Node node;
            node.name = ai_node->mName.C_Str();
            node.parent = node_ind == 0 ? -1 : node_map.at(ai_node->mParent);
            node.transform = to_mat4(ai_node->mTransformation);
            for(int i = 0; i < ai_node->mNumMeshes; i++) {
                node.meshes.push_back(ai_node->mMeshes[i]);
            }
            for(int i = 0; i < ai_node->mNumChildren; i++) {
                node.children.push_back(idptr);
                q.push({ai_node->mChildren[i], idptr ++});
            }
            builder.add_node(std::move(node));
        }
    }

    for(int i = 0; i < ai_scene->mNumMeshes; i++) {
        const aiMesh* ai_mesh = ai_scene->mMeshes[i];
        read_mesh(ai_mesh, builder, node_map);
    }
    for(int i = 0; i < ai_scene->mNumMaterials; i++) {
        const aiMaterial* ai_material = ai_scene->mMaterials[i];
        read_material(ai_material, builder, ai_scene);
    }

    if(debug) {
        std::cout << "START LOAD MODEL : " << addr << std::endl;
        std::cout << "SCENE : " << ai_scene->mName.C_Str() << std::endl;
        std::cout << "NR MESHES : " << ai_scene->mNumMeshes << std::endl;
        std::cout << "    TOTAL VERTICES : " << builder.mesh_data.positions.size() << std::endl;
        std::cout << "    TOTAL INDICES : " << builder.mesh_data.indices.size() << std::endl;
        std::cout << "NR LIGHTS : " << ai_scene->mNumLights << std::endl;
        std::cout << "NR MATERIALS : " << ai_scene->mNumMaterials << std::endl;
        std::cout << "NR CAMERAS : " << ai_scene->mNumCameras << std::endl;
        std::cout << "NR SKELETONS : " << ai_scene->mNumSkeletons << std::endl;
        std::cout << "NR ANIMATIONS : " << ai_scene->mNumAnimations << std::endl;
        std::cout << "NR NODES : " << builder.nodes.size() << std::endl;
    }
    return std::move(builder).create_model();
}

}
