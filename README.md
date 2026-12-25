# SkyrimQoL

34 small improvements for Skyrim Special/Anniversary Edition in a single DLL. No SKSE, no plugins, and you can turn off anything you don't want.

### Essentials

FPS uncap, information, intro skip etc. Quite balanced.

| Feature | What it does |
|---|---|
| **FPS** | Uncaps the 60 FPS limit (120 by default) without breaking physics |
| **VolumeKeys** | Lets volume and media keys work in game |
| **SkipLogos** | Skips the logos at startup. Off by default, the screen can stay dark until you click |
| **FasterIntro** | Speeds up the intro when starting a new game |
| **FastWait** | Waiting and sleeping are 5x faster |
| **ContainerMarker** | Adds a symbol to containers that are safe for storage: `Chest •` |
| **BookMarker** | Adds a symbol to skill books and quest books: `Lost Legends •` |
| **UnlearnedMarker** | Adds a symbol to items with enchantments you haven't learned yet: `Iron Sword of Embers •` |
| **ContainerPreview** | Shows up to 6 items inside containers and bodies when you look at them |
| **StoreAll** | Press `V` to store everything in the current item tab |
| **LootAll** | `Shift` + activate key to loot everything without opening |

### Quality and fun of life

Less purist settings, but still balanced.

| Feature | What it does |
|---|---|
| **SprintJump** | Jump while sprinting |
| **UnderwaterCombat** | Use weapons and magic while swimming |
| **LeftHandKey** | Press `G` to sheathe/unsheathe only your left hand, so you can block with your weapon |
| **HorseWhistle** | Press `H` to call the last horse you rode |
| **HorseStorage** | `Shift` + activate key on your horse to open its inventory |
| **CalmHorse** | Horse doesn't join fights |
| **HorseCantDie** | Horse can't die, it gets knocked down instead |
| **TwoRings** | Wear two rings at once |
| **ForgeUpgrade** | Upgrade leveled gear like Chillrend at a forge |
| **ChopWood** | Hit a chopping block with a woodcutter's axe to get firewood |
| **CheaperTraining** | Trainers cost skill level x 10 gold like in Oblivion, so 800 at level 80 instead of 4050 |
| **WerewolfRest** | Werewolves can get the Rested, Well Rested and family bonuses |
| **VampireDrainFix** | Fixes Vampire Lord drain doing way less damage when Serana is following you |

### Bug fixes

Straight up patches.

| Feature | What it does |
|---|---|
| **MemoryFix** | Fixes a memory leak that fills up VRAM over time |
| **MouseFix** | Fixes clicks picking the wrong line in dialogue and item lists |
| **StuckMouseFix** | Fixes clicks not registering after another menu opens |
| **StuckKeyFix** | Fixes Tab, Alt and other keys getting stuck after alt-tabbing or using an overlay |
| **MouseLookFix** | Fixes slow up/down camera in third person at high FPS |
| **RedNameFix** | Fixes item names showing red when taking them isn't stealing |
| **EffectTimerFix** | Fixes perks, standing stones and other lasting effects breaking after 73+ hours of playtime |
| **PowerCooldowns** | Fixes powers losing their cooldown after loading a save |
| **PlantRegrowth** | Fixes regrown plants being gone again after loading a save |
| **SpeechStacks** | Fixes stacks only giving Speech XP for one item when buying or selling |

Made for game version **1.7.104.0** (Steam).

## Install

1. Copy [`hid.dll`](dist/hid.dll) and [`SkyrimQoL.ini`](dist/SkyrimQoL.ini) into the folder with `SkyrimSE.exe`.
2. Start the game. `SkyrimQoL.log` shows up in the same folder and says `ACTIVE`, `OFF` or `DISABLED` for each feature.

To uninstall, take your items out of your horse, then delete `hid.dll`, `SkyrimQoL.ini` and `SkyrimQoL.log`.

## Settings

Edit `SkyrimQoL.ini` and restart the game. `1` turns a feature on and `0` turns it off. Everything is on by default except `SkipLogos`. Settings files from before 0.28 still work.

