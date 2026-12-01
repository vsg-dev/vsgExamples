#include <vsg/all.h>

#include <vsgXchange/assimp.h>
#include <vsgXchange/gltf.h>
#include <vsgXchange/images.h>

#include "cases.h"
#include "split.h"

#include <iostream>
#include <set>

// Shows skinned models side by side with their skeletons drawn on top, see README.md.

struct Bone
{
    vsg::dvec3 start;
    vsg::dvec3 end;
    vsg::Joint* joint = nullptr;
};

// joints in world coordinates, as they are placed by the scene graph and its animation
class CollectBones : public vsg::Inherit<vsg::Visitor, CollectBones>
{
public:
    std::set<vsg::Joint*> joints;
    std::vector<Bone> bones;
    vsg::dbox bounds;

    void apply(vsg::Node& node) override { node.traverse(*this); }

    void apply(vsg::Transform& transform) override
    {
        matrices.push_back(transform.transform(matrices.back()));
        transform.traverse(*this);
        matrices.pop_back();
    }

    void apply(vsg::Joint& joint) override
    {
        matrices.push_back(matrices.back() * joint.matrix);
        auto position = matrices.back() * vsg::dvec3();

        joints.insert(&joint);
        bounds.add(position);
        if (!starts.empty()) bones.push_back(Bone{starts.back(), position, &joint});

        starts.push_back(position);
        joint.traverse(*this);
        starts.pop_back();

        matrices.pop_back();
    }

private:
    std::vector<vsg::dmat4> matrices = {vsg::dmat4()};
    std::vector<vsg::dvec3> starts;
};

// the joints of the model that are updated by its JointSamplers
std::set<vsg::Joint*> findDrivenJoints(const vsg::Animations& animations)
{
    std::set<vsg::Joint*> driven;
    for (auto& animation : animations)
    {
        for (auto& sampler : animation->samplers)
        {
            auto jointSampler = sampler.cast<vsg::JointSampler>();
            if (!jointSampler || !jointSampler->subgraph) continue;

            CollectBones collectBones;
            jointSampler->subgraph->accept(collectBones);
            driven.insert(collectBones.joints.begin(), collectBones.joints.end());
        }
    }
    return driven;
}

// draws the bones as octahedra that aren't hidden by the model, green if a JointSampler updates the joint at the end of the bone, red if not
class Skeleton : public vsg::Inherit<vsg::Object, Skeleton>
{
public:
    vsg::ref_ptr<vsg::Node> node;

