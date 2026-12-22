// Spot light shadows on PBR materials: run as is (no shadow), then with --fix.
// --radius <r>: PCSS spot light with a source radius of r, seen with the light itself above the top of the view.
#include <vsg/all.h>

#include <atomic>
#include <iostream>
#include <mutex>
#include <string>

// Flip the inverted cone check in the pbr fragment shader (phong already uses '<').
bool fixSpotShadowCone(vsg::ShaderSet& shaderSet)
{
    const std::string from = "if (lightDirection_cosOuterAngle.w > dot_lightdirection)";
    const std::string to = "if (lightDirection_cosOuterAngle.w < dot_lightdirection)";
    for (auto& stage : shaderSet.stages)
    {
        if (stage->stage != VK_SHADER_STAGE_FRAGMENT_BIT) continue;
        auto& source = stage->module->source;
        auto pos = source.find(from);
        if (pos == std::string::npos) return false;
        source.replace(pos, from.size(), to);
        stage->module->code.clear(); // recompile from the edited source
        shaderSet.variants.clear();
        return true;
    }
    return false;
}

vsg::ref_ptr<vsg::Node> createSpotLightScene(bool fix, bool pbr, double radius)
{
    auto builder = vsg::Builder::create();

    if (pbr)
    {
        auto shaderSet = vsg::createPhysicsBasedRenderingShaderSet();
        shaderSet->defaultShaderHints = vsg::ShaderCompileSettings::create();
        shaderSet->defaultShaderHints->defines.insert(radius > 0.0 ? "VSG_SHADOWS_PCSS" : "VSG_SHADOWS_HARD");
        if (fix && !fixSpotShadowCone(*shaderSet)) std::cout << "pbr shader line not found" << std::endl;

        builder->shaderSet = shaderSet;
    }

    auto scene = vsg::Group::create();

    // ground and a box, both PBR
    vsg::GeometryInfo ground;
    ground.position.set(0.0f, 0.0f, -0.1f);
    ground.dx.set(20.0f, 0.0f, 0.0f);
    ground.dy.set(0.0f, 20.0f, 0.0f);
    ground.dz.set(0.0f, 0.0f, 0.2f);
    scene->addChild(builder->createBox(ground));

    vsg::GeometryInfo box;
    box.position.set(0.0f, 0.0f, 1.0f);
    box.dx.set(2.0f, 0.0f, 0.0f);
    box.dy.set(0.0f, 2.0f, 0.0f);
    box.dz.set(0.0f, 0.0f, 7.0f);
    scene->addChild(builder->createBox(box));

    auto ambient = vsg::AmbientLight::create();
    ambient->intensity = 0.05f;
    scene->addChild(ambient);

    // spot light placed by a transform, above and to the side of the box, pointing down
    auto spot = vsg::SpotLight::create();
    spot->position.set(0.0, 0.0, 0.0);
    spot->direction.set(0.0, 0.0, -1.0);
    spot->innerAngle = vsg::radians(30.0);
    spot->outerAngle = vsg::radians(45.0);
    spot->intensity = 100.0f;
    spot->shadowSettings = vsg::HardShadows::create(1);
    if (radius > 0.0)
    {
        // radius is the size of the light source, it sets the width of the PCSS penumbra
        spot->radius = radius;
        spot->shadowSettings = vsg::PercentageCloserSoftShadows::create(1);
    }
    auto transform = vsg::MatrixTransform::create(vsg::translate(2.0, -1.0, 8.0));
    transform->addChild(spot);
    scene->addChild(transform);

    return scene;
}