| Setting | Default | What it does |
|---|---|---|
| `FPSLimit` | `120` | Max FPS, 30 to 1000. `0` = no limit (not recommended) |
| `FPSVSync` | `0` | `1` = use the game's VSync |
| `ContainerMarkerSymbol` | `dot` | `dot` •, `coin` ¤, `dagger` †, `doubledagger` ‡, `section` §, `arrows` », `ring` °, `cross` ×, `plus` +, `star` *, or up to 3 normal characters. Also `diamond`, `eye`, `magestar`, `dragon` and `daedric` from Skyrim's own symbol fonts |
| `BookMarkerSymbol` | `dot` | Same options except the 5 from Skyrim's fonts, those only work on containers |
| `UnlearnedMarkerSymbol` | `dot` | Same options as books |
| `StoreAllKey` | `V` | Any letter or number except E R F C W A S D |
| `HorseWhistleKey` | `H` | Any letter or number |
| `HorseWhistleRunToYou` | `0` | `1` = runs to you, `0` = teleports behind you |
| `LeftHandKeyLetter` | `G` | Any letter or number |
| `FasterIntroSpeed` | `200` | Speed in percent, `100` (normal) to `1000`. Above `400` is experimental |
| `FasterIntroUntilDragon` | `1` | `1` = until the dragon attacks, `0` = only the cart ride |
| `FastWaitSpeed` | `500` | Speed in percent, `100` (normal) to `2000` |
| `ContainerPreviewBackground` | `50` | Background darkness in percent. `0` = none, items get a dot instead |
| `ChopWoodChance` | `33` | Chance per hit in percent, `1` to `100` |
| `ChopWoodAmount` | `1` | Pieces of firewood you get, `1` to `100` |
| `CheaperTrainingGoldPerLevel` | `10` | Gold per skill level, `0` to `100` |
| `CheaperTrainingExtraGold` | `0` | Extra gold on top of every price, `0` to `1000` |

## Other mods

- If another mod already has a `hid.dll`, rename this one to `winhttp.dll` or `dinput8.dll`. Only those three names work.
- No file name conflicts with SSE Engine Fixes, ENB, ReShade or SKSE.
- StoreAll and MouseFix haven't been tested with mods that replace the container menu, like SkyUI.

## Good to know

