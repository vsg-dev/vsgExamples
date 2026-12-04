#pragma once

#include <vsg/all.h>

#include <algorithm>
#include <cmath>
#include <cstdint>
#include <map>
#include <sstream>
#include <string>
#include <vector>

// Generated models, each of them shows one problem. The skeletons are trees of three joints one above the other, the second joint of every tree bends.

struct TestColumn
{
    int tree = 0;         // tree of joints that moves the column
    float x = 0.0f;       // position of the column
    int firstSegment = 0; // the segments of the column are each moved by one joint of the tree
    int lastSegment = 2;
};

struct TestMesh
{
    std::vector<TestColumn> columns;
    std::vector<int> joints; // joints of the skin, no skin if empty
};

struct TestModel
{
    std::vector<float> trees; // positions of the roots of the trees of joints
    std::vector<TestMesh> meshes;
};

struct TestCase
{
    const char* reader;
    const char* description;
    TestModel problem;
    std::vector<TestModel> solution; // the same meshes in files of their own, that don't have the problem
};

inline std::map<std::string, TestCase> createTestCases()
{
    std::map<std::string, TestCase> cases;

    TestMesh a{{{0, -0.5f}}, {0, 1, 2}};
    TestMesh b{{{0, 0.5f}}, {2, 1, 0}};
    cases["different-bones"] = {"assimp", "two meshes with their joints in a different order", {{0.0f}, {a, b}}, {{{0.0f}, {a}}, {{0.0f}, {b}}}};

    cases["several-roots"] = {"assimp", "one skin with two trees of joints", {{-0.6f, 0.6f}, {{{{0, -0.6f}, {1, 0.6f}}, {0, 1, 2, 3, 4, 5}}}}, {{{-0.6f}, {{{{0, -0.6f}}, {0, 1, 2}}}}, {{0.6f}, {{{{0, 0.6f}}, {0, 1, 2}}}}}};

    TestMesh skinned{{{0, -0.5f}}, {0, 1, 2}};
    TestMesh rigid{{{0, 0.5f}}, {}};
    cases["rigid-mesh"] = {"assimp", "a mesh without joints in a model that has joints, with the same material", {{-0.5f}, {skinned, rigid}}, {{{-0.5f}, {skinned}}, {{}, {rigid}}}};

    TestMesh whole{{{0, -0.5f}}, {0, 1, 2}};
    TestMesh top{{{0, 0.5f, 2, 2}}, {0, 2}};
    cases["shared-joints"] = {"gltf", "two skins that share joints but number them differently", {{0.0f}, {whole, top}}, {{{0.0f}, {whole}}, {{0.0f}, {top}}}};

    return cases;
}

