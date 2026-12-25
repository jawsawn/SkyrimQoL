SkyrimQoL 0.27 - thirty-three small improvements in one DLL, no SKSE needed
Checked against game version 1.7.104.0.

  FPS              frame rate up to 120 (or your own limit) with physics at the right speed
  SprintJump       jump while sprinting
  ContainerMarker  "Chest •" means the game's reset never empties this container
  StoreAll         press V in one of your item tabs to put everything in it into the container
  HorseWhistle     press H outdoors to bring the last horse you rode
  UnderwaterCombat use weapons and magic while swimming
  BookMarker       "Lost Legends •" means the book raises a skill or starts a quest
  MouseFix         a click in dialogue and item lists picks the row under the cursor
  ForgeUpgrade     turn weaker versions of leveled gear, such as Chillrend, into the next one
  VolumeKeys       the keyboard's volume and media keys work while the game is in front
  CalmHorse        your horse stays out of fights
  HorseCantDie     your horse goes down and gets up again instead of dying
  FasterIntro      fast-forwards the start of a new game until the dragon attacks
  ChopWood         hit a chopping block with a woodcutter's axe to get firewood
  TwoRings         wear two rings of different kinds, both enchantments work
  FastWait         waiting and sleeping go by five times as fast
  MemoryFix        frees textures that are no longer used, so graphics memory does not fill up
  MouseLookFix     looking up and down is as fast at 120 FPS as at 60, and as left and right
  StuckMouseFix    a click is no longer ignored after another menu opened during the last one
  UnlearnedMarker  "Iron Sword of Embers •" means you can still learn its enchantment
  SkipLogos        no logos at the start (off by default, it still has problems)
  LeftHandKey      press G to put away what your left hand holds, so you can block with your weapon,
                   and again to take it back
  ContainerPreview look at a container or a dead body to see up to six things in it
  WerewolfRest     werewolves get Rested, Well Rested and the family bonuses from sleeping too
  LootAll          hold Shift and press the use button to empty a container or dead body without opening it
  HorseStorage     hold Shift and press the use button on your horse to open its inventory
  RedNameFix       names in a container are red only where taking the item is stealing
  CheaperTraining  trainers cost 10 gold for each level of the skill, so 800 at level 80 instead of 4050
  VampireDrainFix  the Vampire Lord's drain does its full damage with Serana along
  EffectTimerFix   lasting effects like perks and standing stones keep reacting after long play
  SpeechStacks     trading trains Speech for every item of a stack, enchantments included
  PlantRegrowth    plants that have grown back stay that way after loading
  PowerCooldowns   the waiting time of every used power is saved, not only of the last one

INSTALL
  1. If you have the separate versions, delete them from the game folder first:
       SkyrimFPS         dinput8.dll, SkyrimFPS.ini
       SprintJump        X3DAudio1_7.dll
       ContainerMarker   d3dx9_42.dll
       StoreAll          winhttp.dll, StoreAll.ini
     Another mod may use the same file name. Only delete the file if it came from these mods.
  2. Copy hid.dll and SkyrimQoL.ini into the folder that contains SkyrimSE.exe.

SETTINGS
  Open SkyrimQoL.ini. Each feature can be set to 1 (on) or 0 (off). The FPS limit, the symbols
  for containers, books and enchanted items, the keys for StoreAll, HorseWhistle and LeftHandKey, the speed of FasterIntro and
  FastWait, the chance and amount of ChopWood, the price of CheaperTraining are there too. Restart the game after a change.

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
  Take your things out of your horse first (see HorseStorage below).
  Delete hid.dll, SkyrimQoL.ini and SkyrimQoL.log. Saves are not affected.

DID IT LOAD?
  SkyrimQoL.log appears in the game folder with one line per feature: ACTIVE, OFF or DISABLED.
  DISABLED means it did not recognise the game code and left it alone.

