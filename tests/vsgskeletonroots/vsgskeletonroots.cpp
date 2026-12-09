#include <vsg/all.h>

#include <vsgXchange/assimp.h>
#include <vsgXchange/gltf.h>

#include <algorithm>
#include <iostream>
#include <sstream>

// Test of skinned models whose skeleton has several root joints, see README.md.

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
const int numTrees = 2;
const int numJoints = 3; // in each tree

// column of numJoints segments, each of them moved by the joint at its base
void addColumn(int tree, std::vector<vsg::vec3>& positions, std::vector<vsg::vec3>& normals, std::vector<vsg::ubvec4>& joints, std::vector<vsg::vec4>& weights, std::vector<uint16_t>& indices)
{
    const int numRows = 24;
    const float halfWidth = 0.3f;
    const float z = -1.5f * static_cast<float>(tree);

    for (int side = 0; side < 4; ++side)
    {
        float angle = vsg::PIf * 0.5f * static_cast<float>(side);
        vsg::vec3 normal(std::cos(angle), 0.0f, -std::sin(angle));
        vsg::vec3 tangent(-std::sin(angle), 0.0f, -std::cos(angle));

        for (int row = 0; row < numRows; ++row)
        {
            auto joint = static_cast<uint8_t>(tree * numJoints + row * numJoints / numRows);

            auto base = static_cast<uint16_t>(positions.size());
            for (int corner = 0; corner < 4; ++corner)
            {
                float along = (corner == 1 || corner == 2) ? halfWidth : -halfWidth;
                float y = segmentHeight * static_cast<float>(numJoints) * static_cast<float>(row + corner / 2) / static_cast<float>(numRows);
                positions.push_back(vsg::vec3(0.0f, y, z) + normal * halfWidth + tangent * along);
                normals.push_back(normal);
                joints.emplace_back(joint, uint8_t(0), uint8_t(0), uint8_t(0));
                weights.emplace_back(1.0f, 0.0f, 0.0f, 0.0f);
            }
            for (int index : {0, 1, 2, 0, 2, 3}) indices.push_back(static_cast<uint16_t>(base + index));
        }
    }
}