- **FPS:** Turns itself off if SSE Display Tweaks is installed. If you use anything else that changes the frame rate limit, turn it off yourself.
- **VolumeKeys:** The Windows key still doesn't work in game, same as before. Caps Lock goes back to how it was when you leave the game, so it doesn't stay on in other programs.
- **FasterIntro:** Nothing is skipped, everything just plays faster, so voices sound high-pitched. Music and cart sounds stay normal. Character creation runs at normal speed, and so does everything after the dragon attacks. Saves made during the intro speed up too. The speed depends on your FPS: 2x needs 60 FPS and 4x needs 120. With less FPS it goes as fast as it safely can. Above `400` is experimental: the FPS limit goes up while it's fast, and at 120 FPS or less the game moves in big jumps and physics can break. If something goes wrong, use `400` or less. Not tested with mods that change the start of the game.
- **FastWait:** Hours still pass one by one, only the pause between them is shorter.
- **ContainerMarker:** Marked containers are safe from the game's normal reset. Quests and other mods can still empty or remove them. Containers created while playing never get a symbol.
- **BookMarker:** The symbol stays after you read the book. Notes and letters that start a quest count too, but not ones that only continue a quest. Spell tomes don't. Quest books work for the base game, DLCs and Anniversary Edition creations ([full list](src/booklist.h)). From other mods, only skill books are marked.
- **UnlearnedMarker:** Works in your inventory, containers and shops, not on items lying around in the world. The symbol disappears once you learn the enchantment. Items you can't disenchant don't get one, like most artifacts, staves and things you enchanted yourself.
- **ContainerPreview:** Most valuable first, counting the whole stack. `+ 3 more` means 3 more kinds of items. Locked containers show nothing until you unlock them, and neither do living people or ash piles. Looking never changes the loot. With `ContainerPreviewBackground=0`, or if another mod changed the HUD and the background can't be drawn, items get a dot in front instead. Not tested with mods that change the crosshair text or the HUD.
- **StoreAll:** Equipped items, favorites and quest items stay with you. Doesn't work in the All tab, in other people's containers, while pickpocketing or with followers. The `[V] Store All` hint only shows up where the key works, and it's always in English. Keyboard only.
- **LootAll:** While you hold `Shift`, the prompt changes from Search to Take All. It takes the same things as the normal Take All button and tells you how many. Careful, this works on your own storage too. Dead bodies lose their clothes as well. Locked containers start lockpicking like normal. If it says Steal from, the normal window opens, so you can't steal by accident. Pickpocketing and followers also open like normal. The key is always `Shift`, even if you rebound sprint. Not tested with other looting mods.
- **SprintJump:** You might reach places you're not supposed to.
- **UnderwaterCombat:** There are no underwater animations. With a weapon, spell or fists out you move like on land. Put them away to swim normally. Only works for the player, and not as a werewolf or Vampire Lord.
- **LeftHandKey:** Works with spells, one-handed weapons and staves, drawn or sheathed. Your right hand never changes. The left hand stays empty until you press the key again, even after sheathing. Shields, torches, scrolls and bound weapons are ignored. Doesn't work while sitting, riding or in a menu. If you quit the game while it's empty, you have to equip the spell or weapon yourself next time.
- **HorseWhistle:** The horse appears behind you. There's no whistle sound. Doesn't work indoors, in combat, while swimming or while riding. Stolen horses never come because the game doesn't remember them. With `HorseWhistleRunToYou=1` the horse gallops to you and finds its own way. If it's far away, it starts closer to you but out of sight. If it gets stuck, it tries again from closer, and as a last resort it appears behind you.
- **HorseStorage:** **Take your items out before you turn this off or uninstall.** The game empties most horses when you've been away for a few days, and this feature is what stops it. If the horse dies, its items are gone once the body disappears, so loot the body or keep HorseCantDie on. While you hold `Shift`, the prompt changes from Ride to Store. Each horse has its own inventory. Doesn't work on other people's horses (Steal) or summoned ones, and StoreAll's `V` key doesn't work in there. Not tested with other horse mods.
- **CalmHorse and HorseCantDie:** Only affect the last horse you rode. Riding another horse moves the effect to that one. A calm horse stands still, so it won't fight back or run away, and enemies can still hit it. Shadowmere still fights but can't die either. Summoned horses can die.
- **TwoRings:** Both enchantments work, but only the last ring you put on is visible. A third ring replaces the older one. You can't wear two of the same kind, like two gold rings, because taking one off would remove both enchantments. The second one replaces the first instead. Followers still get one ring. If you uninstall, both rings stay on until you change one.
- **ForgeUpgrade:** **This can't be undone, so make a separate save before your first upgrade.** If you carry an older version and your level is high enough, `Chillrend (level 19)` shows up at any normal forge. It only uses up the old item, and goes up one version at a time. Tempering is kept, but you have to equip and favorite the new one again. You get Smithing XP like normal. Items still needed for a quest don't show up. Works for Chillrend, Dragonbane, the Nightingale Blade, Bow and armor, Shield of Solitude, Gauldur Blackblade and Blackbow, The Pale Blade, Mage's Circlet, the Lunar weapons, and Miraak's sword, staff, robes and mask ([full list](src/gearlist.h)). No creations or modded items. The levels are the same ones the game uses. Two upgrades are weird in the original game: Dragonbane 27 does less extra damage to dragons than Dragonbane 19 (36 does more again), and all of Miraak's robes are the same.
- **ChopWood:** 33% chance per hit, and it never runs out. Only works with the normal woodcutter's axe, and only when you swing it yourself. Sitting down to chop still works like before.
- **CheaperTraining:** Only changes the price. Max trainer levels and the limit of 5 trainings per level are the same. The original game charges 3x as much above level 50 and 5x above 75, here it's the same rate at every level. Inspired by [Altered Training Costs](https://www.nexusmods.com/skyrimspecialedition/mods/119309) by A18718, which adds 10 gold on top.
- **WerewolfRest:** Works the next time you sleep, in Survival Mode too. Sleeping at home gives Well Rested without a message, that's normal. The Lover Stone still replaces these bonuses. If another mod changed the sleep script, this leaves it alone and says so in the log.
- **VampireDrainFix:** Most of the drain's damage gets turned off for everyone while Serana follows you, which leaves 25 of 175 damage at level 41 and up. Now it's only turned off for your followers, so it can't hurt them, even when Serana isn't there. Vampiric Drain in normal form and all other spells never had this bug.
- **MemoryFix:** This bug is only in game versions 1.7.99 and 1.7.104. On other versions the log says `DISABLED`.
- **MouseFix:** Only works when the cursor is on a line. If you click next to the list, the highlighted line still gets picked, like in the original game. Does nothing on a controller.
- **StuckKeyFix:** Without it, the game can think you're still holding Alt after you switch windows, and it ignores Tab until you press Alt again. After switching windows you always run again, even if Caps Lock had you walking. The log says which keys it had to release.
- **MouseLookFix:** Affects third person, horses and dragons, not first person. Up/down will feel a lot faster than you're used to, about 3x at 120 FPS.
- **RedNameFix:** When someone likes you, you can take things from their containers, but the game still shows anything above a small price in red. This fixes the color there. Names stay red in containers that say Steal from, while pickpocketing, and for items that belong to someone else. It only changes the color, never what counts as stealing, and only in the container window.
- **EffectTimerFix:** Lasting effects check their conditions every second, like if you're still wearing 4 pieces of an armor set. The game stops checking when an effect is about 73 hours old at 120 FPS, or 146 at 60. Saves that already have this bug get fixed too.
- **PlantRegrowth:** Plants your save already remembers as picked stay bare until they grow back one more time.
- **SpeechStacks:** XP is the price shown in the menu times the number of items. Selling big stacks levels Speech a lot faster than before, so turn it off if that's too much for you.