    Skeleton(vsg::ref_ptr<vsg::Node> in_model, const vsg::Animations& animations, vsg::ref_ptr<const vsg::Options> options) :
        model(in_model)
    {
        auto driven = findDrivenJoints(animations);

        CollectBones collectBones;
        model->accept(collectBones);

        uint32_t numVertices = static_cast<uint32_t>(collectBones.bones.size()) * 24;
        vertices = vsg::vec3Array::create(numVertices);
        vertices->properties.dataVariance = vsg::DYNAMIC_DATA;

        auto normals = vsg::vec3Value::create(0.0f, 0.0f, 1.0f);
        auto texcoords = vsg::vec2Value::create(0.0f, 0.0f);
        auto colors = vsg::vec4Array::create(numVertices);
        uint32_t i = 0;
        for (auto& bone : collectBones.bones)
        {
            auto color = driven.count(bone.joint) ? vsg::vec4(0.0f, 1.0f, 0.1f, 1.0f) : vsg::vec4(1.0f, 0.05f, 0.0f, 1.0f);
            for (int v = 0; v < 24; ++v)
            {
                float shade = 1.0f - 0.2f * static_cast<float>((v / 3) % 4);
                colors->set(i++, vsg::vec4(color.r * shade, color.g * shade, color.b * shade, 1.0f));
            }
        }

        auto config = vsg::GraphicsPipelineConfigurator::create(vsg::createFlatShadedShaderSet(options));
        vsg::DataList arrays;
        config->assignArray(arrays, "vsg_Vertex", VK_VERTEX_INPUT_RATE_VERTEX, vertices);
        config->assignArray(arrays, "vsg_Normal", VK_VERTEX_INPUT_RATE_INSTANCE, normals);
        config->assignArray(arrays, "vsg_TexCoord0", VK_VERTEX_INPUT_RATE_INSTANCE, texcoords);
        config->assignArray(arrays, "vsg_Color", VK_VERTEX_INPUT_RATE_VERTEX, colors);

        auto material = vsg::PhongMaterialValue::create();
        material->value().diffuse.set(1.0f, 1.0f, 1.0f, 1.0f);
        config->assignDescriptor("material", material);

        struct SetStates : public vsg::Visitor
        {
            void apply(vsg::Object& object) override { object.traverse(*this); }
            void apply(vsg::RasterizationState& rs) override { rs.cullMode = VK_CULL_MODE_NONE; }
            void apply(vsg::DepthStencilState& ds) override { ds.depthTestEnable = VK_FALSE; }
        } setStates;
        config->accept(setStates);
        config->init();

        auto stateGroup = vsg::StateGroup::create();
        config->copyTo(stateGroup, {});
        stateGroup->addChild(vsg::BindVertexBuffers::create(0, arrays));
        stateGroup->addChild(vsg::Draw::create(numVertices, 1, 0, 0));

        // draw after the model
        node = vsg::DepthSorted::create(10, vsg::dsphere(0.0, 0.0, 0.0, 1e10), stateGroup);

        width = vsg::length(collectBones.bounds.max - collectBones.bounds.min) * 0.015;

        std::cout << "    joints " << collectBones.joints.size() << ", updated by the JointSamplers " << driven.size() << std::endl;

        update();
    }

    void update()
    {
        CollectBones collectBones;
        model->accept(collectBones);

        uint32_t i = 0;
        for (auto& [start, end, joint] : collectBones.bones)
        {
            auto direction = end - start;
            auto length = vsg::length(direction);
            auto z = length > 0.0 ? direction / length : vsg::dvec3(0.0, 0.0, 1.0);
            auto side = std::abs(z.x) < 0.9 ? vsg::dvec3(1.0, 0.0, 0.0) : vsg::dvec3(0.0, 1.0, 0.0);
            double w = std::min(width, length * 0.15);
            auto x = vsg::normalize(vsg::cross(z, side)) * w;
            auto y = vsg::cross(z, x);
            auto middle = start + direction * 0.2;

            vsg::dvec3 ring[] = {middle + x, middle + y, middle - x, middle - y};
            for (int s = 0; s < 4; ++s)
            {
                for (auto& tip : {start, end})
                {
                    vertices->set(i++, vsg::vec3(tip));
                    vertices->set(i++, vsg::vec3(ring[s]));
                    vertices->set(i++, vsg::vec3(ring[(s + 1) % 4]));
                }
            }
        }
        vertices->dirty();
        bounds = collectBones.bounds;
    }

    vsg::dbox bounds;

private:
    vsg::ref_ptr<vsg::Node> model;
    vsg::ref_ptr<vsg::vec3Array> vertices;
    double width = 0.0;
};