// returns the model as a binary glTF file
inline std::string createGLB(const TestModel& model)
{
    const int numJoints = 3;
    const float segmentHeight = 0.8f;
    const float halfWidth = 0.25f;
    const int rowsPerSegment = 8;

    std::string buffer;
    std::ostringstream bufferViews, accessors;
    int numAccessors = 0;

    auto add = [&](const auto& data, const char* type, int componentType, const std::string& extra = {}) {
        size_t numBytes = data.size() * sizeof(data[0]);
        const char* separator = numAccessors ? "," : "";
        bufferViews << separator << "{\"buffer\":0,\"byteOffset\":" << buffer.size() << ",\"byteLength\":" << numBytes << "}";
        accessors << separator << "{\"bufferView\":" << numAccessors << ",\"componentType\":" << componentType
                  << ",\"count\":" << data.size() << ",\"type\":\"" << type << "\"" << extra << "}";
        buffer.append(reinterpret_cast<const char*>(data.data()), numBytes);
        buffer.resize((buffer.size() + 3) & ~size_t(3));
        return numAccessors++;
    };

    std::ostringstream nodes, roots, meshes, skins, channels;
    int numNodes = 0, numMeshes = 0, numSkins = 0;

    // the nodes of the joints come first, so their indices are the joint numbers
    for (auto& x : model.trees)
    {
        roots << (numNodes ? "," : "") << numNodes;
        channels << (numNodes ? "," : "") << "{\"sampler\":0,\"target\":{\"node\":" << numNodes + 1 << ",\"path\":\"rotation\"}}";
        for (int joint = 0; joint < numJoints; ++joint)
        {
            nodes << (numNodes ? "," : "") << "{\"name\":\"joint" << numNodes << "\",\"translation\":[" << (joint ? 0.0f : x) << "," << (joint ? segmentHeight : 0.0f) << ",0]";
            if (joint + 1 < numJoints) nodes << ",\"children\":[" << numNodes + 1 << "]";
            nodes << "}";
            ++numNodes;
        }
    }

    for (auto& mesh : model.meshes)
    {
        std::vector<vsg::vec3> positions, normals;
        std::vector<vsg::ubvec4> joints;
        std::vector<vsg::vec4> weights;
        std::vector<uint16_t> indices;

        for (auto& column : mesh.columns)
        {
            for (int side = 0; side < 4; ++side)
            {
                float angle = vsg::PIf * 0.5f * static_cast<float>(side);
                vsg::vec3 normal(std::cos(angle), 0.0f, -std::sin(angle));
                vsg::vec3 tangent(-std::sin(angle), 0.0f, -std::cos(angle));

                for (int row = column.firstSegment * rowsPerSegment; row < (column.lastSegment + 1) * rowsPerSegment; ++row)
                {
                    auto itr = std::find(mesh.joints.begin(), mesh.joints.end(), column.tree * numJoints + row / rowsPerSegment);
                    auto joint = static_cast<uint8_t>(itr - mesh.joints.begin());

                    auto base = static_cast<uint16_t>(positions.size());
                    for (int corner = 0; corner < 4; ++corner)
                    {
                        float along = (corner == 1 || corner == 2) ? halfWidth : -halfWidth;
                        float y = segmentHeight * static_cast<float>(row + corner / 2) / static_cast<float>(rowsPerSegment);
                        positions.push_back(vsg::vec3(column.x, y, 0.0f) + normal * halfWidth + tangent * along);
                        normals.push_back(normal);
                        joints.emplace_back(joint, uint8_t(0), uint8_t(0), uint8_t(0));
                        weights.emplace_back(1.0f, 0.0f, 0.0f, 0.0f);
                    }
                    for (int index : {0, 1, 2, 0, 2, 3}) indices.push_back(static_cast<uint16_t>(base + index));
                }
            }
        }

        vsg::box bounds;
        for (auto& position : positions) bounds.add(position);
        std::ostringstream minmax;
        minmax << ",\"min\":[" << bounds.min.x << "," << bounds.min.y << "," << bounds.min.z << "],\"max\":[" << bounds.max.x << "," << bounds.max.y << "," << bounds.max.z << "]";

        roots << (numNodes ? "," : "") << numNodes;
        nodes << (numNodes ? "," : "") << "{\"name\":\"mesh" << numMeshes << "\",\"mesh\":" << numMeshes;
        if (!mesh.joints.empty()) nodes << ",\"skin\":" << numSkins;
        nodes << "}";
        ++numNodes;

        meshes << (numMeshes ? "," : "") << "{\"name\":\"mesh" << numMeshes << "\",\"primitives\":[{\"attributes\":{\"POSITION\":" << add(positions, "VEC3", 5126, minmax.str())
               << ",\"NORMAL\":" << add(normals, "VEC3", 5126);
        if (!mesh.joints.empty()) meshes << ",\"JOINTS_0\":" << add(joints, "VEC4", 5121) << ",\"WEIGHTS_0\":" << add(weights, "VEC4", 5126);
        meshes << "},\"indices\":" << add(indices, "SCALAR", 5123) << ",\"material\":0}]}";
        ++numMeshes;

        if (!mesh.joints.empty())
        {
            std::ostringstream skinJoints;
            std::vector<vsg::mat4> inverseBindMatrices;
            for (auto& joint : mesh.joints)
            {
                skinJoints << (inverseBindMatrices.empty() ? "" : ",") << joint;
                inverseBindMatrices.push_back(vsg::translate(-model.trees[joint / numJoints], -segmentHeight * static_cast<float>(joint % numJoints), 0.0f));
            }
            skins << (numSkins ? "," : "") << "{\"joints\":[" << skinJoints.str() << "],\"inverseBindMatrices\":" << add(inverseBindMatrices, "MAT4", 5126) << "}";
            ++numSkins;
        }
    }

    std::ostringstream json;
    json << "{\"asset\":{\"version\":\"2.0\"},\"scene\":0,\"scenes\":[{\"nodes\":[" << roots.str() << "]}],\"nodes\":[" << nodes.str() << "],\"meshes\":[" << meshes.str() << "],";
    if (numSkins) json << "\"skins\":[" << skins.str() << "],";
    if (!model.trees.empty())
    {
        float s = std::sin(0.2f), c = std::cos(0.2f);
        int times = add(std::vector<float>{0.0f, 1.0f, 2.0f, 3.0f, 4.0f}, "SCALAR", 5126, ",\"min\":[0],\"max\":[4]");
        int rotations = add(std::vector<vsg::vec4>{{0, 0, 0, 1}, {0, 0, s, c}, {0, 0, 0, 1}, {0, 0, -s, c}, {0, 0, 0, 1}}, "VEC4", 5126);
        json << "\"animations\":[{\"name\":\"bend\",\"samplers\":[{\"input\":" << times << ",\"output\":" << rotations << "}],\"channels\":[" << channels.str() << "]}],";
    }
    json << "\"materials\":[{\"pbrMetallicRoughness\":{\"baseColorFactor\":[0.1,0.25,0.8,1.0],\"metallicFactor\":0.0}}],"
         << "\"accessors\":[" << accessors.str() << "],\"bufferViews\":[" << bufferViews.str() << "],\"buffers\":[{\"byteLength\":" << buffer.size() << "}]}";

    std::string text = json.str();
    text.resize((text.size() + 3) & ~size_t(3), ' ');

    std::string result;
    auto addUint = [&](size_t value) {
        auto v = static_cast<uint32_t>(value);
        result.append(reinterpret_cast<const char*>(&v), sizeof(v));
    };

    result += "glTF";
    addUint(2);
    addUint(28 + text.size() + buffer.size());
    addUint(text.size());
    result += "JSON" + text;
    addUint(buffer.size());
    result += std::string("BIN\0", 4) + buffer;
    return result;
}
