# Changelog

What changes in each version. The format is the one of
[Keep a Changelog](https://keepachangelog.com/en/1.1.0/), and the numbers follow
[Semantic Versioning](https://semver.org/).

## [Unreleased]

### Added

- Windows 10 and 11, as a beta. `play.bat` gets the tools by itself, asks for your
  `.cue` file, builds the game and opens it. It draws with Vulkan, and gives the
  same pictures as Linux, frame by frame. That was tried under Wine: not yet on a
  real Windows, with a graphics card or with somebody at the controller.
- The ZIP file of GitHub works too, without `git clone`.

## [0.3.0] - 2026-12-28

The Succubus, and the books of the Long Library.

### Added

**The new art**

- The Succubus, in the whole fight. She is a demon of the game of 1997, and the new
  art shows her with partial nudity. F10 goes back to the characters of 1997.
- The books that attack in the Long Library: the Magic Tome and the Spellbook.

### Known problems

- Still as in 1997: most of the rooms, nearly all of the inverted castle with its
  bosses, the woman of Scylla, the skeleton that Olrox leaves, the orb of Shaft, the
  Hunting Girl except her sword, and many other enemies.
- In the entrance, some walls still show a block of 1997 after they are broken.
- On Linux it was only tried without a graphics card and without anybody at the
  controller.
- There is no version for Windows.

## [0.2.0] - 2026-12-27

The Alchemy Laboratory with new rooms, eight more bosses, the enemies of four more
areas and the familiars.

### Added

**The new art**

- Rooms: the whole Alchemy Laboratory, 23 of them.
- Bosses: the Doppelganger, the Hippogryph, the Werewolf and the Minotaur,
  Cerberus, Granfaloon, Scylla, and Olrox with his true form. Shaft too.
- The enemies of the Marble Gallery, the Outer Wall, the Long Library and the
  Royal Chapel, and a part of the ones of Olrox's Quarters and of the Colosseum.
- The first six that only live in the inverted castle: the Flying Zombie, the
  Jack O'Bones, the Nova Skeleton, the Cloaked Knight, the Cave Troll and the
  Bitterfly.
- The five familiars, the Librarian and the Ferryman with his boat.
- The map, drawn again from what the game knows of each room, the Game Over screen
  and the text that scrolls after the prologue.

**The game**

- In the new art, the feet of Alucard, Richter and Maria stay on the steps of the
  stairs and on slopes.
- Code for the four areas, the weapons and the items of the Sega Saturn version, and
  for the fight against Maria of the PSP version. It is off, `play.sh` does not
  build it, and it needs those discs.

### Changed

- The new art comes in two files. `./play.sh --update` gets both.
- Wide screen also covers the death of the player and the end of a fight.

### Fixed

- A save room of the entrance had pieces of another room around it. The game of
  1997 had them too.

### Known problems

- Still as in 1997: most of the rooms, nearly all of the inverted castle with its
  bosses, the Succubus, the woman of Scylla, the skeleton that Olrox leaves, the orb of
  Shaft, the Hunting Girl except her sword, and many other enemies.
- In the entrance, some walls still show a block of 1997 after they are broken.
- On Linux it was only tried without a graphics card and without anybody at the
  controller.
- There is no version for Windows.

## [0.1.0] - 2026-12-27

The first public version. The whole PS1 game runs natively, and a part of it has
new art.

### Added

**The game**

- The PlayStation game from the prologue to the endings, with both castles, all
  the bosses, weapons, familiars, movies and music, running without an emulator.
- One command, `./play.sh`, that builds it out of your own disc and opens it.
- macOS on Apple Silicon. Linux x86-64 as a beta.
- Richter from the start, with the name `RICHTER`. Playable Maria for who also
  has the European PSP disc.
- Up to 8 times the original resolution, and widescreen (F2).
- Save anywhere (F5) and go back (F9).
- A 3D view of the rooms (F8), and a debug menu (F1).

**The new art**, drawn over the same game and with a key to go back to 1997 (F3
and F10):

- Alucard, with all his movements, and as a wolf, a bat and an Axe Armor.
- Richter, with his whip and the cross of his special attack, and Dracula in the
  prologue, as a man and as the demon.
- Maria: in the scenes, playable with all her animals, and as the child of the
  prologue.
- The enemies of the entrance and of the Alchemy Laboratory, and the first ones of
  the Marble Gallery: the Warg, the Owl Knight, Blade and Gurkha, the Axe Knight,
  the Slinger and the others. Death, Slogra and Gaibon.
- Rooms: the whole prologue, the entrance of the castle with its forest, sky and
  drawbridge, and the rooms where the game saves and loads.
- The title and the screens to choose a file and write a name.
- The box of the dialogs, with eleven portraits and new letters.
- The panel with the life of Alucard, Richter, Maria and the bosses.
- The letters and the 272 icons of the menu, and Alucard in it.
- Eleven shields and what they call when they are used with the Shield Rod, and
  swords, maces, rods, thrown weapons and food.
- Candles, hearts, coins, bags, chests, subweapons, fire, smoke, magic, the names
  of the areas and the numbers of the damage.

### Known problems

- Most rooms, enemies and bosses still have the original art.
- In the entrance, some walls still show a block of 1997 after they are broken.
- On Linux it was only tried without a graphics card and without anybody at the
  controller.
- There is no version for Windows.

[Unreleased]: https://github.com/eibrunocorrea/castlevania-symphony-of-the-night-hd-remaster/compare/v0.3.0...HEAD
[0.3.0]: https://github.com/eibrunocorrea/castlevania-symphony-of-the-night-hd-remaster/compare/v0.2.0...v0.3.0
[0.2.0]: https://github.com/eibrunocorrea/castlevania-symphony-of-the-night-hd-remaster/compare/v0.1.0...v0.2.0
[0.1.0]: https://github.com/eibrunocorrea/castlevania-symphony-of-the-night-hd-remaster/releases/tag/v0.1.0
