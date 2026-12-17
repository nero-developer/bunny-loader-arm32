# Changelog

## Unreleased

### Town NPCs and drawing

- Route ARMv7 town attack drawing through DrawNPCExtras and three SpriteBatch overloads. Gun and swing callbacks can change the texture, frame, scale and position.
- Use the current NPC during town AI to adjust swing dimensions, direct melee damage, knockback and magic light intensity.
- Capture the texture from DrawItem_GetBasics and apply world item rotation and scale changes to the first matching sprite. Restore the previous scope after nested draws.
- Use native flags to limit sprite and lighting callbacks to relevant operations.

### Known limitations

- The draw adapter depends on AI states and the first matching sprite call. Extra layers, custom animations and other overloads can behave differently. Inventory lighting and icon placement are estimates.
- Projectile selection and speed are applied at spawn. Cooldown, shot intervals, delay, gravity correction and random spread still lack equivalent ARM32 timing. Swing dimensions do not guarantee full hitbox parity.
- Loot callbacks wrap the loot routine. Their order can differ from ARM64. No build or device validation has been performed on this revision.

### Earlier port work

- Added ARM32 argument packing, eight-byte alignment for wide values and indirect structure returns. Separated pointer-sized arguments from 64-bit integers.
- Added NPC scaling and loot handling, projectile adjustments and world and inventory item drawing callbacks.
- Integrated [Steam resource packs](https://github.com/JonataOliveiraa/Bunny-Loader/pull/16) from MantovaniDevTrue at f1784ba7, including SteamPipe, Zstd, XNB conversion, subpacks, translations and synchronization. Kept the old native table size for runtimes without ResourceSoundPacks.
- Stage package extraction before replacing an installed version and retain the previous copy during replacement.
