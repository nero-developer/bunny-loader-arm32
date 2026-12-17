# ARM32 structure proposal

This document describes a small, compatibility-first reorganization for the 32-bit port.

## Boundaries

- `app/src/main/kotlin/dev/bunnyloader` contains Android lifecycle, catalog, and launcher code.
- `app/src/main/cpp` contains ABI-sensitive hooks and rendering bridges.
- `app/src/main/csharp/BunnyLoader` contains the managed compatibility surface exposed to mods.
- `app/src/main/csharp/ProxyGen` remains the only generator for game proxies.
- `app/src/main/assets/localization` contains every launcher language. New UI text must be added to all seven files.

## Native boundary

Keep ARMv7 calling-convention code in `Interop/GameCall.cs`, `script/dotnet`, and `content`. Each hook should have a small adapter with the exact native signature and a managed method that owns validation. Do not mix Android UI code into native hook files.

## Built-in modules

ARM32 Sodium is a built-in ARMv7 module. It is initialized from `GameActivity` after the Unity surface exists. Its settings live in the Settings screen after activation and restart. It must never appear as a downloadable catalog package.

The module owns surface scaling, touch coordinate mapping, frame pacing requests, and an independent low-memory policy. It must not change Terraria simulation ticks, network packets, or multiplayer rules.

## Catalog flow

The catalog index and manifest metadata are loaded first. Descriptions are fetched independently from icons, banners, and screenshots, so a broken optional image cannot hide the text. Downloads remain verified by the catalog SHA-256.

## Testing order

1. Launch with no mods.
2. Launch one mod and enter a fresh small world.
3. Test network join with a vanilla host.
4. Test groups of mods while recording native and managed errors.
5. Test render-heavy mods with frame pacing and surface dimensions recorded.

The port is not considered complete until every known failure has a reproducible test and a compatibility decision.
