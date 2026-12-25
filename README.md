# SkyrimQoL

Thirty-three small improvements for Skyrim Special/Anniversary Edition in a single DLL. No SKSE, no plugins, and each feature can be switched off.

| Feature | What it does |
|---|---|
| **FPS** | Raises the frame rate limit to 120 (or your own value) and keeps physics at the right speed |
| **SprintJump** | Lets you jump while sprinting |
| **ContainerMarker** | Shows `Chest •` for containers that the game's reset never empties |
| **StoreAll** | Press `V` in one of your item tabs to put everything in it into the open container. The menu shows the key next to its own hints |
| **HorseWhistle** | Press `H` outdoors to bring the last horse you rode |
| **UnderwaterCombat** | Lets you use weapons and magic while swimming |
| **BookMarker** | Shows `Lost Legends •` for books that raise a skill or start a quest |
| **MouseFix** | Makes a click in dialogue and item lists pick the row under the cursor |
| **ForgeUpgrade** | Turns weaker versions of leveled gear, such as Chillrend, into the next one at a forge |
| **VolumeKeys** | Makes the keyboard's volume and media keys work while the game is in front |
| **CalmHorse** | Keeps your horse out of fights |
| **HorseCantDie** | Your horse goes down and gets up again instead of dying |
| **FasterIntro** | Fast-forwards the start of a new game until the dragon attacks |
| **ChopWood** | Gives you a chance of firewood when you hit a chopping block with a woodcutter's axe |
| **TwoRings** | Lets you wear two rings of different kinds, with both enchantments |
| **FastWait** | Makes waiting and sleeping go by five times as fast |
| **MemoryFix** | Frees textures that are no longer used, so graphics memory does not fill up |
| **MouseLookFix** | Makes looking up and down as fast at 120 FPS as at 60, and as fast as left and right |
| **StuckMouseFix** | A click is no longer ignored after another menu opened during the last one |
| **UnlearnedMarker** | Shows `Iron Sword of Embers •` for items with an enchantment you can still learn |
| **SkipLogos** | Skips the logos at the start. Off by default, because it still has problems |
| **LeftHandKey** | Press `G` to put away what your left hand holds, so you can block with your weapon, and again to take it back |
| **ContainerPreview** | Lists up to six things under the name of the container or dead body you look at |
| **WerewolfRest** | Werewolves get Rested, Well Rested and the family bonuses from sleeping too |
| **LootAll** | Hold `Shift` and press the use button to empty a container or dead body without opening it |
| **HorseStorage** | Hold `Shift` and press the use button on your horse to open its inventory |
| **RedNameFix** | Names in a container are red only where taking the item is stealing |
| **CheaperTraining** | Trainers cost 10 gold for each level of the skill, so 800 at level 80 instead of 4050 |
| **VampireDrainFix** | The Vampire Lord's drain does its full damage with Serana along |
| **EffectTimerFix** | Lasting effects like perks and standing stones keep reacting, however long you play |
| **SpeechStacks** | Trading trains Speech for every item of a stack, enchantments included |
| **PlantRegrowth** | Plants that have grown back stay that way after saving and loading |
| **PowerCooldowns** | The waiting time of every power you used is saved, not only of the last one |

Made for game version **1.7.104.0** (Steam).

## Install

