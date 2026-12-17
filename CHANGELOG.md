# Changelog

## Unreleased

### Town NPCs and drawing

- Added ARMv7 stages for throwing, shooting, magic and melee inside AI_007_TownEntities. The adapter calls TownNPCAttackStrength and TownNPCAttackCooldown after damage calculation and before the game updates its attack timers. Both the base cooldown and random extra cooldown are passed by reference.
- TownNPCAttackProj and TownNPCAttackProjSpeed can change projectile type, attack delay, speed, gravity correction and spread before launch. TownNPCAttackShoot can change the in-between-shots flag. Throwing uses the random vector call inside the active NPC attack.
- Applied TownNPCAttackMagic to aura light and TownNPCAttackSwing to swing dimensions and the melee rectangle.
- Added native DrawTownAttackGun and DrawTownAttackSwing stages in DrawNPCExtras. Mods receive the item texture, source rectangle, scale, holdout or swing size and swing offset.
- Added PreDrawInWorld, PostDrawInWorld, PreDrawInInventory and PostDrawInInventory stages in DrawItem and DrawItemIcon. The inventory stage reads the game's frame, colors, origin, position and fitted scale. Cancelled draws still reach the post stage.
- Adjusted inline item rendering for text with one or more zero RGB channels. Black remains excluded.

### Compatibility and fallback behavior

The native stages target the local ARMv7 game library. The loader compares the expected instruction sequences before installing each stage group. These checks can reject a different game build. The managed fallbacks remain available for town attacks, NPC drawing and item drawing. They cannot reproduce all native timing changes, and some sprite and icon parameters are approximations. The inline color change is skipped if the expected sequence is absent.

The NPC event mask covers AI, frame selection, effect reset, activity, regeneration, scaling, defaults and death. The system stage dispatcher accepts the player, NPC and item begin/end stages, gore end, transform and clock advance. This describes source coverage only. Loot event ordering can still differ from ARM64. This revision has not been compiled or run on a device.

### Earlier port work

- Added ARM32 argument packing, eight-byte alignment for wide values and indirect structure returns. Separated pointer-sized arguments from 64-bit integers.
- Added NPC scaling and loot handling, projectile adjustments and world and inventory item drawing callbacks.
- Integrated [Steam resource packs](https://github.com/JonataOliveiraa/Bunny-Loader/pull/16) from MantovaniDevTrue at f1784ba7, including SteamPipe, Zstd, XNB conversion, subpacks, translations and synchronization. Kept the old native table size for runtimes without ResourceSoundPacks.
- Stage package extraction before replacing an installed version and retain the previous copy during replacement.
