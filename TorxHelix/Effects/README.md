# Particle authoring

The simulator in [bake.mjs](bake.mjs) uses [three.quarks](https://github.com/Alchemist0823/three.quarks) 0.18.0 with Three.js 0.188.0. Its batched renderer updates three particle systems at 120 Hz. A seeded random source makes the output repeatable.

| System | Paths | Use |
| --- | ---: | --- |
| Cone with gravity and drag | 48 | Rail, impact and charged bar sparks |
| Broad cone with gravity and a speed limit | 36 | Falling hot fragments at server vents |
| Rectangle with noise and lift | 44 | Drifting cool droplets |

The game already includes the simulated paths in [HelixQuarks.inl](../Source/TorxHelix/HelixQuarks.inl). The native renderer interpolates them in metres, places the emitters on the spiral and controls the colour, duration, density and ribbon width in [HelixParticles.h](../Source/TorxHelix/HelixParticles.h). The path data is shared by Windows and Unreal. Playing needs no JavaScript runtime or network access.

To change the simulation, run the following from this directory with Node and pnpm available, then rebuild the game.

```sh
pnpm install --frozen-lockfile --ignore-scripts
node bake.mjs
```

The bake accepts an optional output filename for comparison. If you change path counts, update the indices in HelixParticles.h. MIT notices for three.quarks, quarks.core and Three.js are included here.
