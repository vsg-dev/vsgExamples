#include <vsg/all.h>

#ifdef vsgXchange_FOUND
#    include <vsgXchange/all.h>
#endif

int main(int argc, char** argv)
{
    // set up defaults and read command line arguments to override them
    vsg::CommandLine arguments(&argc, argv);

    // set up vsg::Options to pass in filepaths, ReaderWriters and other IO related options to use when reading and writing files.
    auto options = vsg::Options::create();
    options->sharedObjects = vsg::SharedObjects::create();
    options->fileCache = vsg::getEnv("VSG_FILE_CACHE");
    options->paths = vsg::getEnvPaths("VSG_FILE_PATH");

    #ifdef vsgXchange_all
    // add vsgXchange's support for reading and writing 3rd party file formats
    options->add(vsgXchange::all::create());
    #endif

    options->readOptions(arguments);

    auto objects = vsg::Objects::create();

    for (int i = 1; i < argc; ++i)
    {
        vsg::Path filename = arguments[i];
        if (auto object = vsg::read(filename, options))
        {
            objects->addChild(object);
        }
    }

    if (objects->children.empty()) return 0;

    struct Print : public vsg::ConstVisitor
    {
        Print()
        {
            auto logger = vsg::StdLogger::create();
            logger->infoPrefix = "";

            output.logger = logger;
        }

        vsg::LogOutput output;

        void apply(const vsg::Object& object) override
        {
            output.enter(object.className(), " ", &object, " {");
            object.traverse(*this);
            output.leave();
        }

        void apply(const vsg::AnimationSampler& sampler) override
        {
            output.enter(sampler.className(), " ", &sampler, " name = ", sampler.name," {");
            sampler.traverse(*this);
            output.leave();
        }

        void apply(const vsg::JointSampler& sampler) override
        {
            output.enter(sampler.className(), " ", &sampler, " name = ", sampler.name," jointMap = ", sampler.jointMap, " {");
            sampler.traverse(*this);
            output.leave();
        }

        void apply(const vsg::TransformSampler& sampler) override
        {
            output.enter(sampler.className(), " ", &sampler, " name = ", sampler.name," object = ", sampler.object, " {");
            sampler.traverse(*this);
            output.leave();
        }

        void apply(const vsg::Joint& joint) override
        {
            output.enter(joint.className(), " ", &joint, " name = ", joint.name,", index = ", joint.index, " {");
            joint.traverse(*this);
            output.leave();
        }
    } print;

    objects->accept(print);

    return 0;
}
