# Changelog

## Unreleased

### ARM32 Sodium and mod compatibility

- Ship ARM32 Sodium in `assets/mods/arm32-sodium` with a manifest, icon, localized summary, English and Brazilian Portuguese descriptions, and three Galaxy A13 screenshots.
- Install the package on first launch or upgrade. Migrate the old launcher switch once, retain Turbo and FPS Break preferences, and use the installed mod's activation state for subsequent launches.
- Use the same switch on the package card and mod details page. Confirm the restart before saving the change. Hide the performance controls while the mod is disabled.
- Keep surface setup in the Android client and frame pacing in the native runtime. Exclude the reserved package UID from external imports and C# compilation. Log Unity's target after the game resets it with FPS Break enabled.
- Scale the Unity surface to 75% by default or 50% in Turbo, with a 480-pixel floor on the short side. Scale touch coordinates with the surface. Disable Sodium for native resolution.
- FPS Break requests 120 FPS when Unity receives a 60 FPS target. Device pacing still applies. The simulation and multiplayer tick rate are unchanged.
- Pass large list and dictionary values inline on ARMv7. This fixes the startup crash seen when registering Split bestiary data on the Galaxy A13.
- Restore legacy by-value getters alongside static ref-readonly properties in the ARM32 runtime at build time. Mod assemblies stay untouched.
- Exclude the duplicate collision declaration from ARM32 builds.
- Known issues include drop report layout checks, some NPC limits, and memory pressure when loading the entire catalog.

### NPC dialogue, death and callback returns

- Adapted the upstream SetTalkNPC and HappinessClicked hooks for town portraits, localized mood and housing text. Portraits reuse cached images and fall back to the original head for oversized textures.
- Moved CheckDead, PreKill and OnKill to guarded ARMv7 stages. Whole-method callbacks remain available if the layout differs. Boss potion cancellation now resumes after the call, outside the hook entry.
- Preserved r12 and FPSCR across ARM32 callbacks. World updates, NPC regeneration, scaling and boss drops now return an explicit continuation.
- Used the IL2CPP static data accessor and pointer-sized class layout for managed field and tile access.

### Town NPCs and drawing

- Added ARMv7 stages for throwing, shooting, magic and melee inside AI_007_TownEntities. The adapter calls TownNPCAttackStrength and TownNPCAttackCooldown after damage calculation and before the game updates its attack timers. Both the base cooldown and random extra cooldown are passed by reference.
- TownNPCAttackProj and TownNPCAttackProjSpeed can change projectile type, attack delay, speed, gravity correction and spread before launch. TownNPCAttackShoot can change the in-between-shots flag. Throwing uses the random vector call inside the active NPC attack.
- Applied TownNPCAttackMagic to aura light and TownNPCAttackSwing to swing dimensions and the melee rectangle.
- Added native DrawTownAttackGun and DrawTownAttackSwing stages in DrawNPCExtras. Mods receive the item texture, source rectangle, scale, holdout or swing size and swing offset.
- Added PreDrawInWorld, PostDrawInWorld, PreDrawInInventory and PostDrawInInventory stages in DrawItem and DrawItemIcon. The inventory stage reads the game's frame, colors, origin, position and fitted scale. Cancelled draws still reach the post stage.
- Adjusted inline item rendering for text with one or more zero RGB channels. Black remains excluded.

### Compatibility and fallback behavior

The native stages target the local ARMv7 game library. The loader compares the expected instruction sequences before installing each stage group. These checks can reject a different game build. The managed fallbacks remain available for town attacks, NPC drawing and item drawing. They cannot reproduce all native timing changes, and some sprite and icon parameters are approximations. The inline color change is skipped if the expected sequence is absent.

The NPC event mask covers AI, frame selection, effect reset, activity, regeneration, scaling, defaults and death. The system stage dispatcher accepts the player, NPC and item begin/end stages, gore end, transform and clock advance. This describes source coverage only. Loot ordering can still differ from ARM64 on the whole-method fallback. This revision has not been compiled or run on a device.

### Earlier port work

- Added ARM32 argument packing, eight-byte alignment for wide values and indirect structure returns. Separated pointer-sized arguments from 64-bit integers.
- Added NPC scaling and loot handling, projectile adjustments and world and inventory item drawing callbacks.
- Integrated [Steam resource packs](https://github.com/JonataOliveiraa/Bunny-Loader/pull/16) from MantovaniDevTrue at f1784ba7, including SteamPipe, Zstd, XNB conversion, subpacks, translations and synchronization. Kept the old native table size for runtimes without ResourceSoundPacks.
- Stage package extraction before replacing an installed version and retain the previous copy during replacement.
