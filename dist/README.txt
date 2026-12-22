SkyrimQoL 0.6 - twelve small improvements in one DLL, no SKSE needed
Checked against game version 1.7.104.0.

  FPS              frame rate up to 120 (or your own limit) with physics at the right speed
  SprintJump       jump while sprinting
  ContainerMarker  "Chest *" means the game's reset never empties this container
  StoreAll         press G in one of your item tabs to put everything in it into the container
  HorseWhistle     press H outdoors to bring the last horse you rode
  UnderwaterCombat use weapons and magic while swimming
  BookMarker       "Lost Legends *" means the book raises a skill or starts a quest
  MouseFix         a click in dialogue and item lists picks the row under the cursor
  ForgeUpgrade     turn weaker versions of leveled gear, such as Chillrend, into the next one
  VolumeKeys       the keyboard's volume and media keys work while the game is in front
  CalmHorse        your horse stays out of fights
  HorseCantDie     your horse goes down and gets up again instead of dying

INSTALL
  1. If you have the separate versions, delete them from the game folder first:
       SkyrimFPS         dinput8.dll, SkyrimFPS.ini
       SprintJump        X3DAudio1_7.dll
       ContainerMarker   d3dx9_42.dll
       StoreAll          winhttp.dll, StoreAll.ini
     Another mod may use the same file name. Only delete the file if it came from these mods.
  2. Copy hid.dll and SkyrimQoL.ini into the folder that contains SkyrimSE.exe.

SETTINGS
  Open SkyrimQoL.ini. Each feature can be set to 1 (on) or 0 (off). The FPS limit and the keys
  for StoreAll and HorseWhistle are there too. Restart the game after a change.

IF ANOTHER MOD ALREADY HAS A hid.dll
  Rename this one to winhttp.dll or dinput8.dll. It works the same under all three names, and no
  others. Use only one copy.

OTHER MODS
  Does not use the file names of SSE Engine Fixes, ENB, ReShade or SKSE.
  FPS switches itself off if SSE Display Tweaks is installed. Switch it off yourself if you use any
  other mod or tool that changes the frame rate limit.
  Mods that replace the container menu, such as SkyUI, have not been tested with StoreAll
  or MouseFix.
  A feature that finds its game code already changed switches itself off. The others keep working.

UNINSTALL
  Delete hid.dll, SkyrimQoL.ini and SkyrimQoL.log. Saves are not affected.

DID IT LOAD?
  SkyrimQoL.log appears in the game folder with one line per feature: ACTIVE, OFF or DISABLED.
  DISABLED means it did not recognise the game code and left it alone.

GOOD TO KNOW
  StoreAll keeps equipped items, favorites and quest items with you. It does nothing in the All tab,
  in containers that belong to someone else, when pickpocketing, and with followers.
  * covers the game's normal reset. A quest or another mod can still empty or remove a container.

  HorseWhistle: the horse appears behind you, it does not gallop in and there is no whistle sound.
  It does nothing indoors, in combat, while swimming or while riding. The game does not remember
  stolen horses, so those never come.
  CalmHorse and HorseCantDie are for the last horse you rode, and are undone when you ride another.
  A calm horse stays where it is, and also doesn't fight back or run away. Enemies can still hit it.
  Shadowmere fights as before, but can't die either. Summoned horses can.
  UnderwaterCombat: there are no underwater animations. With a weapon, spell or fists out, your
  character moves in the water as on land. Put them away to swim normally. Only the player can do
  this, and werewolves and vampire lords swim as before.

  BookMarker: the * stays after you have read the book. Spell tomes have none. Notes and letters
  that start a quest count too, but not those that only continue one. Quest books are known for the
  base game, the expansions and the Anniversary Edition creations. From other mods, only skill books
  are marked.

  MouseFix only acts when the cursor is on a row. If you click beside the list, the highlighted row is
  still picked, as in the original game. It does nothing while you use a controller.

  ForgeUpgrade: at any normal forge, "Chillrend (level 19)" appears if you carry an older version and
  have reached that level. It uses up the old one and nothing else. One step at a time.
  THIS CANNOT BE UNDONE. Make a separate save before the first time.
  Smithing improvements are kept. The new item is not equipped or a favorite. Items that a quest
  still needs are not offered until the quest is over. You gain smithing experience as for any item.
  The levels are those at which the game itself hands out each version. Included:
    Chillrend, Dragonbane, Nightingale Blade, Bow and armor, Shield of Solitude, Gauldur Blackblade
    and Blackbow, The Pale Blade, Mage's Circlet, the Lunar weapons, and Miraak's sword, staff,
    robes and mask. No creations and no items from other mods.
  A few steps are odd in the game itself: Dragonbane for level 27 does less extra damage to dragons
  than the one for level 19 (the one for level 36 does more again), and Miraak's robes are all the same.

  VolumeKeys: the Windows key stays off in the game, as before.

REPORTING A BUG
  Send what happened, whether it still happens with that feature set to 0, and SkyrimQoL.log.
