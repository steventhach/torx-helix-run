# Helix Run motion library

Each runner has three separate takes from the [CMU Graphics Lab Motion Capture Database](http://mocap.cs.cmu.edu/), downloaded in Bruce Hahne’s BVH conversion from [una-dinosauria/cmu-mocap](https://github.com/una-dinosauria/cmu-mocap). The numbers identify subject and trial. Several takes share a performer.

| Character | Run | Jump | Duck |
| --- | --- | --- | --- |
| Seven | 127_03 | 127_25 | 127_29 |
| GV | 127_06 | 127_26 | 127_30 |
| Goose-Black | 127_07 | 127_27 | 127_31 |
| jICE | 127_08 | 127_28 | 127_32 |
| xtina | 09_01 | 127_21 | 127_37 |

The jump for xtina is the airborne portion of Run Jump Stop Run. The others use Run Jump Over. All ducks come from Run Duck Underneath.

## Playback

In Windows, press C in the menu for a full-body preview or Z for a close-up. Use the left and right arrows to change runners. All three actions play in sequence. The desktop and Unreal sources use baked directions for the spine and limbs. They blend with leg IK, a shared clearance curve, action transitions and a held crouch. The original recordings include travel across the capture volume, so only relative movement is used. Each hit costs 1.24 metres for the rest of the round. The next crossing time includes every previous setback. A seated VR view stays stable.

The five GLB files in Rigs each contain the body rig, skin weights, face and suit textures and three in-place clips. The 15 body joints are joined by four additional cape controls on Goose-Black and four ponytail controls on jICE. The exports use keyed accessory motion. The running game simulates these accessories using pinned particles and distance constraints. It models the fitted suit using a spring lattice between the ribs and belt.

The six facial controls are eyeBlinkLeft, eyeBlinkRight, jawOpen, browDown, mouthSmile and eyeSquint. Each animation includes facial weights. The Windows and Unreal source use the same facial shapes with movement and impact-driven weights. The face is textured from each runner’s expression sheet. The eyes and lips are part of the face mesh. There is no independent gaze, dental rig or dialogue animation. Hands have shaped fingers with a single hand joint per side. Some sliding or intersections may remain, especially at the shoulders and cape.

## Rebuild

Run from the package root in an x64 Visual Studio developer shell with Python and NumPy. Run `python TorxHelix/Motion/bake.py` to rebuild the runtime header. Then create BuildWork if needed and run `python TorxHelix/Motion/rigs.py` to extract the bind meshes from the shared C++ source and export the GLBs. The latter script depends on the corresponding version of HelixPose.h.

## Credits

The data used in this project was obtained from mocap.cs.cmu.edu. The database was created with funding from NSF EIA-0196217. See [the original conversion notes](READMEFIRST.txt) for usage and credits.
