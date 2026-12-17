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

## Preinstalled mods

Ship ARM32 Sodium in `assets/mods/arm32-sodium`. Use the same manifest, on-disk package, detail page and enabled state as the rest of the installed mods. Keep the UID stable across updates. Use the old launcher preference only for migration.

Read the active package state before launching the game. Initialize the frame pacing request before Unity starts and attach scaling and touch mapping when its surface is ready. Keep these client features out of the list of assemblies the host expects. Leave simulation ticks and network packets unchanged.

## Catalog flow

The catalog index and manifest metadata are loaded first. Descriptions are fetched independently from icons, banners, and screenshots, so a broken optional image cannot hide the text. Downloads remain verified by the catalog SHA-256.

## Testing order

1. Launch with no mods.
2. Launch one mod and enter a fresh small world.
3. Test network join with a vanilla host.
4. Test groups of mods while recording native and managed errors.
5. Test render-heavy mods with frame pacing and surface dimensions recorded.

The port is not considered complete until every known failure has a reproducible test and a compatibility decision.
