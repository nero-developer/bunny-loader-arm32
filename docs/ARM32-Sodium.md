# ARM32 Sodium

ARM32 Sodium is a built-in performance module for 32-bit Android builds of Bunny Loader. It is loaded only on ARMv7 devices and does not change Terraria's simulation or multiplayer protocol.

## What it does

- Uses a reduced render surface to lower GPU work on devices such as the Galaxy A13.
- Keeps Android launcher and game touch coordinates aligned with the scaled Unity surface.
- Offers Turbo mode for a more aggressive render scale.
- Requests a 120 FPS target from Unity when FPS Break is enabled. The display may still present at 60 Hz.
- Keeps the module out of the downloadable mod catalog.

## Observed test

On the Galaxy A13 test device, Lights and Shadows measured 41.5 FPS while standing and 39.0 FPS while moving with a 1204x540 render surface. Split measured 31.7 FPS during a heavier world scene. These are device measurements, not guarantees for every mod or world.

![Test screen](screenshots/sodium-test.png)

## Icon reference

![Pixel art icon reference](ARM32-Sodium-icon-reference.png)

The reference uses a CPU, sword, and cyan motion trails with hard pixel edges. Zayah can replace it with the final sprite while keeping the silhouette and small-size readability.
