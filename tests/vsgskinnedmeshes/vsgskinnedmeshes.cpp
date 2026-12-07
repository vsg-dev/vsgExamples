#include <vsg/all.h>

#include <vsgXchange/assimp.h>

#include <algorithm>
#include <iostream>
#include <sstream>

// Test of skinned models that have several meshes, with different lists of joints, see README.md.

// binary glTF with the buffer views and accessors added one at a time
struct GLB
{
    std::string buffer;
    std::string bufferViews;
    std::string accessors;
    int count = 0;

    template<typename T>
    int add(const std::vector<T>& data, const char* type, int componentType, const std::string& extra = {})
    {
        size_t numBytes = data.size() * sizeof(T);
        std::ostringstream view;
        view << (count ? "," : "") << "{\"buffer\":0,\"byteOffset\":" << buffer.size() << ",\"byteLength\":" << numBytes << "}";
        bufferViews += view.str();

        std::ostringstream accessor;
        accessor << (count ? "," : "") << "{\"bufferView\":" << count << ",\"componentType\":" << componentType
                 << ",\"count\":" << data.size() << ",\"type\":\"" << type << "\"" << extra << "}";
        accessors += accessor.str();

        buffer.append(reinterpret_cast<const char*>(data.data()), numBytes);
        buffer.resize((buffer.size() + 3) & ~size_t(3));
        return count++;
    }
};

const float segmentHeight = 0.8f;
const int numJoints = 3;

// column of numJoints segments, each of them moved by the joint at its base
void addColumn(GLB& glb, float z, const std::vector<int>& skinJoints, std::ostream& primitive)
{
    const int numRows = 24;
    const float halfWidth = 0.3f;

    std::vector<vsg::vec3> positions, normals;
    std::vector<vsg::ubvec4> joints;
    std::vector<vsg::vec4> weights;
    std::vector<uint16_t> indices;

    for (int side = 0; side < 4; ++side)
    {
        float angle = vsg::PIf * 0.5f * static_cast<float>(side);
        vsg::vec3 normal(std::cos(angle), 0.0f, -std::sin(angle));
        vsg::vec3 tangent(-std::sin(angle), 0.0f, -std::cos(angle));

        for (int row = 0; row < numRows; ++row)
        {
            // place of the joint that moves the row in the skin's list of joints
            auto itr = std::find(skinJoints.begin(), skinJoints.end(), row * numJoints / numRows);
            auto skinJoint = static_cast<uint8_t>(itr - skinJoints.begin());

            auto base = static_cast<uint16_t>(positions.size());
            for (int corner = 0; corner < 4; ++corner)
            {
                float along = (corner == 1 || corner == 2) ? halfWidth : -halfWidth;
                float y = segmentHeight * static_cast<float>(numJoints) * static_cast<float>(row + corner / 2) / static_cast<float>(numRows);
                positions.push_back(vsg::vec3(0.0f, y, z) + normal * halfWidth + tangent * along);
                normals.push_back(normal);
                joints.emplace_back(skinJoint, uint8_t(0), uint8_t(0), uint8_t(0));
                weights.emplace_back(1.0f, 0.0f, 0.0f, 0.0f);
            }
            for (int index : {0, 1, 2, 0, 2, 3}) indices.push_back(static_cast<uint16_t>(base + index));
        }
    }

    std::ostringstream minmax;
    minmax << ",\"min\":[" << -halfWidth << ",0," << z - halfWidth << "],\"max\":[" << halfWidth << "," << segmentHeight * numJoints << "," << z + halfWidth << "]";

    primitive << "{\"attributes\":{\"POSITION\":" << glb.add(positions, "VEC3", 5126, minmax.str());
    primitive << ",\"NORMAL\":" << glb.add(normals, "VEC3", 5126);
    primitive << ",\"JOINTS_0\":" << glb.add(joints, "VEC4", 5121);
    primitive << ",\"WEIGHTS_0\":" << glb.add(weights, "VEC4", 5126);
    primitive << "},\"indices\":" << glb.add(indices, "SCALAR", 5123);
}