1. If you use the separate [SkyrimFPS](https://github.com/jawsawn/SkyrimFPS) or [SprintJump](https://github.com/jawsawn/SprintJump), remove their files first.
2. Copy [`hid.dll`](dist/hid.dll) and [`SkyrimQoL.ini`](dist/SkyrimQoL.ini) into the folder that contains `SkyrimSE.exe`.
3. Start the game as usual. `SkyrimQoL.log` appears in the same folder, with a line for each feature: `ACTIVE`, `OFF` or `DISABLED`.

To uninstall, delete `hid.dll`, `SkyrimQoL.ini` and `SkyrimQoL.log`.

## Settings

Edit `SkyrimQoL.ini` and restart the game.

| Setting | Default | Meaning |
|---|---|---|
| `[Features]` `FPS`, `SprintJump`, `ContainerMarker`, `StoreAll`, `HorseWhistle`, `UnderwaterCombat`, `BookMarker`, `MouseFix`, `ForgeUpgrade`, `VolumeKeys`, `CalmHorse`, `HorseCantDie`, `FasterIntro`, `ChopWood`, `TwoRings`, `FastWait`, `MemoryFix`, `MouseLookFix`, `StuckMouseFix`, `UnlearnedMarker`, `SkipLogos`, `LeftHandKey`, `ContainerPreview`, `WerewolfRest`, `LootAll`, `HorseStorage`, `RedNameFix`, `CheaperTraining`, `VampireDrainFix`, `EffectTimerFix`, `SpeechStacks`, `PlantRegrowth`, `PowerCooldowns` | `1` | `1` on, `0` off. `SkipLogos` is `0` by default |
| `[FPS]` `FPSLimit` | `120` | Maximum frame rate, `0` for no limit (not recommended) |
| `[FPS]` `VSync` | `0` | `1` keeps the game's own VSync setting |
| `[ContainerMarker]` `Symbol` | `dot` | `dot` •, `coin` ¤, `dagger` †, `doubledagger` ‡, `section` §, `arrows` », `ring` °, `cross` ×, `plus` +, `star` *, or up to three ordinary characters. Also `diamond`, `eye`, `magestar`, `dragon` and `daedric` from Skyrim's own symbol fonts |
| `[BookMarker]` `Symbol` | `dot` | The same, except the five from Skyrim's symbol fonts, which only work for containers |
| `[UnlearnedMarker]` `Symbol` | `dot` | The same as for BookMarker |
| `[StoreAll]` `Key` | `V` | One letter or digit |
| `[HorseWhistle]` `Key` | `H` | One letter or digit |
| `[HorseWhistle]` `RunToYou` | `0` | `0` the horse appears behind you, `1` it gallops to you |
| `[LeftHandKey]` `Key` | `G` | One letter or digit |
| `[FasterIntro]` `Speed` | `200` | Speed of the start of a new game in percent, `100` (normal) to `1000`. Above `400` is experimental |
| `[FasterIntro]` `UntilDragon` | `1` | `0` fast-forwards only the cart ride |
| `[ChopWood]` `Chance` | `33` | Chance to get firewood for each hit in percent, `1` to `100` |
| `[ChopWood]` `Amount` | `1` | How much firewood you get then, `1` to `100` |
| `[ContainerPreview]` `Background` | `50` | How dark the background behind the list is in percent. `0` means none, with a dot before each item instead |
| `[CheaperTraining]` `GoldPerLevel` | `10` | Gold for each level you have in the skill, `0` to `100` |
| `[CheaperTraining]` `ExtraGold` | `0` | Gold added once to every price, `0` to `1000` |
| `[FastWait]` `Speed` | `500` | Speed of waiting and sleeping in percent, `100` (normal) to `2000` |

## Other mods

- If another mod already has a `hid.dll`, rename this one to `winhttp.dll` or `dinput8.dll`. It works the same under those three names, and no others.
- It does not use the file names of SSE Engine Fixes, ENB, ReShade or SKSE.
- FPS switches itself off when SSE Display Tweaks is installed. Switch it off yourself if anything else changes your frame rate limit.
- Mods that replace the container menu, such as SkyUI, have not been tested with StoreAll or MouseFix.

## Good to know

- StoreAll leaves equipped items, favorites and quest items with you. It does nothing in the "All" tab, in containers that belong to someone else, when pickpocketing, and with followers. The `[V] Store All` hint only shows where the key works, and is always in English. Keyboard only.
- The symbol on a container covers the game's normal reset. A quest or another mod can still empty or remove a container. Containers created during play are never marked.
- Sprint jumps may reach places the game did not intend.
- HorseWhistle places the horse behind you. It does not gallop in, and there is no whistle sound. It does nothing indoors, in combat, while swimming or while riding. The game does not remember stolen horses, so those never come. With `RunToYou=1` the horse gallops to you instead and finds its own way around obstacles. If it is far away, it starts not far behind you, out of sight. If it gets stuck, it tries again from closer, and in the end appears behind you.
- CalmHorse and HorseCantDie are for the last horse you rode, and are undone when you ride another. A calm horse stays where it is, and also doesn't fight back or run away. Enemies can still hit it. Shadowmere fights as before, but can't die either. Summoned horses can.
- UnderwaterCombat adds no animations. With a weapon, spell or fists out, your character moves in the water as on land. Put them away to swim normally. Only the player can do this; werewolves and vampire lords swim as before.
- BookMarker keeps the symbol after you have read the book. Spell tomes have none. Notes and letters that start a quest count too, but not those that only continue one.
- Quest books are known for the base game, the expansions and the Anniversary Edition creations ([the full list](src/booklist.h)). From other mods, only skill books are marked.
- MouseFix only acts when the cursor is on a row. If you click beside the list, the highlighted row is still picked, as in the original game. It does nothing while you use a controller.
- ForgeUpgrade shows `Chillrend (level 19)` at any normal forge if you carry an older version and have reached that level. It uses up the old one and nothing else, one step at a time. **This cannot be undone, so make a separate save before the first time.** Smithing improvements are kept. The new item is not equipped or a favorite. Items that a quest still needs are not offered.
- The levels are those at which the game itself hands out each version ([the full list](src/gearlist.h)): base game and expansions, no creations or items from other mods. A few steps are odd in the game itself: Dragonbane for level 27 does less extra damage to dragons than the one for level 19, and Miraak's robes are all the same.
- VolumeKeys leaves the Windows key switched off in the game, as before.
- FasterIntro skips nothing: horses, scenes, voices and titles all speed up together, so voices sound high. The music and the sound of the cart stay normal. You make your character at normal speed, and from the dragon's attack on everything is normal again. Loading a save from between the two goes fast as well. The speed you get depends on your frame rate: twice as fast takes 60 FPS and four times takes 120. Below that it goes as fast as it safely can. Above `400` the frame rate limit goes up while it is fast, and at 120 FPS or less the game moves in big jumps, which is more likely to break something. Mods that replace the start of the game have not been tested.
- ChopWood never runs out. Only the ordinary woodcutter's axe counts, and only when you swing it yourself. Sitting down to chop works as before.
- TwoRings shows only the ring you put on last. A third ring replaces the older one. The two must be different kinds, such as a gold and a silver ring: with two gold rings, taking off one would end the enchantment of both, so the second replaces the first. Followers still wear one. If you remove the DLL, both rings stay on until you take one off or put on another.
- MemoryFix is for a bug in game versions 1.7.99 and 1.7.104. In other versions it says `DISABLED`.
- MouseLookFix is for third person, horses and dragons. First person is not changed. Up and down will feel much faster than you are used to, about three times at 120 FPS.
- UnlearnedMarker works in your inventory, containers and shops, not for items lying in the world. The symbol goes away once you have learned the enchantment. Items you cannot disenchant, such as most artifacts, staves and things you enchanted yourself, have none.
- LeftHandKey works with spells, one-handed weapons and staves, drawn or sheathed. Your right hand is never changed. Your left hand stays empty, also after sheathing, until you press the key again. Shields, torches, scrolls and bound weapons stay. It does nothing while sitting, riding or in a menu. If you quit the game in between, equip the spell or weapon yourself next time.
- ContainerPreview lists the most valuable things first, counting the whole pile. `+ 3 more` means there are three more kinds. Locked containers show nothing until you open the lock. Living people and ash piles show nothing either. Looking never changes what you find. If another mod changed the HUD and the background cannot be drawn, each item gets a dot instead. Mods that change the crosshair text or the HUD have not been tested.
- WerewolfRest works the next time you sleep, also in Survival Mode. As for everyone, sleeping at home gives Well Rested without a message, and the Lover Stone still replaces these bonuses. If another mod changes the game's sleep script, that script is left alone and the log says so.
- With HorseStorage the prompt says "Store" instead of "Ride" while you hold `Shift`. Each horse has its own inventory. The game empties the inventory of most horses when you have not been where they are for some days. This feature prevents that, so **take your things out before you switch it off or remove the DLL**. A horse that dies loses them for good once its body is gone: take them from the body, or keep HorseCantDie on. Horses that belong to someone else ("Steal") and summoned horses have no storage. The `V` key of StoreAll does not work there. Mods that change horses have not been tested.
- RedNameFix is for containers of people you are on good terms with. There the original game shows everything above a small price in red, although taking it is no crime. In containers that say "Steal from" and while pickpocketing, names are red as before. So are things in a free container that belong to someone else. It only changes the colour, never what counts as stealing, and only in the container window, not for items lying in the world.
- CheaperTraining changes only the price. How high a trainer can train you and the five trainings for each level of your character stay as they are. The price is the one from Oblivion. The idea comes from [Altered Training Costs](https://www.nexusmods.com/skyrimspecialedition/mods/119309) by A18718, which adds 10 gold to it.
- VampireDrainFix is for the Vampire Lord's drain. It has a small part that heals you and a big one that only does damage. In the original game the big one is switched off for everybody while Serana follows you, which leaves 25 of 175 damage at level 41 and above. Now it is only off for your followers, whoever they are. Vampiric Drain in your normal form and all other spells never had this problem and are not changed.
- EffectTimerFix: lasting effects ask once a second whether their conditions are met, for example whether you still wear four pieces of the same armor. The game stops asking when an effect is about 73 hours old at 120 FPS, or 146 at 60. The fix also works for saves where this has already happened.
- SpeechStacks gives the value shown in the menu times the number as experience, for buying and selling. Selling big stacks trains Speech much faster than before.
- PlantRegrowth: a plant that your save file already remembers as picked stays bare until it grows back once more.
- These four bugs are also fixed by [Bug Fixes SSE](https://www.nexusmods.com/skyrimspecialedition/mods/33261) by meh321 and [Scrambled Bugs](https://www.nexusmods.com/skyrimspecialedition/mods/43532) by Magicockerel, whose descriptions gave the idea. Both need SKSE. No code was taken from them.
- While you hold `Shift`, the prompt says "Take All" instead of "Search" wherever LootAll works. It takes the same things as the window's Take All button, and says how much it was. Locked containers start lockpicking as usual. Where it says "Steal from" the normal window opens, so nothing is ever stolen by accident. Pickpocketing and followers open normally too. Dead bodies are emptied including their clothes. Your own storage counts as a container like any other. It is always `Shift`, also if you changed the key for running. Mods that replace looting have not been tested.

## How it works

The game loads `hid.dll` at start, so Windows picks up this one from the game folder. It passes every call on to the real Windows file and changes the running game's memory. No game files are changed.

- **FPS** turns off the game's own limiter, limits the frame rate itself, and sets the physics step to the real length of each frame.
- **SprintJump** removes the two sprint checks in the jump button code.
- **ContainerMarker** asks the game's own "does this respawn?" function, the one its location reset uses.
- **StoreAll** sends each item through the function that the game's own Store button uses. Its key hint is one more button in the menu's own row of hints, added while the menu is open.
- **HorseWhistle** asks the game for the last horse you rode and moves it with the function that quest scripts use. With `RunToYou=1` it uses the function behind the script command `PathToReference` and plans a new way when you walk on. It gallops with the switch behind the console command `SetPathSprinting`.
- **UnderwaterCombat** exempts the player from the game's "no combat in water" rule. While a weapon is out, it also answers "not swimming" when the game picks an animation for the player. Everything else still sees a swimming player.
- **BookMarker** adds the symbol to the book's name in the game's memory when you start playing. Names are not written to saves, so it leaves nothing behind.
- **MouseFix** asks the menu what is under the cursor just before a click counts, and moves the highlight there with the list's own function. In the original, a click picks the highlighted row, which can be a different one.
- **ForgeUpgrade** gives the forge menu a copy of the game's recipe list with a few recipes added. They exist only in the DLL's memory and are not game records, so they cannot end up in a save. The item you get is the game's own.
- **VolumeKeys** makes the game ask Windows for a shared keyboard instead of an exclusive one. Key messages that would then reach the game's window are dropped, so that nothing else changes.
- **CalmHorse** makes the function that starts every fight refuse for your horse. The game already refuses there in some cases, for example for a horse that is being ridden.
- **HorseCantDie** adds a "yes" when the game works out whether your horse is "essential", the word for characters that go down instead of dying. The game works this out again on every update, so nothing lasting is changed.
- **FasterIntro** makes every tick of the game's clock longer while the opening quest is between the cart ride and the dragon's attack. Walking, scenes and scripts all follow that clock, so they stay together, and to the game it looks like a lower frame rate. Voices and the opening titles have clocks of their own and get the same speed. The game limits sounds to double speed, and that limit is raised only if you ask for more. Above four times the speed, physics may also take more steps per frame until the fast part is over.
- **ChopWood** looks at the game's own report of what a swing hit, the one that ore veins react to, and adds the firewood with the function behind the scripts' `AddItem`.
- **TwoRings** skips the check for "what is in the way" when you put on a second ring. Both are worn in the game's normal way, so nothing special ends up in your save.
- **FastWait** shortens the one-second pause that the wait menu makes before each hour. Every hour still passes one by one, as before.
- **MemoryFix** skips a second round of releases. When the last user of a texture is gone, the game releases each part of it twice. If the graphics card is still using the texture, that breaks Direct3D's count, and the texture stays in memory until the game is closed.
- **MouseLookFix** replaces the length of the frame by a fixed number in three places. The game multiplies both mouse directions by that length, but divides only left and right by it first.
- **StuckMouseFix** tells the menu that saw a mouse button go down when the button is let go, even if another menu gets that event. It reports this as outside the menu's window, so it never counts as a click.
- **UnlearnedMarker** adds the symbol when a list asks for an item's name. It decides which items count with the enchanting table's own functions. Nothing is written to the item or your save.
- **SkipLogos** empties the setting with the video's name, in memory. The game itself skips the video then.
- **LeftHandKey** takes the spell off and puts it on again with the functions behind the script commands `UnequipSpell` and `EquipSpell`, and weapons with those of the favorites menu.
- **ContainerPreview** adds lines to the text under the crosshair, which the game makes once when you look at something, and draws a background behind them with the menu's own drawing functions. Random loot is decided when a place loads, so it can be read before you open anything. The list only reads: improved items without a stored name show their plain name, because asking the game for the full one would store it.
- **WerewolfRest** changes four bytes in the two scripts that turn werewolves away (`PlayerSleepQuestScript` and, for Survival Mode, `Survival_NeedExhaustion`) while the game reads them into memory. The files and your save stay as they are.
- **HorseStorage** opens the window that the script command `OpenInventory` uses for trading, from the horse's own "use" function, and answers "no" so that you do not get on. When the game puts living horses back to how they were, it asks for that without the part that empties the inventory. The same goes for your horse when you enter a place for the first time.
- **RedNameFix** answers "you" when the list of a container asks who owns an item without an owner of its own, but only in a window in which the game counts nothing as stolen. The game decides that once for the whole container, but compares the price of each item when it picks the colour.
- **CheaperTraining** replaces the one function that works out the price, which the training menu uses both to show it and to take the gold.
- **VampireDrainFix** changes the condition on that part of the five drain spells, in memory, from "Serana is not following" to "the target is not a follower". The game itself uses the second one for the Bloodskal Blade.
- **EffectTimerFix** replaces the code that notices a new second from the effect's age. The age is a 32-bit number that stops growing when a frame is too short to change it. Effects older than 4.5 hours get their own count instead.
- **SpeechStacks** replaces the value of one item in the two places of the trading function that give experience.
- **PlantRegrowth** steps in where a plant grows back. The game takes away its "picked" mark but leaves the note for the save file, so the note is removed as well.
- **PowerCooldowns** changes two bytes in the loop that saves the list of used powers. It went through the list but wrote the first power each time.
- **LootAll** steps in where the game is about to ask for the container window. Locks, keys, traps, scripts and the question of who owns it have been dealt with by then. It goes through the same list the window would show and moves each item with the function behind Take All, then closes the lid.

The code is found by pattern rather than fixed addresses. A feature that does not find exactly what it expects, for example after a game update, switches itself off and leaves the others running.

## Reporting a bug

Include what happened, whether it still happens with that feature set to `0`, and `SkyrimQoL.log`. The log is replaced on each launch, so copy it first.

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
# memoryfix_test, mouselook_test, stuckbuttons_test, unlearned_test, skiplogos_test, lefthand_test,
# preview_test, werewolfrest_test, lootall_test, horsestorage_test, rednamefix_test,
# cheapertraining_test, drainfix_test, effecttimer_test, speechstacks_test, plantregrowth_test, powercooldowns_test, together_test
.\build\fps_test.exe "<path to>\SkyrimSE.exe"

# Runs a small stand-in game with and without the DLL. Parts: names, web, settings
powershell -ExecutionPolicy Bypass -File test\live_test.ps1 -Part names
```

## Credits

The code was written with AI (Claude) and play-tested by jawsawn. BookMarker, MouseFix, ForgeUpgrade, VolumeKeys, CalmHorse, HorseCantDie, FasterIntro, ChopWood, TwoRings, FastWait, MemoryFix, MouseLookFix, StuckMouseFix, UnlearnedMarker, SkipLogos, LeftHandKey, ContainerPreview, WerewolfRest, LootAll, HorseStorage, RedNameFix, CheaperTraining, VampireDrainFix, EffectTimerFix, SpeechStacks, PlantRegrowth and PowerCooldowns are new and have had little play-testing so far. They were tested by running the game's own code outside the game.

This is an unofficial fan project, not affiliated with Bethesda.