vsg::ref_ptr<vsg::Node> createTransformScene(bool pbr, const std::string& lightCase)
{
    auto builder = vsg::Builder::create();

    if (pbr)
    {
        auto shaderSet = vsg::createPhysicsBasedRenderingShaderSet();
        shaderSet->defaultShaderHints = vsg::ShaderCompileSettings::create();
        shaderSet->defaultShaderHints->defines.insert("VSG_SHADOWS_HARD");

        builder->shaderSet = shaderSet;
    }

    auto scene = vsg::Group::create();

    // ground and a box, both PBR
    vsg::GeometryInfo ground;
    ground.position.set(0.0f, 0.0f, -0.1f);
    ground.dx.set(20.0f, 0.0f, 0.0f);
    ground.dy.set(0.0f, 20.0f, 0.0f);
    ground.dz.set(0.0f, 0.0f, 0.2f);
    scene->addChild(builder->createBox(ground));

    vsg::GeometryInfo box;
    box.position.set(0.0f, 0.0f, 1.0f);
    box.dx.set(2.0f, 0.0f, 0.0f);
    box.dy.set(0.0f, 2.0f, 0.0f);
    box.dz.set(0.0f, 0.0f, 7.0f);
    scene->addChild(builder->createBox(box));

    auto sun = vsg::DirectionalLight::create();
    sun->intensity = 2.0f;
    sun->shadowSettings = vsg::HardShadows::create(1);

    // the scene is Z-up: the light shines down and the transforms lift it above the ground
    const auto d = vsg::normalize(vsg::dvec3(-0.35, 0.45, -0.8));

    if (lightCase == "a")
    {
        // A) light at the root, direction in world space: correct shadow under the box
        sun->direction = d;
        scene->addChild(sun);
    }
    else if (lightCase == "b")
    {
        // B) light under a rotated transform, shining along its local -Z:
        //    the shadow is cast from the wrong, view dependent direction
        sun->direction = vsg::dvec3(0.0, 0.0, -1.0);
        auto transform = vsg::MatrixTransform::create(
            vsg::translate(0.0, 0.0, 20.0) * vsg::rotate(vsg::dquat(vsg::dvec3(0.0, 0.0, -1.0), d)));
        transform->addChild(sun);
        scene->addChild(transform);
    }
    else if (lightCase == "c")
    {
        // C) translation-only transform, direction in world space: correct again
        sun->direction = d;
        auto translated = vsg::MatrixTransform::create(vsg::translate(0.0, 0.0, 20.0));
        translated->addChild(sun);
        scene->addChild(translated);
    }
    else
    {
        std::cout << "unknown --case " << lightCase << ", expected a, b or c" << std::endl;
        return {};
    }

    return scene;
}

// Paged terrain with a spot light that is far away from the camera, see createPagedScene().
constexpr int numTiles = 32;
constexpr double tileSize = 100.0;

// Create the high resolution tiles and count them.
class TileReader : public vsg::Inherit<vsg::ReaderWriter, TileReader>
{
public:
    explicit TileReader(vsg::ref_ptr<vsg::Builder> in_builder) :
        builder(in_builder) {}

    vsg::ref_ptr<vsg::Node> createTile(int x, int y, const vsg::vec4& color) const
    {
        vsg::GeometryInfo tile;
        tile.position.set(static_cast<float>((x + 0.5 - numTiles / 2) * tileSize), static_cast<float>((y + 0.5 - numTiles / 2) * tileSize), -0.1f);
        tile.dx.set(static_cast<float>(tileSize), 0.0f, 0.0f);
        tile.dy.set(0.0f, static_cast<float>(tileSize), 0.0f);
        tile.dz.set(0.0f, 0.0f, 0.2f);
        tile.color = color;

        std::scoped_lock lock(mutex);
        return builder->createBox(tile);
    }

    vsg::ref_ptr<vsg::Object> read(const vsg::Path& filename, vsg::ref_ptr<const vsg::Options>) const override
    {
        int index = std::stoi(filename.string());
        ++numRead;
        return createTile(index % numTiles, index / numTiles, vsg::vec4(1.0f, 0.6f, 0.2f, 1.0f));
    }

    mutable std::atomic_int numRead{0};

protected:
    vsg::ref_ptr<vsg::Builder> builder;
    mutable std::mutex mutex;
};

