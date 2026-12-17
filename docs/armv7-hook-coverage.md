# ARMv7 hook coverage

## Scope

This is a source inventory for the unofficial ARMv7 port. The comparison uses the local [64-bit launcher reference at 297759e](https://github.com/nero-developer/Bunny-Loader/commit/297759ec34ae0d8a8080a2f247c7432b55c032b6), not a live upstream branch. It is not a device compatibility report.

| Source surface | Reference | ARMv7 changes |
| --- | --- | --- |
| C# NativeApi function pointers | 176 declarations | All 176 names and signatures in reference order, then SoundPackInfo from the resource pack integration |
| Direct C# event subscriptions | 598 distinct On_Type.Method names followed by += in BunnyLoader | The two missing names were Player.SetTalkNPC and GUINPCDialogue.HappinessClicked. Both are now wired to the town NPC registration path. |
| Public virtual and abstract methods | 1,046 distinct file and method-name pairs from top-level Terraria/ModLoader C# files | Five ModSystem names are split into ModSystem.WorldGen.cs and ModSystem.GameTips.cs. This count groups overloads and includes non-event methods. |

The rows overlap. Do not add them together. The event inventory counts explicit names, excluding reflected subscriptions, dynamically generated proxies and third-party mod code. A matching declaration does not prove correct calling conventions, game method resolution or runtime behavior.

## Native event paths

Paths below are relative to app/src/main/cpp/content.

| Area | Events and behavior | Implementation |
| --- | --- | --- |
| NPC lifecycle | AI, frame, reset, active check, regeneration, player scaling, defaults and death | npcs/NpcEvents.cpp |
| NPC drops | PreKill, OnKill, boss potion and heart selection | npcs/NpcLootHooks.cpp |
| Town NPCs | Strength, cooldown, extra cooldown, projectile, delay, speed, gravity, spread, shooting, magic, swing, gun and melee draw, chat | npcs/NpcTownHooks.cpp |
| World updates | Begin and end of players, NPCs and items, end of gore updates, view transform and clock advance | systems/SystemStages.cpp |
| Player | Natural regeneration, bait consumption and dye rewards | players/PlayerStages.cpp |
| Items | World and inventory pre/post draw, cancellation and inline item color | items/ItemDrawStages.cpp and items/ModItems.cpp |
| World tiles | Tile data reads and save-time tile and wall preservation | tiles/TileAccess.cpp and tiles/ModTileSave.cpp |

## Where ARMv7 differs

- The ARM32 frame saves the floating-point status register and preserves r12 across the callback. Update, regeneration, scaling and boss drop callbacks explicitly return the original continuation when they do not redirect control.
- The matched NPC death stage runs after the game's initial checks. PreKill runs before the drop logic and OnKill runs after item drops, before DoDeathEvents. When the expected instruction sequences are absent, whole-method callbacks provide less precise timing.
- Town attacks and item drawing also have managed fallbacks. They approximate some draw inputs and cannot reproduce every native timer adjustment.
- ARMv7 uses the existing save-time preservation path for mod tiles and walls. ARM64 can use a separate view of tile definitions. They do not share the same save implementation.
- The runtime prefers the IL2CPP static data accessor. The layout fallback uses 23 pointer slots, 92 bytes on ARM32 and 184 on ARM64. Existing runtime checks decide when to use fast field reads.

No compilation, automated tests or phone runs were performed for this revision. The source comparison does not establish compatibility with every game build or mod.