std::string createModel()
{
    const std::vector<std::vector<int>> skinJoints{{0, 1, 2}, {2, 1, 0}};
    const char* colors[] = {"0.7,0.0,0.0,1.0", "0.0,0.2,1.0,1.0"};

    GLB glb;
    std::ostringstream meshes, skins, materials, bodies;

    for (int i = 0; i < 2; ++i)
    {
        const char* separator = i ? "," : "";

        std::ostringstream primitive;
        addColumn(glb, static_cast<float>(i) * -1.5f, skinJoints[i], primitive);
        meshes << separator << "{\"name\":\"mesh" << i << "\",\"primitives\":[" << primitive.str() << ",\"material\":" << i << "}]}";
        materials << separator << "{\"pbrMetallicRoughness\":{\"baseColorFactor\":[" << colors[i] << "],\"metallicFactor\":0.0}}";
        bodies << ",{\"name\":\"body" << i << "\",\"mesh\":" << i << ",\"skin\":" << i << "}";

        // the nodes of the joints come first, so their indices are the joint numbers
        std::vector<vsg::mat4> inverseBindMatrices;
        std::ostringstream joints;
        for (int joint : skinJoints[i])
        {
            joints << (inverseBindMatrices.empty() ? "" : ",") << joint;
            inverseBindMatrices.push_back(vsg::translate(0.0f, -segmentHeight * static_cast<float>(joint), 0.0f));
        }
        skins << separator << "{\"joints\":[" << joints.str() << "],\"inverseBindMatrices\":" << glb.add(inverseBindMatrices, "MAT4", 5126) << "}";
    }

    std::ostringstream joints;
    for (int joint = 0; joint < numJoints; ++joint)
    {
        joints << (joint ? "," : "") << "{\"name\":\"joint" << joint << "\",\"translation\":[0," << (joint ? segmentHeight : 0.0f) << ",0]";
        if (joint + 1 < numJoints) joints << ",\"children\":[" << joint + 1 << "]";
        joints << "}";
    }

    // joint 1 swings to the left and right
    float s = std::sin(0.25f), c = std::cos(0.25f);
    int times = glb.add(std::vector<float>{0.0f, 1.0f, 2.0f, 3.0f, 4.0f}, "SCALAR", 5126, ",\"min\":[0],\"max\":[4]");
    int rotations = glb.add(std::vector<vsg::vec4>{{0, 0, 0, 1}, {0, 0, s, c}, {0, 0, 0, 1}, {0, 0, -s, c}, {0, 0, 0, 1}}, "VEC4", 5126);

    std::ostringstream json;
    json << "{\"asset\":{\"version\":\"2.0\"},\"scene\":0,\"scenes\":[{\"nodes\":[0," << numJoints << "," << numJoints + 1 << "]}],"
         << "\"nodes\":[" << joints.str() << bodies.str() << "],"
         << "\"meshes\":[" << meshes.str() << "],\"skins\":[" << skins.str() << "],\"materials\":[" << materials.str() << "],"
         << "\"animations\":[{\"name\":\"bend\",\"samplers\":[{\"input\":" << times << ",\"output\":" << rotations << "}],"
         << "\"channels\":[{\"sampler\":0,\"target\":{\"node\":1,\"path\":\"rotation\"}}]}],"
         << "\"accessors\":[" << glb.accessors << "],\"bufferViews\":[" << glb.bufferViews << "],"
         << "\"buffers\":[{\"byteLength\":" << glb.buffer.size() << "}]}";

    std::string text = json.str();
    text.resize((text.size() + 3) & ~size_t(3), ' ');

    std::string result;
    auto addUint = [&](size_t value) {
        auto v = static_cast<uint32_t>(value);
        result.append(reinterpret_cast<const char*>(&v), sizeof(v));
    };

    result += "glTF";
    addUint(2);
    addUint(28 + text.size() + glb.buffer.size());
    addUint(text.size());
    result += "JSON" + text;
    addUint(glb.buffer.size());
    result += std::string("BIN\0", 4) + glb.buffer;
    return result;
}

struct CollectSkinning : public vsg::Inherit<vsg::Visitor, CollectSkinning>
{
    vsg::ref_ptr<vsg::JointSampler> jointSampler;
    std::vector<vsg::VertexIndexDraw*> meshes;

    void apply(vsg::Object& object) override { object.traverse(*this); }
    void apply(vsg::VertexIndexDraw& vid) override { meshes.push_back(&vid); }
    void apply(vsg::AnimationGroup& animationGroup) override
    {
        for (auto& animation : animationGroup.animations)
        {
            for (auto& sampler : animation->samplers)
            {
                if (auto js = sampler.cast<vsg::JointSampler>()) jointSampler = js;
            }
        }
        animationGroup.traverse(*this);
    }
};

