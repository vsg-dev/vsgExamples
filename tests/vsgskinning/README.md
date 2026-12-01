# vsgskinning

Shows a skinned model with its skeleton drawn on top, to check what the readers of vsgXchange set up for skinning. A glTF model is loaded twice and shown side by side: the assimp reader on the left, the gltf reader on the right. Other models are only loaded with the assimp reader.

    vsgskinning model.glb
    vsgskinning model.glb --reader assimp   # only one reader, the option can be repeated

How to read it:

- the bones are drawn where the animated scene graph places the joints. A mesh that isn't on its bones has wrong `JointSampler::offsetMatrices`.
- green bones are updated by a `JointSampler`, red ones aren't reached from any `JointSampler::subgraph` so their meshes don't follow the animation. The counts are printed for each reader.

Models that show problems with the assimp reader of vsgXchange ca98e6c:

| model | problem |
|---|---|
| [YetiSmall.glb](https://github.com/BabylonJS/Assets/blob/master/meshes/YetiSmall.glb) (needs Draco) | the meshes have different bones, 33 of 67 offset matrices are wrong |
| [Soldier.glb](https://github.com/mrdoob/three.js/blob/dev/examples/models/gltf/Soldier.glb) | the same, 2 of 49 offset matrices are wrong, use `--reader assimp` |
| [CarbonFrameBike.glb](https://github.com/mrdoob/three.js/blob/dev/examples/models/gltf/CarbonFrameBike.glb) (needs Draco) | four skeletons, only 18 of 55 joints are updated |

The bike also has meshes without bones. The assimp reader sets up skinning for all the materials of a scene that has bones, so these meshes get a pipeline that expects joint vertex arrays (VUID-VkGraphicsPipelineCreateInfo-Input-07904), on some drivers nothing is drawn. The counts are printed anyway.

Other options: `--time <seconds>` (show this moment of the animation), `--no-skeleton`, `--from <x> <y> <z>` (direction the models are seen from), `--zoom <factor>`, `-f <numFrames>` (-1 by default, to run until the window is closed) and the standard window options.
