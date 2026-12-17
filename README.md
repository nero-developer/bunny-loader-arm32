<h1 align="center">Bunny Loader ARM32</h1>

<p align="center"><strong>An unofficial port for 32-bit Android devices</strong><br>
Based on <a href="https://github.com/JonataOliveiraa/Bunny-Loader">Bunny Loader</a> by JonataOliveiraa and contributors.</p>

<p align="center">
  <img alt="Android ARMv7" src="https://img.shields.io/badge/Android-armeabi--v7a-3DDC84?logo=android">
  <img alt="C# and .NET 10" src="https://img.shields.io/badge/C%23-.NET%2010-512BD4?logo=dotnet">
  <img alt="Source only" src="https://img.shields.io/badge/status-source%20only-d89b34">
  <a href="LICENSE.md"><img alt="License" src="https://img.shields.io/badge/license-PolyForm%20Noncommercial-596982"></a>
</p>

<p align="center">
  <a href="#compatibility">Compatibility</a> ·
  <a href="#build-locally">Build locally</a> ·
  <a href="docs/ARM32-Sodium.md">ARM32 Sodium</a> ·
  <a href="docs/resource-packs-steam-subpacks.md">Steam Workshop</a> ·
  <a href="docs/armv7-hook-coverage.md">Hook coverage</a> ·
  <a href="CHANGELOG.md">Changelog</a> ·
  <a href="https://github.com/nero-developer/bunny-loader-arm32/releases">Releases</a>
</p>

> [!IMPORTANT]
> **No APK is available yet.** This repository tracks development of the ARMv7 port. The first APK will appear on the Releases page when the port is ready. You need your own copy of Terraria Mobile.

## Compatibility

The goal is to run the same C# mods as the upstream loader on devices with a 32-bit Android runtime. The Galaxy A13 is the primary device used during development.

| Area | Current status |
| --- | --- |
| Launcher | Keeps tabs alive and reuses catalog data while scrolling. |
| [ARM32 Sodium](docs/ARM32-Sodium.md) | Preinstalled performance mod. Enable it in Packages and restart the launcher to access Turbo and FPS Break. |
| Runtime | Generates ARMv7 call frames for pointers, numeric arguments and value types. |
| NPCs | Town attacks include cooldown, delay, shot intervals, gravity, spread and melee dimensions. Scaling and loot hooks are also present. |
| Drawing | Native stages cover world items, inventory icons and town attack sprites. See [fallback behavior](CHANGELOG.md#compatibility-and-fallback-behavior). |
| Resource packs | Includes the Steam Workshop importer, subpack selection and XNB conversion. |

### Mod reports

These reports apply to an **earlier local build**. They are not compatibility guarantees for the latest commit.

| Mod | Report |
| --- | --- |
| Improved Movement | Reported working |
| Lights and Shadows | Reported working |
| Homeward Journey | NPC loot error reported. The revised hook is unverified. |
| Boss Cursor | The game opened. The off-screen boss indicator is unconfirmed. |

When [reporting an issue](https://github.com/nero-developer/bunny-loader-arm32/issues), include your Android version, CPU architecture, game build, mod version and the first relevant error. Remove private information from logs.

## Build locally

Use JDK 17, Android SDK 34, NDK 30.0.16248370 and the [.NET SDK pinned by the project](global.json). Set the Android SDK path in `local.properties`. Keep all game files from the same build.

| Local path | Contents |
| --- | --- |
| `app/src/main/jniLibs/armeabi-v7a/` | ARMv7 libraries including libmain.so, libunity.so, libil2cpp.so and libGNS_Wrapper.so |
| `terraria1456_assets/src/main/assets/` | Game data including bin/Data/Managed/Metadata/global-metadata.dat |
| `refs/DummyDll/` | ARM32 references including Assembly-CSharp.dll |
| `app/libs/unity-classes.jar` | Matching Unity Java classes |
| `keystore.properties` | Local release signing settings for storeFile, storePassword, keyAlias and keyPassword |

In PowerShell, run the following from the repository root. The ARM32 flag selects four-byte pointers for the C# generator.

```powershell
.\gradlew.bat :app:assembleRelease "-Pbl.arm32Only=true" --max-workers=1 --no-parallel
```

Keep signing keys, game assets, dumps and proprietary libraries out of Git.

## Credits and license

- [Bunny Loader](https://github.com/JonataOliveiraa/Bunny-Loader) by JonataOliveiraa and contributors
- [Steam resource packs](https://github.com/JonataOliveiraa/Bunny-Loader/pull/16) by MantovaniDevTrue
- ARMv7 adaptation by [nero-developer](https://github.com/nero-developer)

This is an independent, noncommercial project. Read the [license](LICENSE.md), [third-party notices](THIRD_PARTY_NOTICES.md) and [trademark policy](TRADEMARKS.md). A distributed build requires its own name, artwork and application ID under the upstream policy unless separate permission applies.