std::string createModel(const char* color, bool animatedEmpty)
{
    GLB glb;

    std::vector<vsg::vec3> positions, normals;
    std::vector<vsg::ubvec4> joints;
    std::vector<vsg::vec4> weights;
    std::vector<uint16_t> indices;
    for (int tree = 0; tree < numTrees; ++tree) addColumn(tree, positions, normals, joints, weights, indices);

    std::ostringstream primitive;
    primitive << "{\"attributes\":{\"POSITION\":" << glb.add(positions, "VEC3", 5126, ",\"min\":[-0.3,0,-1.8],\"max\":[0.3,2.4,0.3]");
    primitive << ",\"NORMAL\":" << glb.add(normals, "VEC3", 5126);
    primitive << ",\"JOINTS_0\":" << glb.add(joints, "VEC4", 5121);
    primitive << ",\"WEIGHTS_0\":" << glb.add(weights, "VEC4", 5126);
    primitive << "},\"indices\":" << glb.add(indices, "SCALAR", 5123) << ",\"material\":0}";

    // the nodes of the joints come first, so their indices are the joint numbers
    std::ostringstream nodes, skinJoints, channels;
    std::vector<vsg::mat4> inverseBindMatrices;
    for (int tree = 0; tree < numTrees; ++tree)
    {
        float z = -1.5f * static_cast<float>(tree);
        for (int joint = 0; joint < numJoints; ++joint)
        {
            int node = tree * numJoints + joint;
            nodes << "{\"name\":\"joint" << node << "\",\"translation\":[0," << (joint ? segmentHeight : 0.0f) << "," << (joint ? 0.0f : z) << "]";
            if (joint + 1 < numJoints) nodes << ",\"children\":[" << node + 1 << "]";
            nodes << "},";
            skinJoints << (node ? "," : "") << node;
            inverseBindMatrices.push_back(vsg::translate(0.0f, -segmentHeight * static_cast<float>(joint), -z));
        }
        channels << (tree ? "," : "") << "{\"sampler\":0,\"target\":{\"node\":" << tree * numJoints + 1 << ",\"path\":\"rotation\"}}";
    }

    int body = numTrees * numJoints;
    nodes << "{\"name\":\"body\",\"mesh\":0,\"skin\":0}";

    // node that has nothing to do with the skeleton
    if (animatedEmpty)
    {
        nodes << ",{\"name\":\"empty\"}";
        channels << ",{\"sampler\":0,\"target\":{\"node\":" << body + 1 << ",\"path\":\"rotation\"}}";
    }

    std::ostringstream roots;
    for (int tree = 0; tree < numTrees; ++tree) roots << tree * numJoints << ",";
    roots << body;
    if (animatedEmpty) roots << "," << body + 1;

    int skinMatrices = glb.add(inverseBindMatrices, "MAT4", 5126);

    // the second joint of each tree swings to the left and right
    float s = std::sin(0.25f), c = std::cos(0.25f);
    int times = glb.add(std::vector<float>{0.0f, 1.0f, 2.0f, 3.0f, 4.0f}, "SCALAR", 5126, ",\"min\":[0],\"max\":[4]");
    int rotations = glb.add(std::vector<vsg::vec4>{{0, 0, 0, 1}, {0, 0, s, c}, {0, 0, 0, 1}, {0, 0, -s, c}, {0, 0, 0, 1}}, "VEC4", 5126);

    std::ostringstream json;
    json << "{\"asset\":{\"version\":\"2.0\"},\"scene\":0,\"scenes\":[{\"nodes\":[" << roots.str() << "]}],"
         << "\"nodes\":[" << nodes.str() << "],"
         << "\"meshes\":[{\"name\":\"columns\",\"primitives\":[" << primitive.str() << "]}],"
         << "\"skins\":[{\"joints\":[" << skinJoints.str() << "],\"inverseBindMatrices\":" << skinMatrices << "}],"
         << "\"materials\":[{\"pbrMetallicRoughness\":{\"baseColorFactor\":[" << color << "],\"metallicFactor\":0.0}}],"
         << "\"animations\":[{\"name\":\"bend\",\"samplers\":[{\"input\":" << times << ",\"output\":" << rotations << "}],"
         << "\"channels\":[" << channels.str() << "]}],"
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
    vsg::ref_ptr<vsg::Animation> animation;
    vsg::ref_ptr<vsg::JointSampler> jointSampler;
    std::vector<vsg::VertexIndexDraw*> meshes;

    void apply(vsg::Object& object) override { object.traverse(*this); }
    void apply(vsg::VertexIndexDraw& vid) override { meshes.push_back(&vid); }
    void apply(vsg::AnimationGroup& animationGroup) override
    {
        animation = animationGroup.animations.front();
        for (auto& sampler : animation->samplers)
        {
            if (auto js = sampler.cast<vsg::JointSampler>()) jointSampler = js;
        }
        animationGroup.traverse(*this);
    }
};

// largest distance that the joint matrices move the vertices of each tree by
std::vector<float> skinningDistances(const vsg::VertexIndexDraw& mesh, const vsg::mat4Array& jointMatrices)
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

    std::vector<float> distances(numTrees, 0.0f);
    for (size_t i = 0; i < vertices->size(); ++i)
    {
        vsg::vec3 skinned;
        for (int j = 0; j < 4; ++j) skinned += (jointMatrices.at(indices->at(i)[j]) * vertices->at(i)) * weights->at(i)[j];
        auto& distance = distances[indices->at(i)[0] / numJoints];
        distance = std::max(distance, vsg::length(skinned - vertices->at(i)));
    }
    return distances;
}