// largest distance that the joint matrices move the vertices of a mesh by
float skinningDistance(const vsg::VertexIndexDraw& mesh, const vsg::mat4Array& jointMatrices)
{
    vsg::ref_ptr<vsg::vec3Array> vertices;
    vsg::ref_ptr<vsg::ivec4Array> indices;
    vsg::ref_ptr<vsg::vec4Array> weights;
    for (auto& array : mesh.arrays)
    {
        if (!vertices) vertices = array->data.cast<vsg::vec3Array>();
        if (!indices)
            indices = array->data.cast<vsg::ivec4Array>();
        else if (!weights) // the weights follow the indices
            weights = array->data.cast<vsg::vec4Array>();
    }
    if (!vertices || !indices || !weights) throw vsg::Exception{"mesh without skinning arrays"};

    float distance = 0.0f;
    for (size_t i = 0; i < vertices->size(); ++i)
    {
        vsg::vec3 skinned;
        for (int j = 0; j < 4; ++j) skinned += (jointMatrices.at(indices->at(i)[j]) * vertices->at(i)) * weights->at(i)[j];
        distance = std::max(distance, vsg::length(skinned - vertices->at(i)));
    }
    return distance;
}

int main(int argc, char** argv)
{
    try
    {
        vsg::CommandLine arguments(&argc, argv);

        auto windowTraits = vsg::WindowTraits::create(arguments);
        windowTraits->windowTitle = "vsgskinnedmeshes";

        auto numFrames = arguments.value(-1, "-f");
        bool showWindow = !arguments.read("--no-window");

        if (arguments.errors()) return arguments.writeErrorMessages(std::cerr);

        // vsgXchange::all would read .glb with its gltf reader
        auto options = vsg::Options::create(vsgXchange::assimp::create());
        options->extensionHint = ".glb";
        options->sceneCoordinateConvention = vsg::CoordinateConvention::Y_UP;

        std::istringstream input(createModel());
        auto model = vsg::read_cast<vsg::Node>(input, options);
        if (!model)
        {
            std::cout << "Could not read the model, vsgXchange needs to be built with assimp." << std::endl;
            return 1;
        }

        auto skinning = CollectSkinning::create();
        model->accept(*skinning);
        if (!skinning->jointSampler) throw vsg::Exception{"model without vsg::JointSampler"};

        bool passed = true;
        skinning->jointSampler->update(0.0);
        for (size_t i = 0; i < skinning->meshes.size(); ++i)
        {
            float distance = skinningDistance(*skinning->meshes[i], *skinning->jointSampler->jointMatrices);
            bool meshPassed = distance < 1e-4f;
            passed = passed && meshPassed;
            std::cout << "mesh " << i << " : rest pose moved by " << distance << (meshPassed ? "" : "  FAILED") << std::endl;
        }

        if (showWindow)
        {
            auto scene = vsg::Group::create();
            scene->addChild(vsg::createHeadlight());
            scene->addChild(model);

            auto viewer = vsg::Viewer::create();
            auto window = vsg::Window::create(windowTraits);
            if (!window)
            {
                std::cout << "Could not create window." << std::endl;
                return 1;
            }

            viewer->addWindow(window);
            viewer->addEventHandler(vsg::CloseHandler::create(viewer));

            auto lookAt = vsg::LookAt::create(vsg::dvec3(4.5, 2.5, 5.5), vsg::dvec3(0.0, 1.2, -0.75), vsg::dvec3(0.0, 1.0, 0.0));
            auto perspective = vsg::Perspective::create(45.0, static_cast<double>(window->extent2D().width) / static_cast<double>(window->extent2D().height), 0.1, 100.0);
            auto camera = vsg::Camera::create(perspective, lookAt, vsg::ViewportState::create(window->extent2D()));

            auto commandGraph = vsg::createCommandGraphForView(window, camera, scene, VK_SUBPASS_CONTENTS_INLINE, false);
            viewer->assignRecordAndSubmitTaskAndPresentation({commandGraph});
            viewer->compile();

            viewer->start_point() = vsg::clock::now();
            for (auto& animationGroup : vsg::visit<vsg::FindAnimations>(model).animationGroups) viewer->animationManager->play(animationGroup->animations.front());

            while (viewer->advanceToNextFrame() && (numFrames < 0 || (numFrames--) > 0))
            {
                viewer->handleEvents();
                viewer->update();
                viewer->recordAndSubmit();
                viewer->present();
            }
        }

        return passed ? 0 : 1;
    }
    catch (const vsg::Exception& ve)
    {
        std::cerr << "[Exception] - " << ve.message << " result = " << ve.result << std::endl;
        return 1;
    }
}
