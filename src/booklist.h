// The books that get a star, by the file they come from and their ID in that file.
// Made from the game's own data: Skyrim, its expansions and the Anniversary Edition creations.
#pragma once
#include <cstdint>

namespace bookmarker {

struct Book { const char* file; uint32_t id; };

// Reading or picking up one of these starts a quest, or it is the note that a quest begins with.
constexpr Book kQuestBooks[] = {
    { "Skyrim.esm", 0x0ED608 },  // Lost Legends
    { "Skyrim.esm", 0x085FE2 },  // Daynas Valen's Journal
    { "Skyrim.esm", 0x0F1C17 },  // Writ of Sealing
    { "Skyrim.esm", 0x0F1C18 },  // Writ of Sealing
    { "Skyrim.esm", 0x0F1C19 },  // Writ of Sealing
    { "Skyrim.esm", 0x0ED441 },  // Ancient Edict
    { "Skyrim.esm", 0x0C1771 },  // The Legend of Red Eagle
    { "Skyrim.esm", 0x0C2987 },  // Red Eagle's Rite
    { "Skyrim.esm", 0x0D0BF6 },  // Eisa's Journal
    { "Skyrim.esm", 0x08AD99 },  // Heddic's Volunruud Notes
    { "Skyrim.esm", 0x0E1A9F },  // Ysolda's Message
    { "Skyrim.esm", 0x0D91D1 },  // Letter from Falk Firebeard
    { "Skyrim.esm", 0x032E72 },  // Boethiah's Proving
    { "Skyrim.esm", 0x0D1955 },  // Eltrys' Note
    { "Skyrim.esm", 0x0E4D6F },  // Sinderion's Field Journal
    { "Skyrim.esm", 0x094D8B },  // Museum Pamphlet
    { "Skyrim.esm", 0x023EE5 },  // Letter from a Friend
    { "Skyrim.esm", 0x0249AF },  // Letter from Quintus Navale
    { "Skyrim.esm", 0x032785 },  // Ruminations on the Elder Scrolls
    { "Skyrim.esm", 0x039654 },  // Arvel's Journal
    { "Skyrim.esm", 0x0C370E },  // Alethius's Notes
    { "Skyrim.esm", 0x093846 },  // Stromm's Diary
    { "Skyrim.esm", 0x08E8FC },  // Staubin's Diary
    { "Skyrim.esm", 0x0A17B0 },  // Treasure Hunter's Note
    { "Skyrim.esm", 0x039FC3 },  // Request from
    { "Skyrim.esm", 0x0A0F46 },  // Letter from Calcemo
    { "Dawnguard.esm", 0x004D5B },  // The Aetherium Wars
    { "Dawnguard.esm", 0x0146DB },  // Katria's Journal
    { "Dawnguard.esm", 0x01A3E0 },  // Unknown Book, Vol. I
    { "Dawnguard.esm", 0x01A3E1 },  // Unknown Book, Vol. II
    { "Dawnguard.esm", 0x01A3E2 },  // Unknown Book, Vol. III
    { "Dawnguard.esm", 0x01A3E3 },  // Unknown Book, Vol. IV
    { "HearthFires.esm", 0x003F7C },  // Consider Adoption
    { "HearthFires.esm", 0x016130 },  // Letter from Jarl <Alias=Jarl> of <Alias=HoldCity>
    { "HearthFires.esm", 0x010BEF },  // Letter from Jarl <Alias=Jarl>
    { "HearthFires.esm", 0x0030A1 },  // Letter from the Steward of <Alias=HoldCity>
    { "Dragonborn.esm", 0x03661A },  // Deathbrand
    { "Dragonborn.esm", 0x033BD8 },  // Ahzidal's Descent
    { "Dragonborn.esm", 0x0331C2 },  // Cultists' Orders
    { "Dragonborn.esm", 0x01E99C },  // Black Book: The Winds of Change
    { "Dragonborn.esm", 0x01E99D },  // Black Book: The Sallow Regent
    { "Dragonborn.esm", 0x01E99E },  // Black Book: Filament and Filigree
    { "Dragonborn.esm", 0x01E99F },  // Black Book: The Hidden Twilight
    { "Dragonborn.esm", 0x016E2D },  // Black Book: Untold Legends
    { "Dragonborn.esm", 0x027A21 },  // Scribbles of a Madman
    { "ccafdsse001-dwesanctuary.esm", 0x000D3A },  // Assembly Line Constructs
    { "ccafdsse001-dwesanctuary.esm", 0x0008C4 },  // Seeks-Ancient-Artifacts' Journal, v1
    { "ccasvsse001-almsivi.esm", 0x00082C },  // Hand Kenro's Note
    { "ccasvsse001-almsivi.esm", 0x00082D },  // Masks of the Tribunal
    { "ccasvsse001-almsivi.esm", 0x000FEF },  // Masks of the Tribunal
    { "ccasvsse001-almsivi.esm", 0x000E6F },  // Letter from Matriarch Drevlan
    { "ccasvsse001-almsivi.esm", 0x000EA2 },  // Letter from Matriarch Drevlan
    { "ccasvsse001-almsivi.esm", 0x000FEE },  // Letter from Matriarch Drevlan
    { "ccasvsse001-almsivi.esm", 0x0BC823 },  // Matriarch Drevlan's Note
    { "ccbgssse001-fish.esm", 0x0008E9 },  // Bounty: Juvenile Mudcrab
    { "ccbgssse001-fish.esm", 0x000E78 },  // Letter on Mudcrab Attacks
    { "ccbgssse001-fish.esm", 0x000ED7 },  // Letter from Viriya
    { "ccbgssse001-fish.esm", 0x000EB0 },  // Fishing Work
    { "ccbgssse001-fish.esm", 0x0009CB },  // Letter from Mila Valentia
    { "ccbgssse001-fish.esm", 0x042E0D },  // Viriya's Hastily Written Letter
    { "ccbgssse001-fish.esm", 0x000BE4 },  // Bounty: Glassfish
    { "ccbgssse001-fish.esm", 0x0008E6 },  // Bounty: Goldfish!
    { "ccbgssse001-fish.esm", 0x000B2E },  // Notice: Fishing Contest
    { "ccbgssse001-fish.esm", 0x0009CD },  // Bounty: Fangtusk
    { "ccbgssse001-fish.esm", 0x000B2C },  // Wanted: Fishing Tutor
    { "ccbgssse001-fish.esm", 0x000B85 },  // Bounty: Lost Wares
    { "ccbgssse001-fish.esm", 0x000B91 },  // Wanted: A Seafood Feast
    { "ccbgssse001-fish.esm", 0x000B2F },  // Bounty: Dwarven Investigation
    { "ccbgssse002-exoticarrows.esl", 0x00081F },  // Letter from Calcelmo
    { "ccbgssse003-zombies.esl", 0x000883 },  // Anonymous Letter
    { "ccbgssse008-wraithguard.esl", 0x000819 },  // Lost Caravan Guard's Note
    { "ccbgssse010-petdwarvenarmoredmudcrab.esl", 0x000806 },  // Notice of Sale - Dwarven Mudcrab
    { "ccbgssse013-dawnfang.esl", 0x000B91 },  // Verrick's Note
    { "ccbgssse013-dawnfang.esl", 0x000CCD },  // Cage Bandit's Note
    { "ccbgssse013-dawnfang.esl", 0x000963 },  // Public Notice
    { "ccbgssse016-umbra.esm", 0x007760 },  // Vigilant's Report
    { "ccbgssse019-staffofsheogorath.esl", 0x00080D },  // Mysterious Note
    { "ccbgssse021-lordsmail.esl", 0x00080D },  // Letter to General Tullius
    { "ccbgssse025-advdsgs.esm", 0x00087B },  // Seducers Bandit Leader's Journal
    { "ccbgssse025-advdsgs.esm", 0x000CD5 },  // Notes on the Blacksmith
    { "ccbgssse025-advdsgs.esm", 0x054047 },  // Note on Amber and Madness Ore
    { "ccbgssse025-advdsgs.esm", 0x19316F },  // A Request to Meet
    { "ccbgssse031-advcyrus.esm", 0x00080B },  // Forebear's Note
    { "ccbgssse031-advcyrus.esm", 0x0008F8 },  // Pirate's Note
    { "ccbgssse031-advcyrus.esm", 0x000809 },  // The Restless
    { "ccbgssse031-advcyrus.esm", 0x00080A },  // Kevon's Note
    { "ccbgssse034-mntuni.esl", 0x000DEB },  // Soran's Journal
    { "ccbgssse035-petnhound.esl", 0x000802 },  // Notice of Sale - Nix-Hound
    { "ccbgssse035-petnhound.esl", 0x000803 },  // Notice of Sale - Nix-Hound
    { "ccbgssse036-petbwolf.esl", 0x000808 },  // Letter from Bolgeir Bearclaw
    { "ccbgssse040-advobgobs.esl", 0x000A4B },  // Letter to Clexius
    { "ccbgssse043-crosselv.esl", 0x000804 },  // Kragrash's Letter
    { "ccbgssse045-hasedoki.esl", 0x000802 },  // Smuggler's Trade Notes
    { "ccbgssse050-ba_daedric.esl", 0x000819 },  // Death of a Crimson Dirk
    { "ccbgssse051-ba_daedricmail.esl", 0x000820 },  // Missing Merchant
    { "ccbgssse052-ba_iron.esl", 0x000823 },  // Nightgate Inn Patron's Note
    { "ccbgssse053-ba_leather.esl", 0x000819 },  // Zaharia's Note
    { "ccbgssse054-ba_orcish.esl", 0x00081A },  // Guard's Dossier: Yakhtu gra-Orkulg
    { "ccbgssse055-ba_orcishscaled.esl", 0x00081C },  // Guard's Dossier: Antonius
    { "ccbgssse056-ba_silver.esl", 0x000816 },  // M'Sharra's Diary
    { "ccbgssse057-ba_stalhrim.esl", 0x000819 },  // Skjol's Journal
    { "ccbgssse058-ba_steel.esl", 0x00081B },  // Suicide at Dragon Bridge
    { "ccbgssse060-ba_dragonscale.esl", 0x000819 },  // The Crimson Dirks, v4
    { "ccbgssse061-ba_dwarven.esl", 0x00081B },  // Looter's Note
    { "ccbgssse062-ba_dwarvenmail.esl", 0x00081B },  // Arena Fan's Note
    { "ccbgssse063-ba_ebony.esl", 0x000819 },  // Letter from Tyra Blood-Fire
    { "ccbgssse064-ba_elven.esl", 0x00081C },  // Guard Dossier: Aesrael
    { "ccbgssse064-ba_elven.esl", 0x00081E },  // Guard's Bounty Letter Draft
    { "ccbgssse067-daedinv.esm", 0x000B66 },  // Stranger's Plea
    { "ccbgssse069-contest.esl", 0x000803 },  // Adonato Leotelli's Journal
    { "ccedhsse002-splkntset.esl", 0x000853 },  // Crypt of the Heart - Draft
    { "cceejsse002-tower.esl", 0x000FDE },  // Hans's Journal
    { "cceejsse004-hall.esl", 0x000C4E },  // Warrior's Challenge
    { "cceejsse004-hall.esl", 0x000DF1 },  // Eydvina's Note
    { "cceejsse004-hall.esl", 0x000DF2 },  // Warrior's Challenge
    { "cceejsse005-cave.esm", 0x0B7AEC },  // Dinner Invitation
    { "cceejsse005-cave.esm", 0x0B7AEE },  // Dinner Invitation
    { "ccffbsse001-imperialdragon.esl", 0x000860 },  // Battle of Champions
    { "cckrtsse001_altar.esl", 0x000805 },  // Rogue's Job Offer
    { "cckrtsse001_altar.esl", 0x000D62 },  // Mysterious Altar
    { "ccmtysse002-ve.esl", 0x000811 },  // Letter to Keeper Carcette
    { "ccpewsse002-armsofchaos.esl", 0x00081A },  // Hyenril's Journal
    { "ccrmssse001-necrohouse.esl", 0x000CF7 },  // Naara's Plea
    { "ccrmssse001-necrohouse.esl", 0x000D1D },  // Naara's Plea
    { "ccrmssse001-necrohouse.esl", 0x000D1E },  // Naara's Plea
    { "ccrmssse001-necrohouse.esl", 0x000CC2 },  // Naara's Journal
    { "ccvsvsse002-pets.esl", 0x00080A },  // For Sale
    { "ccvsvsse002-pets.esl", 0x000826 },  // Notes on Tamed Rabbit
    { "ccvsvsse002-pets.esl", 0x000827 },  // Halvar's Journal
    { "ccvsvsse002-pets.esl", 0x000828 },  // Thief's Journal
};

// Skill books, all in Skyrim.esm. The game forgets that a book taught a skill once it has been read, so its
// own "teaches a skill" mark is not enough.
constexpr uint32_t kSkillBooks[] = {
    0x01AFEA,  // 2920, Frostfall, v10
    0x01AFE9,  // 2920, Hearth Fire, v9
    0x01B01F,  // 2920, Last Seed, v8
    0x01AFF7,  // 2920, MidYear, v6
    0x01AFD9,  // 2920, Morning Star, v1
    0x01B017,  // 2920, Rain's Hand, v4
    0x01B025,  // 2920, Second Seed, v5
    0x01B010,  // 2920, Sun's Dawn, v2
    0x01AFDF,  // A Dance in Fire, v2
    0x01B00D,  // A Dance in Fire, v6
    0x01B00E,  // A Dance in Fire, v7
    0x01AFC4,  // A Game at Dinner
    0x01AFEE,  // A Hypothetical Treachery
    0x02F838,  // A Tragedy in Black
    0x01B01C,  // Advances in Lockpicking
    0x01ACE6,  // Aevar Stone-Singer
    0x02F83C,  // Battle of Red Mountain
    0x01AFDC,  // Battle of Sancre Tor
    0x01B012,  // Before the Ages of Man
    0x01AFD6,  // Beggar
    0x01B023,  // Biography of the Wolf Queen
    0x01B236,  // Breathing Water
    0x02F83B,  // Catalogue of Armor Enchantments
    0x02F83A,  // Catalogue of Weapon Enchantments
    0x01AFD1,  // Cherim's Heart
    0x01AFF8,  // Chimarvamidium
    0x01AFC9,  // Daughter of the Niben
    0x01AFC7,  // De Rerum Dirennis
    0x01AFDD,  // Death Blow of Abernanit
    0x02F837,  // Enchanter's Primer
    0x01B008,  // Father Of The Niben
    0x01AFDA,  // Fire and Darkness
    0x02F836,  // Guide to Better Thieving
    0x01AFF6,  // Hallgerd's Tale
    0x01AFD2,  // Heavy Armor Forging
    0x01AFC8,  // Herbalist's Guide to Skyrim
    0x01AFEC,  // Horror of Castle Xyr
    0x01B001,  // Ice and Chitin
    0x01B00F,  // Incident at Necrom
    0x01B002,  // Jornibret's Last Dance
    0x01AFE5,  // King
    0x01AFCF,  // Last Scabbard of Akrash
    0x01B021,  // Legend of Krately House
    0x01AFD0,  // Light Armor Forging
    0x01AFE8,  // Liminal Bridges
    0x01AFE6,  // Mace Etiquette
    0x01AFC5,  // Mannimarco, King of Worms
    0x01B013,  // Mystery of Talara, Part 4
    0x01B018,  // Mystery of Talara, v 2
    0x01AFF0,  // Mystery of Talara, v3
    0x01AFE4,  // Night Falls on Sentinel
    0x01AFF9,  // Orsinium and the Orcs
    0x01B01B,  // Proper Lock Design
    0x01B022,  // Purloined Shadows
    0x01B015,  // Racial Phylogeny
    0x01AFCC,  // Reality & Other Falsehoods
    0x01AFED,  // Response to Bero's Speech
    0x01B004,  // Rislav The Righteous
    0x01B020,  // Sacred Witness
    0x01AFCB,  // Sithis
    0x01AFDB,  // Song Of Hrormir
    0x01AFC6,  // Song of the Alchemists
    0x01B01D,  // Surfeit of Thieves
    0x01AFCE,  // The Armorer's Challenge
    0x01AFEF,  // The Art of War Magic
    0x01B009,  // The Black Arrow, v2
    0x01B011,  // The Black Arts On Trial
    0x01B00A,  // The Buying Game
    0x01AFE7,  // The Doors of Oblivion
    0x01B016,  // The Exodus
    0x01B005,  // The Gold Ribbon of Merit
    0x01AFE3,  // The Importance of Where
    0x01AFFA,  // The Knights of the Nine
    0x01AFE2,  // The Legendary Sancre Tor
    0x01B019,  // The Locked Room
    0x01AFCD,  // The Lunar Lorkhan
    0x01B26D,  // The Marksmanship Lesson
    0x01AFDE,  // The Mirror
    0x01B000,  // The Rear Guard
    0x01AFD5,  // The Red Kitchen Reader
    0x01B003,  // The Refugees
    0x01AFEB,  // The Warrior's Charge
    0x01B01A,  // The Wolf Queen, v1
    0x01AFBF,  // Thief
    0x01B276,  // Three Thieves
    0x02F839,  // Twin Secrets
    0x01B007,  // Vernaccus and Bourlor
    0x01AFE0,  // Warrior
    0x01B014,  // Withershins
    0x01AFD8,  // Words and Philosophy
};

}  // namespace bookmarker