EffectTimerFix, PowerCooldowns, PlantRegrowth and SpeechStacks fix bugs that [Bug Fixes SSE](https://www.nexusmods.com/skyrimspecialedition/mods/33261) by meh321 and [Scrambled Bugs](https://www.nexusmods.com/skyrimspecialedition/mods/43532) by Magicockerel also fix. The idea came from their descriptions, but no code was taken from them. Both need SKSE.

## How it works

The game loads `hid.dll` when it starts, so Windows picks up this one from the game folder. It passes every call on to the real Windows file and patches the game in memory. No game files are changed.

The code is found by pattern, not by fixed addresses. If a feature doesn't find exactly what it expects, for example after a game update, it turns itself off and the rest keep working.

<details>
<summary>What each feature changes</summary>

- **FPS** turns off the game's own limiter, limits the frame rate itself and matches the physics step to the real length of each frame.
- **VolumeKeys** makes the game share the keyboard with Windows instead of locking it. Key messages the game normally wouldn't get are dropped. If Caps Lock changed while you played, it's pressed once more after you switch away.
- **SkipLogos** clears the setting with the video's name in memory, so the game skips the video itself.
- **FasterIntro** makes every tick of the game clock longer between the cart ride and the dragon attack. Walking, scenes and scripts all use that clock, so they stay in sync. Voices and titles have their own clocks and get the same speed. The game limits sounds to 2x, and that only gets raised if you go above it. Above 4x, physics can also take more steps per frame.
- **FastWait** shortens the one second pause before each hour.
- **ContainerMarker** calls the same "does this respawn?" function the game uses when it resets a location.
- **BookMarker** changes book names in memory when you start playing. Names aren't written to saves.
- **UnlearnedMarker** adds the symbol when a list asks for an item's name. The enchanting table's own functions decide which items count. Nothing is written to the item or your save.
- **ContainerPreview** adds lines to the crosshair text and draws a background with the menu's own drawing functions. Loot is already decided when an area loads, so it can be read without opening anything. Improved items without a stored name show their plain name, because asking the game for the full one would store it.
- **StoreAll** sends each item through the same function as the game's Store button. The key hint is an extra button in the menu's own row.
- **LootAll** steps in right before the container window opens, when locks, keys, traps, scripts and ownership are already handled. It moves everything with the function behind Take All, then closes the lid.
- **SprintJump** removes the two sprint checks from the jump button code.
- **UnderwaterCombat** skips the "no combat in water" rule for the player. With a weapon out, it also says "not swimming" when the game picks your animation. Everything else still sees you swimming.
- **LeftHandKey** uses the functions behind the script commands `UnequipSpell` and `EquipSpell`, and the favorites menu's functions for weapons.
- **HorseWhistle** asks the game for the last horse you rode and moves it like quest scripts do. With `HorseWhistleRunToYou=1` it uses the function behind `PathToReference`, finds a new path when you move, and gallops with the switch behind the console command `SetPathSprinting`.
- **HorseStorage** opens the window behind the script command `OpenInventory` when you use the horse, and stops you from getting on. When the game resets living horses, or your horse as you enter a place for the first time, it skips the part that empties the inventory.
- **CalmHorse** blocks the function that starts fights for your horse. The game already does this itself for a horse that's being ridden.
- **HorseCantDie** makes the game treat your horse as "essential". The game checks that again on every update, so nothing permanent changes.
- **TwoRings** skips the "what's in the way" check for a second ring. Both are worn the normal way, so there's nothing special in your save.
- **ForgeUpgrade** gives the forge menu a copy of the recipe list with a few extra recipes. They only exist in the DLL's memory, so they can't end up in a save. The item you get is the game's own.
- **ChopWood** reads the same hit event that ore veins react to and adds firewood with the function behind `AddItem`.
- **CheaperTraining** replaces the function that calculates the price, which the menu uses to show it and to take your gold.
- **WerewolfRest** changes 4 bytes in the two scripts that reject werewolves (`PlayerSleepQuestScript` and `Survival_NeedExhaustion`) as the game loads them. The files and your save aren't touched.
- **VampireDrainFix** changes the condition on the five drain spells in memory from "Serana is not following" to "the target is not a follower". The game uses that second one for the Bloodskal Blade.
- **MemoryFix** skips a second release. When a texture is no longer used, the game releases each part twice. If the graphics card is still using it, that breaks Direct3D's counter and the texture stays in memory until you close the game.
- **MouseFix** checks what's under the cursor right before a click counts and moves the highlight there. The original picks the highlighted line, which can be a different one.
- **StuckMouseFix** tells the menu that saw a mouse button go down when it's released, even if another menu gets that event. It's reported as outside the window, so it never counts as a click.
- **StuckKeyFix** compares the game's table of held keys with the real keyboard before each read. Keys that aren't down anymore are released the way the game does it. After a window switch it also sets walking/running back to the game's default, because the game only flips that setting and it could end up the wrong way round.
- **MouseLookFix** replaces the frame length with a fixed number in three places. The game multiplies both mouse directions by it, but only divides left/right by it first.
- **RedNameFix** says "you" when a container list asks who owns an item with no owner, but only in windows where nothing counts as stolen. The game decides that once for the whole container, but checks the price of each item for the color.
- **EffectTimerFix** replaces the code that notices a new second from the effect's age. That age is a 32-bit number, and at some point a single frame is too short to change it. Effects older than 4.5 hours get their own counter.
- **PowerCooldowns** changes 2 bytes in the loop that saves used powers. It wrote the first power every time.
- **PlantRegrowth** steps in when a plant grows back. The game removes the "picked" mark but leaves the note for the save file, so this removes the note too.
- **SpeechStacks** changes the value of one item to the value of the stack in the two places that give XP.

</details>

## Reporting a bug

Tell me what happened, if it still happens with that feature set to `0`, and include `SkyrimQoL.log`. The log gets replaced every time you start the game, so copy it first.

## Build

Needs the Visual Studio 2022 C++ build tools.

```powershell
powershell -ExecutionPolicy Bypass -File build.ps1
```

Tests:

```powershell
# Run the game's own code from your SkyrimSE.exe, without starting the game (1.7.104.0 only).
# Also: sprintjump_test, containermarker_test, storeall_test, storeallhint_test, horsewhistle_test,
# underwatercombat_test, bookmarker_test, mousefix_test, forgeupgrade_test, volumekeys_test,
# calmhorse_test, horsecantdie_test, fasterintro_test, chopwood_test, tworings_test, fastwait_test,
# memoryfix_test, mouselook_test, stuckbuttons_test, stuckkeys_test, unlearned_test, skiplogos_test, lefthand_test,
# preview_test, werewolfrest_test, lootall_test, horsestorage_test, rednamefix_test,
# cheapertraining_test, drainfix_test, effecttimer_test, speechstacks_test, plantregrowth_test, powercooldowns_test, settings_test, together_test
.\build\fps_test.exe "<path to>\SkyrimSE.exe"

# Runs a small stand-in game with and without the DLL. Parts: names, web, settings
powershell -ExecutionPolicy Bypass -File test\live_test.ps1 -Part names
```

## Credits

The code was written with AI (Claude) and play-tested by jawsawn. Everything except FPS, SprintJump, ContainerMarker, StoreAll, HorseWhistle and UnderwaterCombat is new and hasn't had much play-testing yet. The new ones were tested by running the game's own code outside the game.

This is an unofficial fan project, not affiliated with Bethesda.
