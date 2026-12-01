# vsgsynchronization

Renders a multisampled window with instance positions and a light that change every frame, so that each frame copies dynamic data before and after the record traversal, and writes to the depth attachment it shares with the previous frame. It is intended to be run with Vulkan synchronization validation enabled:

    export VK_INSTANCE_LAYERS=VK_LAYER_KHRONOS_validation
    export VK_LAYER_VALIDATE_SYNC=1 VK_KHRONOS_VALIDATION_VALIDATE_SYNC=1
    export VK_LAYER_ENABLE_MESSAGE_LIMIT=false VK_KHRONOS_VALIDATION_ENABLE_MESSAGE_LIMIT=false
    vsgsynchronization 2>&1 | grep -c "hazard detected"

The standard `-d --sync` options only enable synchronization validation when the `VK_LAYER_KHRONOS_synchronization2` layer is installed, the environment variables above don't need it.

Each source of dynamic data and the multisampled depth buffer can be tested on their own:

    vsgsynchronization --no-msaa --no-light    # early transfer of dynamic data
    vsgsynchronization --no-msaa --static      # late transfer of dynamic data
    vsgsynchronization --static --no-light     # multisampled depth attachment
    vsgsynchronization --no-msaa --static --no-light    # none of the above

Other options: `-f <numFrames>` (300 by default, -1 to run until the window is closed) and the standard window options such as `--samples <count>` and `--IMMEDIATE`.
