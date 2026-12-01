# vsgskinnedmeshes

Generates a glTF model with two skinned meshes that share one skeleton of three joints, and loads it with the assimp reader of vsgXchange. The skin of the red mesh lists the joints as `[0, 1, 2]`, the skin of the blue mesh as `[2, 1, 0]`.

    vsgskinnedmeshes               # print the result of the check and show the model
    vsgskinnedmeshes --no-window   # only print the result of the check

The bind pose of the model is its rest pose, so skinning shouldn't move any vertex before an animation is played. The test prints how far the joint matrices move the vertices of each mesh, and returns 1 if any of them moved.

In the window the meshes should be unbroken columns of the same height, both bending in the same direction at one third of their height.

Other options: `-f <numFrames>` (-1 by default, to run until the window is closed) and the standard window options.
