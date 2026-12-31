# TORX Helix Run · Web Build 09

This is the private web edition. The Windows and Unreal project in TorX Sys is separate. Run npm ci --ignore-scripts, npm test, and npm run build with Node 22.12+ or 24. Serve dist over HTTP or HTTPS. Three.js 0.188.0, Vite 7.3.8 and vendored ZzFX 1.4.1 are pinned.

The Deck, Rack and Vault JPGs in public/arena come from TorX Sys/Mobile/assets. Mobile/prepare_assets.py in the Windows checkout converts Art PNGs to these JPEGs. The web rigs use the Build 02 optimized export of the native art at 315adbc. Indexed triangle positions for all three primitives on all five runners matched TorxHelix/Rigs on the laptop to within 0.000001. These web GLBs keep the six face morphs and use the gameplay clock to compute root jump height. The separate Mobile GLBs lack those morphs and contain a baked jump. Substituting those directly would double the lift.

For asset regeneration, use native/rigs.py from the native directory with TORX_ART set to the full path to TorxHelix/SourceArt, plus g++, Python, NumPy and Pillow. This exporter crops the original face and suit sheets to used UV coordinates and adjusts UVs accordingly. Verify the capture data and header changes before regenerating.

Arena lighting, animated racks and service vehicles build on Mobile/game.mjs. Race anchors the rotating helix to the leader. The other modes keep the previous camera. Swipe up for amber, down for pink. A blue arc signals charge. Keyboard controls are Up or Space, Down and P or Esc. Knockout ends with one survivor. Solo has no rivals. In Practice you can continue after all rivals are out. All three end on your seventh hit.

Start, Restart and Resume attempt fullscreen by default. The pause menu has a fullscreen toggle where supported. If refused, the race continues in the visible viewport. On iPhone, open in Safari, select Share and Add to Home Screen, enable Open as Web App, then launch the icon. Private access still requires sign-in and an internet connection. Test rotation, the home indicator and notches on hardware. No offline cache is included.

## Phase 3 playtest

Race starts four runners at the bottom. First to the 1,500 m summit wins, with joint wins for simultaneous crossings. The speed ceiling is now 25.2 m/s, 50% above the previous 16.8 m/s ceiling, while the starting speed remains 6.2 m/s. Each clear gains 0.55 m. Missing a rod or Shifter costs 1.24 m. Race has no hit limit. Falling fully behind the left camera edge eliminates a runner. The cutoff follows the lane's projected position and stays consistent through rotation. If the player drops out, the attempt ends without declaring a winner. The final survivor still needs to cross the line.

Purple Shifters move vertically, then lock to amber or pink 0.48 s before the first arrival. Jump once for an amber Rift. Jump twice for a cyan Double Rift, with the second input in midair. Missing either gap costs three spaces (3.72 m) and counts as one miss. The runner falls and flashes back onto solid deck after at least 0.58 s. Other runners continue. Practice brings the three hazards forward to obstacles 2, 4 and 6. In the other modes they first appear at 5, 7 and 10.

## Phase 4 playtest

Race smooths changes in the leader's gap. The last third builds up the rail lighting, longer streaks, and sparks as the pack approaches the summit beacon. Rifts, boosts, and impacts have local effects. The operating system's reduced-motion setting softens the animated lighting and disables camera shake. On touch devices the render resolution adapts to sustained frame times while the HUD stays at native resolution.

## Phase 5 playtest

Race uses a critically damped camera for both gains and setbacks. Forward movement still follows the course clock. The camera gives trailing runners room near the edge and stays level during impacts. The 1,500 m distance, speed curve, hazards, hit penalties, and elimination rules are unchanged.

The last 250 m add a Sprint indicator and gold and cyan speed lines at the edges. The checkered summit stops the race clock on crossing, then plays a 0.7 second spark burst before showing the time, clears, and best streak. Reduced motion skips the speed lines and burst.

On touch devices, all four modes use alternate triangle indices for active play. The selector and desktop keep full detail. The default four runners use 43,785 triangles on touch instead of 218,920. Run `node native/lod.mjs` from the project root after replacing the GLBs, then run `npm test`. The generator uses the simplifier supplied with the pinned Three.js package. The .lod files contain indices only. Missing files fall back to the full rigs. Audio buffers are prepared during countdown, and drawing buffer changes are applied before rendering.

For phone QA, start Race, test a hit while leading, a Rift return, and a close chase. Pause and rotate, then resume. Look for a clear view of the next obstacle through the sprint, the summit time, and a clean countdown on restart. Repeat with reduced motion. Desktop touch emulation cannot measure phone GPU load or sustained thermal performance.

## Phase 6 playtest

The wet steel deck uses the original Deck and Vault textures, with a view-dependent reflection approximation and local light from the nearest bars. Cyan and amber LED strips follow both edges and stop at Rifts. The shaft adds service lights, structural bracing, vapor and bursts of sparks from rotating cabinet seams. Charged rods and scanning Shifters share a procedural arc texture. Lane arrows on Shifters stay hidden until lock. Landscape action prompts sit below the runners.

Selection uses the neutral face images already embedded in the five GLBs. The 3D menu preview has a calmer expression, softer lighting and a more frontal camera. A small circular filter smooths the run loop on load. The new stride cadence, hip sway and shoulder motion are visual only. Race speed, input timing, physics, camera tracking and mobile mesh detail are unchanged.

On phones, check whether the sparks and arcs stay legible at top speed, including while several runners are still on screen. Check animation after repeated restarts. Reduced motion freezes the arc pattern, removes server sparks and holds ambient light effects steady.

## Build 09 audio

Open the speaker on the start menu to preview the soundtrack and change Master, Music, Effects and Cues. During a run, Pause → Audio keeps the game silent while adjusting the levels. M toggles mute. The browser saves the settings locally when storage is available. Returning to the menu stops the mix. Restart continues the song so short attempts do not repeat the intro.

The Windows recordings supply all music and effects. Run `node native/audio.mjs` with TORX_ART set to the native SourceArt folder and FFMPEG pointing to the FFmpeg executable to rebuild the audio assets. The script packs 34 mono clips into two padded PCM banks, copies two seamless stereo loops, and converts SFX_32.ogg to a streaming MP3. ZzFX remains vendored but is no longer loaded. The game can start without waiting for downloads. On slow connections the first sounds may arrive late.

The mixer lowers the music for warnings and hits. Rival impacts follow relative position, server arcs follow the visible spark bursts, and boot timing follows the animation clock. Warning cues bypass the short room reflections. The final 250 m raise the air and music levels. The output curve rounds loud peaks above 0.75 amplitude. The arena now draws the vapor plumes in one batch.

For phone QA, try a fresh load, a charged rod, a Double Rift and a sprint finish. Check the cues with the phone speaker and headphones, then pause, switch apps and resume. Verify that restarting does not double the music.

Multiplayer and XR remain outside this build.
