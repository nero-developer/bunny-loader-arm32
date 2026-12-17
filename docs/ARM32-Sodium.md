# ARM32 Sodium

<img src="../app/src/main/assets/mods/arm32-sodium/icon.png" width="108" alt="A white rabbit holding a cyan processor">

ARM32 Sodium comes preinstalled on ARMv7. Open **Packages → Mods → ARM32 Sodium** to see its description and screenshots. Enable it and choose **Restart**. The **Settings** tab now contains Turbo and FPS Break. Launch the game again after changing either setting.

## Choosing a setting

| Mode | What changes |
| --- | --- |
| Disabled | Unity uses the original resolution. |
| Standard | Render at 75% of the original width and height. |
| Turbo | Render at 50% on each axis. Small text can look softer. |
| FPS Break | Request 120 FPS from Unity when the game requests 60. A 60 Hz panel can show at most 60 distinct frames per second. |

The short side stays at or above 480 pixels when the display allows it. The mod scales touch coordinates to match the game surface. The host does not need the package.

## Galaxy A13 measurements

Short Android SurfaceFlinger samples in the same small single-player world on build 20 gave the following results. World time and NPC positions varied between runs.

| Mode | Render surface | Presented FPS |
| --- | --- | ---: |
| Standard | 1806 × 810 | 52.3 |
| Turbo | 1204 × 540 | 53.4 |
| Turbo and FPS Break | 1204 × 540 | 59.2 |

Earlier runs with Lights and Shadows measured 41.5 FPS standing still and 39.0 FPS moving at 1204 × 540. A heavier Split scene reached 31.7 FPS. [Earlier test capture](screenshots/sodium-test.png).

![Turbo in a local world](../app/src/main/assets/mods/arm32-sodium/thumbnails/01-turbo.png)
![The item browser with Turbo enabled](../app/src/main/assets/mods/arm32-sodium/thumbnails/02-item-menu.png)

## How it loads

The launcher copies the [package](../app/src/main/assets/mods/arm32-sodium) to `bunny_packs` and stores its enabled state under its UID. Upgrades retain the old switch setting. The mod uses a client-side entry point built into the APK because frame pacing must be configured before Unity starts. The package has no C# DLL to send to another player.
