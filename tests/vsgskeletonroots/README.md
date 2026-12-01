# vsgskeletonroots

Generates a glTF model with one skinned mesh of two columns, each of them moved by its own tree of three joints, and loads it with the assimp and gltf readers of vsgXchange. The skin has no `skeleton` property. The clip bends the second joint of both trees. With the assimp reader the model is also loaded with an animated empty node that isn't part of the skeleton.

    vsgskeletonroots               # print the result of the check and show the models
    vsgskeletonroots --no-window   # only print the result of the check

The test applies the clip, prints how far the joint matrices move the vertices of each tree, and returns 1 if any of the trees didn't move.

In the window both columns of every model should bend: red is the assimp reader, orange the assimp reader with the animated empty node, blue the gltf reader.

Other options: `-f <numFrames>` (-1 by default, to run until the window is closed) and the standard window options.