// A 3.2km x 3.2km ground of PagedLOD tiles, seen from 300m above. The spot light in the middle of the ground is 500m
// away from the camera and shadows are limited to 60m, so there is nothing in view that the light could shadow. Only the
// tiles close to the camera are required in high resolution, the light should not change how many that are.
vsg::ref_ptr<vsg::Node> createPagedScene(bool shadows, vsg::ref_ptr<TileReader>& tileReader)
{
    tileReader = TileReader::create(vsg::Builder::create());

    auto options = vsg::Options::create();
    options->add(tileReader);

    auto scene = vsg::Group::create();
    for (int i = 0; i < numTiles * numTiles; ++i)
    {
        int x = i % numTiles;
        int y = i / numTiles;

        auto plod = vsg::PagedLOD::create();
        plod->bound.set((x + 0.5 - numTiles / 2) * tileSize, (y + 0.5 - numTiles / 2) * tileSize, 0.0, tileSize * 0.71);
        plod->children[0] = vsg::PagedLOD::Child{0.3, {}};
        plod->children[1] = vsg::PagedLOD::Child{0.0, tileReader->createTile(x, y, vsg::vec4(0.6f, 0.6f, 0.6f, 1.0f))};
        plod->filename = std::to_string(i);
        plod->options = options;
        scene->addChild(plod);
    }

    auto ambient = vsg::AmbientLight::create();
    ambient->intensity = 0.5f;
    scene->addChild(ambient);

    auto spot = vsg::SpotLight::create();
    spot->position.set(0.0, 0.0, 8.0);
    spot->direction.set(0.0, 0.0, -1.0);
    spot->innerAngle = vsg::radians(30.0);
    spot->outerAngle = vsg::radians(45.0);
    spot->intensity = 100.0f;
    if (shadows) spot->shadowSettings = vsg::HardShadows::create(1);
    scene->addChild(spot);

    return scene;
}

int main(int argc, char** argv)
{
    vsg::CommandLine arguments(&argc, argv);
    bool fix = arguments.read("--fix");
    double radius = arguments.value(0.0, "--radius");
    bool pbr = !arguments.read("--phong");

    std::string lightCase = "b";
    bool transform = arguments.read("--case", lightCase);

    bool paged = arguments.read("--paged");
    bool shadows = !arguments.read("--no-shadows");
    int numFrames = arguments.value(-1, "-f");

    vsg::ref_ptr<TileReader> tileReader;
    vsg::ref_ptr<vsg::Node> scene;
    if (paged)
    {
        scene = createPagedScene(shadows, tileReader);
    }
    else if (transform)
    {
        scene = createTransformScene(pbr, lightCase);
    }
    else
    {
        scene = createSpotLightScene(fix, pbr, radius);
    }

    if (!scene) return 1;

    auto window = vsg::Window::create(vsg::WindowTraits::create(1024, 768, "spot shadow"));
    auto lookAt = vsg::LookAt::create(vsg::dvec3(0.0, -14.0, 10.0), vsg::dvec3(0.0, 0.0, 0.0), vsg::dvec3(0.0, 0.0, 1.0));
    if (paged) lookAt->eye.set(0.0, -400.0, 300.0);
    // lower the camera so that the lit ground and the box are in view, but the light at 8m above the ground is not
    if (radius > 0.0) lookAt->eye.set(0.0, -14.0, 3.0);
    auto perspective = vsg::Perspective::create(45.0, 1024.0 / 768.0, 0.1, paged ? 2000.0 : 100.0);
    auto camera = vsg::Camera::create(perspective, lookAt, vsg::ViewportState::create(window->extent2D()));

    auto viewer = vsg::Viewer::create();
    viewer->addWindow(window);
    viewer->addEventHandlers({vsg::CloseHandler::create(viewer), vsg::Trackball::create(camera)});

    auto view = vsg::View::create(camera, scene);
    view->addChild(vsg::createHeadlight());
    if (paged) view->viewDependentState->maxShadowDistance = 60.0;
    viewer->assignRecordAndSubmitTaskAndPresentation({vsg::CommandGraph::create(window, vsg::RenderGraph::create(window, view))});
    viewer->compile();

    int numReported = -1;
    int numSpotLightsReported = -1;
    while (viewer->advanceToNextFrame() && (numFrames < 0 || (numFrames--) > 0))
    {
        if (paged && viewer->getFrameStamp()->frameCount % 100 == 0 && numReported != tileReader->numRead)
        {
            numReported = tileReader->numRead;
            std::cout << "high resolution tiles read: " << numReported << " of " << numTiles * numTiles << std::endl;
        }

        viewer->handleEvents();
        viewer->update();
        viewer->recordAndSubmit();
        viewer->present();

        int numSpotLights = static_cast<int>(view->viewDependentState->spotLights.size());
        if (numSpotLights != numSpotLightsReported)
        {
            numSpotLightsReported = numSpotLights;
            std::cout << "spot lights passed to the GPU: " << numSpotLights << std::endl;
        }
    }
    return 0;
}