int main(int argc, char** argv)
{
    try
    {
        vsg::CommandLine arguments(&argc, argv);

        auto windowTraits = vsg::WindowTraits::create(arguments);
        windowTraits->windowTitle = "vsgskeletonroots";

        auto numFrames = arguments.value(-1, "-f");
        bool showWindow = !arguments.read("--no-window");

        if (arguments.errors()) return arguments.writeErrorMessages(std::cerr);

        struct Case
        {
            const char* name;
            const char* color;
            vsg::ref_ptr<vsg::ReaderWriter> reader;
            bool animatedEmpty;
        };
        const std::vector<Case> cases{
            {"assimp", "0.7,0.0,0.0,1.0", vsgXchange::assimp::create(), false},
            {"assimp, animated empty node", "0.8,0.5,0.0,1.0", vsgXchange::assimp::create(), true},
            {"gltf", "0.0,0.2,1.0,1.0", vsgXchange::gltf::create(), false}};

        auto scene = vsg::Group::create();
        scene->addChild(vsg::createHeadlight());

        bool report = arguments.read("--report");
        vsg::Animations animations;
        bool passed = true;
        double x = -2.5;
        for (auto& test : cases)
        {
            auto options = vsg::Options::create(test.reader);
            options->extensionHint = ".glb";
            options->sceneCoordinateConvention = vsg::CoordinateConvention::Y_UP;
            options->setValue("report", report);

            std::istringstream input(createModel(test.color, test.animatedEmpty));
            auto model = vsg::read_cast<vsg::Node>(input, options);
            if (!model)
            {
                std::cout << test.name << " : could not read the model." << std::endl;
                return 1;
            }

            auto skinning = CollectSkinning::create();
            model->accept(*skinning);
            if (!skinning->jointSampler || skinning->meshes.size() != 1) throw vsg::Exception{"unexpected model"};

            // the joints are bent the most at the second key, the samplers of the joints have to be updated before their matrices are used
            for (auto& sampler : skinning->animation->samplers)
            {
                if (sampler != skinning->jointSampler) sampler->update(1.0);
            }
            skinning->jointSampler->update(1.0);

            auto distances = skinningDistances(*skinning->meshes.front(), *skinning->jointSampler->jointMatrices);
            for (int tree = 0; tree < numTrees; ++tree)
            {
                bool treePassed = distances[tree] > 0.1f;
                passed = passed && treePassed;
                std::cout << test.name << " : tree " << tree << " moved by " << distances[tree] << (treePassed ? "" : "  FAILED") << std::endl;
            }

            auto transform = vsg::MatrixTransform::create(vsg::translate(x, 0.0, 0.0));
            transform->addChild(model);
            scene->addChild(transform);
            animations.push_back(skinning->animation);
            x += 2.5;
        }

        if (showWindow)
        {
            auto viewer = vsg::Viewer::create();
            auto window = vsg::Window::create(windowTraits);
            if (!window)
            {
                std::cout << "Could not create window." << std::endl;
                return 1;
            }

            viewer->addWindow(window);
            viewer->addEventHandler(vsg::CloseHandler::create(viewer));

            auto lookAt = vsg::LookAt::create(vsg::dvec3(3.0, 3.5, 8.5), vsg::dvec3(0.0, 1.2, -0.75), vsg::dvec3(0.0, 1.0, 0.0));
            auto perspective = vsg::Perspective::create(45.0, static_cast<double>(window->extent2D().width) / static_cast<double>(window->extent2D().height), 0.1, 100.0);
            auto camera = vsg::Camera::create(perspective, lookAt, vsg::ViewportState::create(window->extent2D()));

            auto commandGraph = vsg::createCommandGraphForView(window, camera, scene, VK_SUBPASS_CONTENTS_INLINE, false);
            viewer->assignRecordAndSubmitTaskAndPresentation({commandGraph});
            viewer->compile();

            viewer->start_point() = vsg::clock::now();
            for (auto& animation : animations) viewer->animationManager->play(animation);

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
