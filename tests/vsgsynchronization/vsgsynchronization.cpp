#include <vsg/all.h>

#include <iostream>

// Test of the synchronization between consecutive frames, for running with Vulkan synchronization validation enabled.
//
// Two things are shared by the frames in flight and so need to be synchronized by the VSG:
//   1. the buffers that vsg::TransferTask copies dynamic data into, once per frame
//   2. the multisampled depth attachment of the window's Framebuffers
//
// See README.md for how to run the test.

int main(int argc, char** argv)
{
    try
    {
        vsg::CommandLine arguments(&argc, argv);

        auto windowTraits = vsg::WindowTraits::create(arguments);
        windowTraits->windowTitle = "vsgsynchronization";
        if (!arguments.read("--no-msaa") && windowTraits->samples == VK_SAMPLE_COUNT_1_BIT) windowTraits->samples = VK_SAMPLE_COUNT_4_BIT;

        auto numFrames = arguments.value(300, "-f");

        // early transfer : update the instance positions each frame, copied before the record traversal
        bool dynamicPositions = !arguments.read("--static");

        // late transfer : rotate a light each frame, its data is updated by the record traversal and copied after it
        bool dynamicLight = !arguments.read("--no-light");

        if (arguments.errors()) return arguments.writeErrorMessages(std::cerr);

        auto positions = vsg::vec3Array::create(64);
        if (dynamicPositions) positions->properties.dataVariance = vsg::DYNAMIC_DATA;

        auto updatePositions = [&](double time) {
            for (size_t i = 0; i < positions->size(); ++i)
            {
                float phase = static_cast<float>(time) + static_cast<float>(i);
                positions->set(i, vsg::vec3(static_cast<float>(i % 8) * 2.0f, static_cast<float>(i / 8) * 2.0f, std::sin(phase)));
            }
            positions->dirty();
        };

        updatePositions(0.0);

        vsg::StateInfo stateInfo;
        stateInfo.instance_positions_vec3 = true;

        vsg::GeometryInfo geometryInfo;
        geometryInfo.positions = positions;

        auto builder = vsg::Builder::create();
        auto scene = vsg::Group::create();
        scene->addChild(builder->createBox(geometryInfo, stateInfo));

        auto light = vsg::DirectionalLight::create();
        if (dynamicLight) scene->addChild(light);

        auto viewer = vsg::Viewer::create();
        auto window = vsg::Window::create(windowTraits);
        if (!window)
        {
            std::cout << "Could not create window." << std::endl;
            return 1;
        }

        viewer->addWindow(window);
        viewer->addEventHandler(vsg::CloseHandler::create(viewer));

        auto lookAt = vsg::LookAt::create(vsg::dvec3(7.0, -18.0, 14.0), vsg::dvec3(7.0, 7.0, 0.0), vsg::dvec3(0.0, 0.0, 1.0));
        auto perspective = vsg::Perspective::create(45.0, static_cast<double>(window->extent2D().width) / static_cast<double>(window->extent2D().height), 1.0, 100.0);
        auto camera = vsg::Camera::create(perspective, lookAt, vsg::ViewportState::create(window->extent2D()));

        auto commandGraph = vsg::createCommandGraphForView(window, camera, scene, VK_SUBPASS_CONTENTS_INLINE, false);
        viewer->assignRecordAndSubmitTaskAndPresentation({commandGraph});

        viewer->compile();

        std::cout << "samples = " << window->framebufferSamples() 
                  << ", dynamic positions = " << dynamicPositions << ", dynamic light = " << dynamicLight << std::endl;

        while (viewer->advanceToNextFrame() && (numFrames < 0 || (numFrames--) > 0))
        {
            viewer->handleEvents();

            double time = viewer->getFrameStamp()->simulationTime;
            if (dynamicPositions) updatePositions(time);
            if (dynamicLight) light->direction.set(std::cos(time), std::sin(time), -1.0);

            viewer->update();
            viewer->recordAndSubmit();
            viewer->present();
        }
    }
    catch (const vsg::Exception& ve)
    {
        std::cerr << "[Exception] - " << ve.message << " result = " << ve.result << std::endl;
        return 1;
    }

    return 0;
}
