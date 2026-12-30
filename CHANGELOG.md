# Changelog

What changes in each version. The format is the one of
[Keep a Changelog](https://keepachangelog.com/en/1.1.0/), and the numbers follow
[Semantic Versioning](https://semver.org/).

## [Unreleased]

## [0.5.0] - 2026-12-30

The teleport rooms, the lights that you break, and two crashes in the fight with
Beelzebub.

### Added

- The five teleport rooms of the normal castle, with the bones on the floor that fly
  when you travel.
- The vases, jars, busts and candelabra that were new only in the prologue now have
  their new art in sixteen areas of the two castles.
- The lights that you break: the torches, candlesticks, braziers and lamps of sixteen
  areas of the two castles, with their flames. The Life Max Up too.
- Slogra and Gaibon also have their new art in the Cave of the inverted castle, where
  they come back.

### Fixed

- With the new art, the game could close when you opened the map right after you went
  into a new room, or at the start of an area. It happened now and then, on Linux too.
- On Windows, the game closed when you went into the room of Beelzebub. This update
  builds the whole game again there, so it takes a few minutes.
- The game could close by itself at the moment in which Beelzebub dies, in the
  Necromancy Laboratory. It happened in all the versions before this one.
- On Linux with a compiler older than clang 19, such as the one of Ubuntu 24.04, parts
  of the game read what was left in the memory, and could behave in another way each
  time. This update builds the whole game again there too.
- F5 in the room behind the gears of the Clock Tower: going back closed its door, and
  there was no way out. Now you find it open, also with the saves already made there.
- F5 below the secret elevator of the Outer Wall: going back left the elevator up, and
  only the Mist could leave that room. The saves already made there work too.
- F5 on the boat that needs the Merman Statue, where it arrives: going back put you at
  the dock that it had left from. Now you stay on land.

### Known problems

- Still as in 1997: most of the rooms, nearly all of the inverted castle with its
  bosses, the woman of Scylla, the orb of Shaft, the Hunting Girl except her sword,
  the scene after Dracula, and many other enemies.
- In the entrance, the trapdoor still has a part of 1997 while it is open. In the
  shop, so do the pictures of the enemies.
- On Windows, with the fixes of this version, 638 games played by scripts went well on
  a GeForce RTX 3080, without a window. Nobody has listened to the sound, used a
  controller, watched the window of this version or played a long game by hand there.
  Windows 10, cards of AMD and Intel, and screens of more than 60 Hz are not tested.
- On Linux it ran on an NVIDIA card, but without showing its window. Nobody has
  played it there with a window and a controller yet.

## [0.4.0] - 2026-12-30

Windows, in beta. Also the shop of the Long Library, the Grave Keeper, the skeleton
of Olrox, and saves that work next to a save point and after a boss.

### Added

**The game**

- Windows 10 and 11, as a beta. `play.bat` gets the tools by itself, asks for your
  `.cue` file, builds the game and opens it. It draws with Vulkan, and the game goes
  the same as on Linux, frame by frame. It was tried on two computers: Windows 11,
  with a GeForce RTX 3080 and with an RTX 4070 Ti, with the game playing by itself.
- The ZIP file of GitHub works too, without `git clone`, on Windows as well.

**The new art**

- Enemies: the Grave Keeper of the Colosseum, the prisoners of Olrox's Quarters, the
  Vandal Sword of the Clock Tower, and the skeleton that Olrox leaves.
- The corridor of the zombies in the entrance, when you come back to it later.
- In the entrance and in the Alchemy Laboratory, the stones, walls and floors that
  break, also while they are breaking, and the walls around the doors that open.
- The shop of the Long Library, what the save points ask, and what doors and relics
  tell: all with the letters and the frames of the new menu.
- The words that come up during the game: Level up, Life max up, Heart max up, Got an
  item, and the ones for poison, curse, stone, guard, and what gets stronger, weaker
  or protected.

### Changed

- Maria points with her finger in her three blows, as in 1997. Her arm was too long,
  and her hand was open.
- The spines of the books that attack in the Long Library look like the ones of
  books.
- In the Alchemy Laboratory, the panels around the lightning lost a gray veil, and the
  crossed beams lost their seams. The shield in the passages between two areas has its
  two halves together.
- The Blade Soldier has blue stars of four points around his sword, as in 1997, and
  not small squares.

### Fixed

- Going back (F9) to a state saved in a save room left the room without its save
  point: it did not save nor heal until you went out and came back. The coffin of
  the nightmare did not work either.
- Going back to a state saved right after a boss brought the boss back, and could
  lose its Life Max Up for good. Now the boss stays beaten and the prize is there. F5
  waits for the prize to fall before it saves, and says so.
- F5 right after freeing Richter made a save in which the fight never ended. Now it
  goes on to the talk that comes next, also with the saves already made.
- In the seconds after beating the Succubus, Shaft or Dracula, F5 says that it cannot
  save yet. It said that it had saved, and going back did the fight again.
- F5 before the talk that comes after the Hippogryph, or after the Minotaur and the
  Werewolf, lost that talk, and with it a part of what the Librarian sells. The saves
  already made get it back.
- F5 on a boat of the Underground Caverns: going back left you in the river, and who
  had no relic to jump out of it died over and over. Now you are on the boat again,
  also with the saves already made there.
- F5 did not work in the room of the Librarian after his shop.
- In the talks, the number of the life was drawn over the face of who speaks.
- On a 60 Hz screen, the game went twice as fast while its window was minimized, or
  if the settings of the graphics driver do not let it wait for the screen.
- The candles in front of light walls could hardly be seen. They show again, with the
  orange holder of 1997.
- The shadow that the Warg leaves when it dies was white on Linux.
- On Linux, the game kept about 340 MB of paintings that it had already used.

### Known problems

- On Windows, the game closes when you go into the room of Beelzebub, in the
  Necromancy Laboratory of the inverted castle.
- Once in a while, the game closes when you open the map right after you go into a
  new room or another area. We saw it on Linux, and Windows and macOS have the same
  code. Until the next version, wait two seconds before you open the map.
- Still as in 1997: most of the rooms, nearly all of the inverted castle with its
  bosses, the woman of Scylla, the orb of Shaft, the Hunting Girl except her sword,
  and many other enemies.
- In the entrance, the trapdoor still has a part of 1997 while it is open. In the
  shop, so do the pictures of the enemies.
- On Linux it ran on an NVIDIA card, but without showing its window. Nobody has
  played it there with a window and a controller yet.
- On Windows, nobody has played it with a controller or listened to the sound yet.
  Windows 10, cards of AMD and Intel, screens of more than 60 Hz and Maria are not
  tested.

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

[Unreleased]: https://github.com/eibrunocorrea/castlevania-symphony-of-the-night-hd-remaster/compare/v0.5.0...HEAD
[0.5.0]: https://github.com/eibrunocorrea/castlevania-symphony-of-the-night-hd-remaster/compare/v0.4.0...v0.5.0
[0.4.0]: https://github.com/eibrunocorrea/castlevania-symphony-of-the-night-hd-remaster/compare/v0.3.0...v0.4.0
[0.3.0]: https://github.com/eibrunocorrea/castlevania-symphony-of-the-night-hd-remaster/compare/v0.2.0...v0.3.0
[0.2.0]: https://github.com/eibrunocorrea/castlevania-symphony-of-the-night-hd-remaster/compare/v0.1.0...v0.2.0
[0.1.0]: https://github.com/eibrunocorrea/castlevania-symphony-of-the-night-hd-remaster/releases/tag/v0.1.0
