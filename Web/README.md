# TORX Helix Run for the web

[Build 09](game/README.md) adds the Windows soundtrack, spatial effects, adjustable audio mix and batched arena vapor to the Phase 6 visuals. Run the game from this branch with Node 24.

```sh
cd Web/game
npm ci --ignore-scripts
npm test
npm run dev
```

For a production build run `npm run build` and serve `dist/` at the web root. Deployment settings stay with the private playtest. The desktop and Unreal projects are separate.

## Original toolkit setup

The following notes describe the pre-development toolkit at the root of Web. They are retained for dependency provenance and toolkit tests.

## Reproduce the verified offline installation

From Web, with Node 24 (tested v24.24.0) and npm 11 (tested 11.21.3):
```sh
npm ci --offline --ignore-scripts --no-audit --no-fund
npm ls --depth=0
npm run test:toolkit
node --check .agents/skills/web-game-playtest/scripts/playtest.mjs
node .agents/skills/web-game-playtest/scripts/playtest.mjs --help
```
ZzFX v1.4.1 is an offline local dependency. Its readable JS and MIT license are unchanged; local package metadata is TORX-authored for Node ESM compatibility. No upstream installer or lifecycle hooks were run. ZzFX creates AudioContext on import: lazily import after user interaction and route generated buffers through TORX's central Web Audio mixer. Bound duration/gain, precache short original SFX, keep original music/audio. No ZzFX music generation. Tests mock AudioContext and verify sample synthesis, not device playback.

## Selective skills
Eight complete directories under .agents/skills: threejs-scene-setup, threejs-gltf-loading, threejs-materials-lighting, web-game-playtest, camera-systems, input-systems, performance-optimization, game-feel. References and examples retained unmodified with Apache-2.0 LICENSE and NOTICE. Use selectively via AGENTS.md. No router, bulk npx installer or global install. Upstream documentation commands and CDN examples are not authorization. Godot frame-stats example is reference only. Reviewed browser playtest script: JSON plans, trusted loopback/standalone HTML targets, fresh context, new output directory, screenshots and reports; loopback builds can still request remote resources. Run only trusted local games without personal sessions and pin Playwright first. Not a production dependency. No actual browser playtest yet.

## Upstream audit and pins
- [KilledByAPixel/ZzFX](https://github.com/KilledByAPixel/ZzFX/tree/7e0cd48da2c1cb6b16b4a7ad7e87bf3f0cf321b8) — `7e0cd48da2c1cb6b16b4a7ad7e87bf3f0cf321b8`
- [gamedev-skills/awesome-gamedev-agent-skills](https://github.com/gamedev-skills/awesome-gamedev-agent-skills/tree/07bce98d05ba2a91b191a1e5fc543d9ea53dc6d1) — `07bce98d05ba2a91b191a1e5fc543d9ea53dc6d1`
- [0x0funky/agent-sprite-forge](https://github.com/0x0funky/agent-sprite-forge/tree/b04eff2879d7197150dc0cc62ced638d3f0ddeb8) — `b04eff2879d7197150dc0cc62ced638d3f0ddeb8`
- [microsoft/TRELLIS](https://github.com/microsoft/TRELLIS/tree/193e0502b5cb3eb5997ec457d5340e95d09b158e) — `193e0502b5cb3eb5997ec457d5340e95d09b158e`
- [playcanvas/engine](https://github.com/playcanvas/engine/tree/c76b6ff5c608484d46be0047803697ef97634b68) — `c76b6ff5c608484d46be0047803697ef97634b68`
See third-party/upstream-lock.json for each copied file's original commit, path, Git blob and SHA-256. All 23 copied files matched upstream Git blob hashes locally. This is a targeted review of code being included, installer entrypoints and licenses, not a complete security audit of every external repository or legal audit of all model/asset rights.

### ZzFX — MIT, installed
Read source, package metadata and license. No dependencies or install hooks. Local npm dependency pinned by committed source, manifest and lockfile.

### Agent Sprite Forge — MIT, optional, not installed
Useful for original HUD icons, portraits, badges and 2D particle textures, not existing rigs. Reviewed LICENSE, THIRD_PARTY_NOTICES.md, README, requirements.txt and tools/install_skills.py. Installer backs up and replaces selected skills, potentially in global agent directories; dependency requirements are minimum versions. If needed later, isolate checkout/venv, pin versions, audit selected scripts and gate paid service calls. HUNDRED BONES code/art is excluded from upstream license; optional pixelfx route has separate credits and font exclusions. Retain applicable output credits.

### Microsoft TRELLIS — MIT repository code, external only
Reviewed LICENSE, README and setup.sh. Upstream specifies Linux, NVIDIA >=16 GB VRAM and CUDA; setup uses conda/pip, unpinned installs/clones, compiled extensions and some sudo branches. Do not blindly execute. No models or GPU jobs launched. Future workflow: original concept image -> isolated TRELLIS environment (pin dependencies and model revisions, check weight/submodule licenses and costs) -> GLB -> Blender cleanup/retopology/UVs/compression/LODs -> validate GLB, scale, textures -> import approved asset and provenance. Prioritize machinery, Shifter and summit props over replacing rigs. Do not ship CUDA, models or weights in browser. No paid resources without approval.

### PlayCanvas — MIT, reference only
Reviewed LICENSE and package.json: full competing engine with scripts/build dependencies. Study rendering ideas only; do not install, copy assets or embed engine. Three.js remains primary renderer.

## Verification performed
- Offline npm install and npm ci: exactly one local dependency zzfx@1.4.1.
- Three Node tests passed: imports, deterministic non-silent finite sample generation, precache.
- Browser runner syntax and --help passed; no browser driver installed/launched.
- No third-party install scripts, global installs or paid GPU calls.
- Three.js r188, Three.quarks, Vite, TypeScript and Playwright are planned, not installed on this toolkit-only milestone; browser audio, rendering, touch and gameplay untested.
