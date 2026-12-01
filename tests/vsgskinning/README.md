# vsgskinning

Shows problems of the vsgXchange readers with skinned models, side by side with how the model should look. The skeletons are drawn on top:

- the bones are drawn where the animated scene graph places the joints. A mesh that isn't on its bones is skinned with the wrong matrices.
- green bones are updated by a `JointSampler`, red ones aren't reached from any `JointSampler::subgraph` so their meshes don't follow the animation. The counts are printed for each view.

## Real models

    vsgskinning YetiSmall.glb                # assimp reader
    vsgskinning Soldier.glb --reader gltf

The left view shows the file as the reader loads it. For the right view the test splits a .glb file into files with the meshes of one skin each, and one with the meshes without a skin, and loads these with the same reader. They don't have the problems below, so this is how the model should look. When the reader is fixed both views show the same model. `--no-split` only shows the file, as it is for other formats.

| model | reader | problem | pull request |
|---|---|---|---|
| [YetiSmall.glb](https://github.com/BabylonJS/Assets/blob/master/meshes/YetiSmall.glb) (Draco) | assimp | the meshes have different bones, 33 of 67 offset matrices are wrong | vsgXchange#266 |
| [Soldier.glb](https://github.com/mrdoob/three.js/blob/dev/examples/models/gltf/Soldier.glb) | assimp | the same, 2 of 49 offset matrices are wrong | vsgXchange#266 |
| [CarbonFrameBike.glb](https://github.com/mrdoob/three.js/blob/dev/examples/models/gltf/CarbonFrameBike.glb) (Draco), try `--time 0.05 --from 0.2 -1 0.1` | assimp | four skeletons, only 18 of 55 joints are updated and two hoses lie on the floor, needs #268 to be drawn and #266 for the offset matrices | vsgXchange#267 |
| [ScatterAnemone.glb](https://github.com/KhronosGroup/glTF-Sample-Assets/tree/main/Models/ScatterAnemone) | assimp | meshes without bones get a pipeline that needs joint arrays, nothing is drawn (VUID-VkGraphicsPipelineCreateInfo-Input-07904). Also needs #266 | vsgXchange#268 |
| Soldier.glb | gltf | two skins share joints, crashes | vsgXchange#269 |
| [RecursiveSkeletons.glb](https://github.com/KhronosGroup/glTF-Sample-Assets/tree/main/Models/RecursiveSkeletons) | gltf | the same, and the skins share their mesh and material. The nested skeletons are wrong in both views | vsgXchange#268, vsgXchange#269 |

The models marked with Draco need assimp built with Draco.

### What to look for

Red marks the problem in the left view, green the same place in the right view. The captures are brightened and cropped.

1. YetiSmall: the skeleton stands upright, but the head and body fall over and an arm is stretched into strips. All bones are green: the joints are animated, the meshes use the wrong ones.
2. Soldier: a long flap is stretched down from the back, and gear has moved down to the knee.
3. ScatterAnemone: the lower edge is torn off the rock and leaves a hole. Captured with vsgXchange#268, nothing is drawn without it.
4. CarbonFrameBike: the bones at the handlebar and the rear wheel are red, they aren't animated. Their hoses lie on the floor instead, see the close-ups. Captured with vsgXchange#268, nothing is drawn without it.
5. RecursiveSkeletons: almost only the bones are drawn. The right view has the meshes, but its nested skeletons are still wrong.

![left: problem, right: expected](vsgskinning.jpg)

## Generated models

    vsgskinning --case different-bones

These need no files and have one problem each.

| case | reader | model | pull request |
|---|---|---|---|
| `different-bones` | assimp | two meshes with their joints in a different order | vsgXchange#266 |
| `several-roots` | assimp | one skin with two trees of joints | vsgXchange#267 |
| `rigid-mesh` | assimp | a mesh without joints in a model that has joints | vsgXchange#268 |
| `shared-joints` | gltf | two skins that share joints but number them differently | vsgXchange#269 |

## Other options

`--reader <assimp|gltf>`, `--time <seconds>` (show this moment of the animation), `--no-skeleton`, `--from <x> <y> <z>` (direction the models are seen from), `--zoom <factor>`, `-f <numFrames>` (-1 by default, to run until the window is closed) and the standard window options.
