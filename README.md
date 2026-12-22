# SkyrimQoL

Six small improvements for Skyrim Special/Anniversary Edition in a single DLL. No SKSE, no plugins, and each feature can be switched off.

| Feature | What it does |
|---|---|
| **FPS** | Raises the frame rate limit to 120 (or your own value) and keeps physics at the right speed |
| **SprintJump** | Lets you jump while sprinting |
| **ContainerMarker** | Shows `Chest *` for containers that the game's reset never empties |
| **StoreAll** | Press `G` in one of your item tabs to put everything in it into the open container |
| **HorseWhistle** | Press `H` outdoors to bring the last horse you rode |
| **UnderwaterCombat** | Lets you use weapons and magic while swimming |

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
| `[Features]` `FPS`, `SprintJump`, `ContainerMarker`, `StoreAll`, `HorseWhistle`, `UnderwaterCombat` | `1` | `1` on, `0` off |
| `[FPS]` `FPSLimit` | `120` | Maximum frame rate, `0` for no limit (not recommended) |
| `[FPS]` `VSync` | `0` | `1` keeps the game's own VSync setting |
| `[StoreAll]` `Key` | `G` | One letter or digit |
| `[HorseWhistle]` `Key` | `H` | One letter or digit |

## Other mods

- If another mod already has a `hid.dll`, rename this one to `winhttp.dll` or `dinput8.dll`. It works the same under those three names, and no others.
- It does not use the file names of SSE Engine Fixes, ENB, ReShade or SKSE.
- FPS switches itself off when SSE Display Tweaks is installed. Switch it off yourself if anything else changes your frame rate limit.
- Mods that replace the container menu, such as SkyUI, have not been tested with StoreAll.

## Good to know

- StoreAll leaves equipped items, favorites and quest items with you. It does nothing in the "All" tab, in containers that belong to someone else, when pickpocketing, and with followers. Keyboard only.
- `*` covers the game's normal reset. A quest or another mod can still empty or remove a container. Containers created during play are never marked.
- Sprint jumps may reach places the game did not intend.
- HorseWhistle places the horse behind you. It does not gallop in, and there is no whistle sound. It does nothing indoors, in combat, while swimming or while riding. The game does not remember stolen horses, so those never come.
- UnderwaterCombat adds no animations. With a weapon, spell or fists out, your character moves in the water as on land. Put them away to swim normally. Only the player can do this; werewolves and vampire lords swim as before.

## How it works

The game loads `hid.dll` at start, so Windows picks up this one from the game folder. It passes every call on to the real Windows file and changes the running game's memory. No game files are changed.

- **FPS** turns off the game's own limiter, limits the frame rate itself, and sets the physics step to the real length of each frame.
- **SprintJump** removes the two sprint checks in the jump button code.
- **ContainerMarker** asks the game's own "does this respawn?" function, the one its location reset uses.
- **StoreAll** sends each item through the function that the game's own Store button uses.
- **HorseWhistle** asks the game for the last horse you rode and moves it with the function that quest scripts use.
- **UnderwaterCombat** exempts the player from the game's "no combat in water" rule. While a weapon is out, it also answers "not swimming" when the game picks an animation for the player. Everything else still sees a swimming player.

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
# Also: sprintjump_test, containermarker_test, storeall_test, horsewhistle_test,
# underwatercombat_test, together_test
.\build\fps_test.exe "<path to>\SkyrimSE.exe"

# Runs a small stand-in game with and without the DLL. Parts: names, web, settings
powershell -ExecutionPolicy Bypass -File test\live_test.ps1 -Part names
```

## Credits

The code was written with AI (Claude) and play-tested by jawsawn.

This is an unofficial fan project, not affiliated with Bethesda.