GOOD TO KNOW
  StoreAll keeps equipped items, favorites and quest items with you. It does nothing in the All tab,
  in containers that belong to someone else, when pickpocketing, and with followers. The [V] Store All hint shows in the menu where the key works.
  The symbol on a container covers the game's normal reset. A quest or another mod can still empty or remove a container.

  HorseWhistle: the horse appears behind you, it does not gallop in and there is no whistle sound.
  It does nothing indoors, in combat, while swimming or while riding. The game does not remember
  stolen horses, so those never come.
  With RunToYou=1 in SkyrimQoL.ini the horse gallops to you instead and finds its own way around obstacles. If it
  is far away, it starts not far behind you, out of sight. If it gets stuck, it tries again from closer, and in
  the end appears behind you.
  CalmHorse and HorseCantDie are for the last horse you rode, and are undone when you ride another.
  A calm horse stays where it is, and also doesn't fight back or run away. Enemies can still hit it.
  Shadowmere fights as before, but can't die either. Summoned horses can.
  UnderwaterCombat: there are no underwater animations. With a weapon, spell or fists out, your
  character moves in the water as on land. Put them away to swim normally. Only the player can do
  this, and werewolves and vampire lords swim as before.

  BookMarker: the symbol stays after you have read the book. Spell tomes have none. Notes and letters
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

  FasterIntro: nothing is skipped. Horses, scenes, voices and titles all speed up together, so
  voices sound high. The music and the sound of the cart stay normal. You make your character at
  normal speed, and from the dragon's attack on everything is normal again. Loading a save from
  between the two goes fast as well. UntilDragon=0 fast-forwards only the cart ride.
  Speed can be 100 to 1000. Twice as fast takes 60 FPS and four times takes 120; below that it goes
  as fast as it safely can. Above 400 is experimental: the frame rate limit goes up while it is
  fast, and the game moves in bigger jumps. If anything goes wrong, use 400 or less. Mods that
  replace the start of the game have not been tested.

  ChopWood: each hit has a 33% chance to give one firewood, without end. Only the ordinary woodcutter's axe counts, and
  only when you swing it yourself. Sitting down to chop works as before.

  TwoRings: only the ring you put on last is visible on your hand. A third ring replaces the older one.
  The two must be different kinds, such as a gold and a silver ring: with two gold rings, taking off
  one would end the enchantment of both, so the second replaces the first. Only for you, not for
  followers. If you remove this, both rings stay on until you take one off or put on another.

  FastWait: every hour still passes one by one, only the pause between them is shorter.

  MemoryFix is for a bug in game versions 1.7.99 and 1.7.104. In other versions it says DISABLED.

  MouseLookFix is for third person, horses and dragons. First person is not changed. Up and
  down will feel much faster than you are used to, about three times at 120 FPS.

  UnlearnedMarker: in your inventory, containers and shops, not for items lying in the world. The symbol
  goes away once you have learned the enchantment. Items you cannot disenchant, such as most artifacts,
  staves and things you enchanted yourself, have none.

  LeftHandKey: works with spells, one-handed weapons and staves, drawn or sheathed. Your right hand is
  never changed. Your left hand stays empty, also after sheathing, until you press the key again.
  Shields, torches, scrolls and bound weapons stay. It does nothing while sitting, riding or in a menu.
  If you quit the game in between, equip the spell or weapon yourself next time.

  ContainerPreview: most valuable first, counting the whole pile. "+ 3 more" means there are three more kinds.
  Locked containers show nothing until you open the lock. Living people and ash piles show nothing either.
  Looking never changes what you find. Background=0 in SkyrimQoL.ini replaces the dark background with a dot
  before each item. Mods that change the crosshair text or the HUD have not been tested.

  WerewolfRest: works the next time you sleep, also in Survival Mode. As for everyone, sleeping at home gives
  Well Rested without a message, and the Lover Stone still replaces these bonuses. If another mod changes the
  game's sleep script, that script is left alone and the log says so.

  LootAll: while you hold Shift, the prompt says "Take All" instead of "Search" wherever this works. It
  takes the same things as the window's Take All button, and says how much it was. Locked containers
  start lockpicking as usual. Where it says "Steal from" the normal window opens, so nothing is ever stolen by
  accident. Pickpocketing and followers open normally too. Dead bodies are emptied including their clothes.
  Your own storage counts as a container like any other: Shift and use empties it as well.
  It is always Shift, also if you changed the key for running. Mods that replace looting have not been tested.

  HorseStorage: while you hold Shift, the prompt says "Store" instead of "Ride". Each horse has its own inventory.
  The game empties the inventory of most horses when you have not been where they are for some days. This feature
  prevents that, so take your things out before you switch it off or remove the DLL.
  A horse that dies loses them for good once its body is gone: take them from the body, or keep HorseCantDie on.
  Horses that belong to someone else ("Steal") and summoned horses have no storage. The V key of StoreAll does
  not work there. Mods that change horses have not been tested.

  RedNameFix: for containers of people you are on good terms with. There the original game shows everything
  above a small price in red, although taking it is no crime. In containers that say "Steal from" and while
  pickpocketing, names are red as before. So are things in a free container that belong to someone else.
  It only changes the colour, never what counts as stealing, and only in the container window.

  CheaperTraining: above level 50 the original game takes three times as much, and above 75 five times. Here
  the same rule counts for every level. How high a trainer can train you and the five trainings for each
  level of your character stay as they are.

  VampireDrainFix: the drain has a small part that heals you and a big one that only does damage. In the original
  game the big one is switched off for everybody while Serana follows you. Now it is only off for your followers,
  whoever they are. Without the fix, the blast hurts other followers when Serana is not there. Vampiric Drain in
  your normal form and all other spells never had this problem and are not changed.

  EffectTimerFix: lasting effects ask once a second whether their conditions are met, for example whether you still
  wear four pieces of the same armor. The game stops asking when an effect is about 73 hours old at 120 FPS, or 146 at
  60. The fix also works for saves where this has already happened.

  SpeechStacks: the experience is the value shown in the menu times the number. Selling big stacks trains Speech
  much faster than before, so switch it off if that is too much for you.

  PlantRegrowth: a plant that your save file already remembers as picked stays bare until it grows back once more.

REPORTING A BUG
  Send what happened, whether it still happens with that feature set to 0, and SkyrimQoL.log.