int main(int argc, char** argv)
{
    try
    {
        vsg::CommandLine arguments(&argc, argv);

        auto windowTraits = vsg::WindowTraits::create(arguments);
        windowTraits->windowTitle = "vsgskinning";

        auto options = vsg::Options::create();
        options->sharedObjects = vsg::SharedObjects::create();
        options->fileCache = vsg::getEnv("VSG_FILE_CACHE");
        options->paths = vsg::getEnvPaths("VSG_FILE_PATH");
        options->readOptions(arguments);

        auto numFrames = arguments.value(-1, "-f");
        auto fixedTime = arguments.value(-1.0, "--time");
        bool showSkeleton = !arguments.read("--no-skeleton");
        auto direction = arguments.value(vsg::dvec3(0.5, -1.0, 0.3), "--from");
        auto zoom = arguments.value(0.0, "--zoom");

        auto caseName = arguments.value<std::string>("", "--case");

        auto readerName = arguments.value<std::string>("", "--reader");
        bool split = !arguments.read("--no-split");

        if (arguments.errors()) return arguments.writeErrorMessages(std::cerr);

        auto createReadOptions = [&]() {
            auto readOptions = vsg::Options::create(*options);
            readOptions->sharedObjects = vsg::SharedObjects::create();
            if (readerName == "assimp")
                readOptions->readerWriters = {vsgXchange::assimp::create(), vsgXchange::images::create()};
            else if (readerName == "gltf")
                readOptions->readerWriters = {vsgXchange::gltf::create(), vsgXchange::images::create()};
            else
                throw vsg::Exception{"unknown reader " + readerName + ", use assimp or gltf"};
            return readOptions;
        };

        auto readGLB = [&](const std::string& file) {
            auto readOptions = createReadOptions();
            readOptions->extensionHint = ".glb";
            std::istringstream input(file);
            auto node = vsg::read_cast<vsg::Node>(input, readOptions);
            if (!node) throw vsg::Exception{"could not read the binary glTF"};
            return node;
        };

        // the nodes shown by each view
        std::vector<std::vector<vsg::ref_ptr<vsg::Node>>> views;

        auto cases = createTestCases();
        if (!caseName.empty())
        {
            auto itr = cases.find(caseName);
            if (itr == cases.end()) throw vsg::Exception{"unknown case " + caseName};

            auto& test = itr->second;
            if (readerName.empty()) readerName = test.reader;

            views.resize(2);
            views[0].push_back(readGLB(createGLB(test.problem)));
            for (auto& model : test.solution) views[1].push_back(readGLB(createGLB(model)));

            std::cout << readerName << " : " << test.description << std::endl;
            std::cout << "    left : one file, right : how it should look, the meshes in files of their own" << std::endl;
            if (zoom == 0.0) zoom = 0.4; // the meshes are much wider than the skeleton
            windowTraits->windowTitle = caseName + " (" + readerName + ") left: one file, right: how it should look";
        }
        else
        {
            if (argc < 2)
            {
                std::cout << "Please specify a skinned model on the command line, or --case with one of:" << std::endl;
                for (auto& [testName, test] : cases) std::cout << "    " << testName << " : " << test.description << std::endl;
                return 1;
            }

            vsg::Path filename = argv[1];
            if (readerName.empty()) readerName = "assimp";

            auto node = vsg::read_cast<vsg::Node>(filename, createReadOptions());
            if (!node) throw vsg::Exception{"could not read " + filename.string()};
            views.push_back({node});

            std::cout << readerName << " : " << filename << std::endl;
            windowTraits->windowTitle = filename.string() + " (" + readerName + ")";

            if (split && vsg::lowerCaseFileExtension(filename) == ".glb")
            {
                std::ifstream input(vsg::findFile(filename, options), std::ios::binary);
                std::stringstream contents;
                contents << input.rdbuf();

                views.emplace_back();
                for (auto& file : splitGLB(contents.str())) views.back().push_back(readGLB(file));

                std::cout << "    left : the file, right : split into " << views.back().size() << " files" << std::endl;
                windowTraits->windowTitle += " left: the file, right: split into files with one skin each";
            }
        }

        struct Model
        {
            vsg::ref_ptr<vsg::Group> scene;
            vsg::ref_ptr<Skeleton> skeleton;
            vsg::Animations animations;
            vsg::ref_ptr<vsg::LookAt> lookAt;
            vsg::ref_ptr<vsg::Perspective> perspective;
        };
        std::vector<Model> models;

        if (zoom == 0.0) zoom = 0.7;

        auto ambientLight = vsg::AmbientLight::create();
        ambientLight->intensity = 0.4f;

        for (auto& nodes : views)
        {
            auto node = vsg::Group::create();
            for (auto& child : nodes) node->addChild(child);

            // only play the first animation of each group
            vsg::FindAnimations findAnimations;
            node->accept(findAnimations);
            vsg::Animations animations;
            for (auto& group : findAnimations.animationGroups)
            {
                if (!group->animations.empty()) animations.push_back(group->animations.front());
            }

            CollectBones collectBones;
            node->accept(collectBones);
            if (collectBones.bones.empty())
            {
                std::cout << "    no skeleton" << std::endl;
                continue;
            }

            auto skeleton = Skeleton::create(node, animations, options);

            auto scene = vsg::Group::create();
            scene->addChild(vsg::createHeadlight());
            scene->addChild(ambientLight);
            scene->addChild(node);
            if (showSkeleton) scene->addChild(skeleton->node);

            models.push_back(Model{scene, skeleton, animations, {}, {}});
        }

        if (models.empty())
        {
            std::cout << "No model with a skeleton to show." << std::endl;
            return 1;
        }

        auto viewer = vsg::Viewer::create();
        auto window = vsg::Window::create(windowTraits);
        if (!window)
        {
            std::cout << "Could not create window." << std::endl;
            return 1;
        }

        viewer->addWindow(window);
        viewer->addEventHandler(vsg::CloseHandler::create(viewer));

        auto renderGraph = vsg::RenderGraph::create(window);
        uint32_t numViews = static_cast<uint32_t>(models.size());
        uint32_t width = window->extent2D().width / numViews;
        uint32_t height = window->extent2D().height;
        for (uint32_t i = 0; i < numViews; ++i)
        {
            auto lookAt = vsg::LookAt::create();
            auto perspective = vsg::Perspective::create(30.0, static_cast<double>(width) / static_cast<double>(height), 0.1, 100.0);
            auto camera = vsg::Camera::create(perspective, lookAt, vsg::ViewportState::create(i * width, 0, width, height));
            auto view = vsg::View::create(camera, models[i].scene);
            view->bins.push_back(vsg::Bin::create(10, vsg::Bin::NO_SORT));

            renderGraph->addChild(view);
            models[i].lookAt = lookAt;
            models[i].perspective = perspective;
            viewer->addEventHandler(vsg::Trackball::create(camera));
        }

        auto commandGraph = vsg::CommandGraph::create(window, renderGraph);
        viewer->assignRecordAndSubmitTaskAndPresentation({commandGraph});
        viewer->compile();

        viewer->start_point() = vsg::clock::now();
        for (auto& model : models)
        {
            for (auto& animation : model.animations) viewer->animationManager->play(animation);
        }

        bool firstFrame = true;
        while (viewer->advanceToNextFrame(fixedTime >= 0.0 ? fixedTime : vsg::Viewer::UseTimeSinceStartPoint) && (numFrames < 0 || (numFrames--) > 0))
        {
            viewer->handleEvents();
            viewer->update();

            for (auto& model : models) model.skeleton->update();

            // fit each view to its own skeleton once it's animated, readers can place and scale the model differently
            for (auto& model : models)
            {
                if (!firstFrame) break;

                auto& bounds = model.skeleton->bounds;
                auto center = (bounds.min + bounds.max) * 0.5;
                auto radius = vsg::length(bounds.max - bounds.min) * 0.5;
                model.lookAt->eye = center + vsg::normalize(direction) * (radius * 4.0 / zoom);
                model.lookAt->center = center;
                model.lookAt->up.set(0.0, 0.0, 1.0);
                model.perspective->nearDistance = radius * 0.01;
                model.perspective->farDistance = radius * 20.0;
            }
            firstFrame = false;

            viewer->recordAndSubmit();
            viewer->present();
        }
        return 0;
    }
    catch (const vsg::Exception& ve)
    {
        std::cerr << "[Exception] - " << ve.message << " result = " << ve.result << std::endl;
        return 1;
    }
}
