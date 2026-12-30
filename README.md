<h1 align="center">Symphony of the Night HD Remaster</h1>

<p align="center">
  An unofficial fan project. Free, and not for profit.
</p>

<p align="center">
  <a href="../../releases"><img src="https://img.shields.io/badge/version-0.4.0-8b1e2d" alt="Version 0.4.0"></a>
  <a href="CHANGELOG.md"><img src="https://img.shields.io/badge/changelog-what%20is%20new-3b3552" alt="Changelog"></a>
  <a href="LICENSE"><img src="https://img.shields.io/badge/code-AGPL--3.0-3b3552" alt="Code under the AGPL-3.0"></a>
</p>

<p align="center"><b>English</b> · <a href="README.pt-BR.md">Português do Brasil</a></p>

<p align="center">
  <picture>
    <source media="(max-width: 600px)" srcset="docs/media/opening-still.jpg">
    <img src="docs/media/opening.webp" alt="Richter faces Dracula in the throne room of Symphony of the Night. A bright line crosses the screen: on one side the 1997 pixel art, on the other the new HD art of the same moment.">
  </picture>
</p>

*Castlevania: Symphony of the Night* (SOTN, PlayStation, 1997), running natively on Mac, and on Windows and Linux in beta, with its heroes, many of its bosses and enemies, and its first two areas repainted in HD. There is no emulator: it is the original game code, rebuilt in C and compiled for your computer. One key takes you back to 1997, even in the middle of a fight.

> [!IMPORTANT]
> **It stands on [sotn-decomp](https://github.com/Xeeynamo/sotn-decomp).** Xeeynamo and dozens of contributors spent years turning the game back into source code. Without them there is no port and no remaster. It runs thanks to [psyz](https://github.com/Xeeynamo/psyz), also by Xeeynamo. All the names are in [CREDITS.md](CREDITS.md). Neither project took part in this one, and neither endorses it.

## Get started

You need two things: a **Mac with Apple Silicon** (or Windows or Linux, in beta) and **your own disc of the game**, the United States version for PlayStation (`SLUS-00067`), as a `.cue` file with its `.bin` files beside it. There are no game files in this repository.

On a Mac, the tools come with `xcode-select --install` and `brew install cmake go rust`. On Linux, the script tells you what to install with apt, dnf or pacman. Then:

```sh
git clone https://github.com/eibrunocorrea/castlevania-symphony-of-the-night-hd-remaster.git
cd castlevania-symphony-of-the-night-hd-remaster
./play.sh "/path/to/your/game.cue"
```

**On Windows 10 or 11** there is nothing to install before: [download the ZIP file](../../archive/refs/heads/main.zip), unpack it in a folder with a short name, such as `C:\sotn`, and open `play.bat` with two clicks. It gets the tools, asks for your `.cue` file and does the rest. The tools stay in `C:\sotn-msys2`, 3 GB: to take them away, delete that folder. Where this page says `./play.sh`, write `play.bat`. [More about Windows](BUILDING.md#windows).

<img src="docs/media/windows.jpg" width="560" alt="The game in a window of Windows 11: Alucard strikes in the entrance corridor, with zombies coming up behind him.">

**The new art is a separate pack** (about 2.4 GB, in two files), and the script downloads it by itself, from the [release](../../releases). The game is the part that you must have.

The first time, the script also checks your tools and your disc, takes the game out of the disc and builds it. Then the title screen opens. It took about 2 minutes on a Mac mini M4, plus the download, and it uses about 5.5 GB of disk. After that, `./play.sh` just opens the game.

`./play.sh --no-art` plays with the art of 1997, and `./play.sh --update` gets the newest version. The rest is in [BUILDING.md](BUILDING.md).

To play as Alucard, start a New Game with any name. The name `RICHTER` plays as Richter, and `MARIA` as Maria, who [also needs a PSP disc](#playing-as-maria).

| System | |
|---|---|
| macOS on Apple Silicon | the main system, where it is made |
| Linux x86-64 | beta, tested on an NVIDIA card, by scripts and without its window. Tell us how it goes |
| Steam Deck, WSL | should work, not tested |
| Windows 10 and 11, x86-64 | beta, tested on two computers with Windows 11 (GeForce RTX 3080 and RTX 4070 Ti), with the game playing by itself and nobody at the controller. It needs a graphics card with Vulkan. [Tell us how it goes](../../issues/new/choose) |

**Known problem of version 0.4.0, only on Windows:** the game closes when you go into the room of Beelzebub, in the Necromancy Laboratory of the inverted castle. The next version corrects it. Until then, leave that room for later.

**Known problem of version 0.4.0:** once in a while, the game closes when you open the map right after you go into a new room or another area. We saw it on Linux, and Windows and macOS have the same code. The next version corrects it. Until then, wait two seconds before you open the map. What you saved before it closed is safe.

**On this page:** [the heroes](#three-heroes-alucard-richter-and-maria) · [the castle](#the-castle) · [the bosses](#the-bosses) · [the gallery](#the-gallery) · [how the art is made](#from-sprite-to-painting) · [what is missing](#what-is-still-missing) · [roadmap](#roadmap) · [credits](#credits-and-rights)

## Before and after

Every clip was played twice in the game with the same button presses, once with each set of art, so what you compare is the same frame. Only the labels, the crop, the loop and the sweeping line were added outside the game.

The scenes were set up with test commands: the place, the equipment and, for the demon, how much health Dracula had left.

## Three heroes: Alucard, Richter and Maria

### Alucard

Every move and every shape: the wolf, the bat, the mist and the Axe Armor. Here, the Crissaegrim against a Warg.

<picture>
  <source media="(max-width: 600px)" srcset="docs/media/alucard-still.jpg">
  <img src="docs/media/alucard.webp" alt="Alucard runs down the entrance corridor and cuts down a giant wolf while a bright line turns the 1997 art into the new one.">
</picture>

### Richter

The whole move set, with a Vampire Killer that is now a braided rope from the handle to the star, bending through the same points as the original.

<picture>
  <source media="(max-width: 600px)" srcset="docs/media/richter-still.jpg">
  <img src="docs/media/richter.webp" alt="Side by side, 1997 and HD: Richter cracks the Vampire Killer against a giant wolf and then spins the whip around himself.">
</picture>

### Playing as Maria

Yes, you can. She comes from the PSP version, *The Dracula X Chronicles*, so she also needs your own European PSP disc (`ULES-00841`). Without it, the game builds without her.

```sh
./play.sh --psp "/path/to/the/psp.iso"
```

<picture>
  <source media="(max-width: 600px)" srcset="docs/media/maria-still.jpg">
  <img src="docs/media/maria.webp" alt="Side by side, 1997 and HD: Maria sends out her white owl, which strikes and flies back to her hand.">
</picture>

## The castle

The rooms are repainted over the same collision and the same doors, layer by layer, so the windows still open and the lightning still lights the walls.

### The prologue

<picture>
  <source media="(max-width: 600px)" srcset="docs/media/prologue-still.jpg">
  <img src="docs/media/prologue.webp" alt="Richter climbs the broken stairs of the prologue under a red moon and enters the hall, while a bright line turns the 1997 rooms into the painted ones.">
</picture>

### The entrance corridor

<picture>
  <source media="(max-width: 600px)" srcset="docs/media/corridor-still.jpg">
  <img src="docs/media/corridor.webp" alt="Alucard stands in the entrance corridor while a bright line slowly turns the 1997 room into the painted one.">
</picture>

## The bosses

### Dracula

"What is a man?" The conversation of the prologue, with its portraits.

<picture>
  <source media="(max-width: 600px)" srcset="docs/media/dracula-still.jpg">
  <img src="docs/media/dracula.webp" alt="Side by side, 1997 and HD: Dracula talks from his throne and throws his glass away while Richter listens, with the portrait of the speaker above.">
</picture>

Beat him, and he stops being a man.

<picture>
  <source media="(max-width: 600px)" srcset="docs/media/demon-still.jpg">
  <img src="docs/media/demon.webp" alt="Side by side, 1997 and HD: Dracula burns away and a huge winged demon rises in his place, while the throne room breaks into pieces.">
</picture>

### Death

<picture>
  <source media="(max-width: 600px)" srcset="docs/media/death-still.jpg">
  <img src="docs/media/death.webp" alt="Side by side, 1997 and HD: Death floats before a blue vortex, rips the equipment off Alucard and vanishes.">
</picture>

### Slogra and Gaibon

<picture>
  <source media="(max-width: 600px)" srcset="docs/media/slogra-gaibon-still.jpg">
  <img src="docs/media/slogra-gaibon.webp" alt="Side by side, 1997 and HD: Gaibon drops from the sky next to Slogra, who fires from his spear.">
</picture>

### And if Richter loses

In the prologue, a twelve year old Maria comes running to save him. She has new art too.

<picture>
  <source media="(max-width: 600px)" srcset="docs/media/child-maria-still.jpg">
  <img src="docs/media/child-maria.webp" alt="Side by side, 1997 and HD: young Maria runs in, sees Richter on the ground, and kneels to pray.">
</picture>

## The gallery

### The eleven portraits of the conversations

<picture>
  <source media="(max-width: 600px)" srcset="docs/media/portraits-phone.jpg">
  <img src="docs/media/portraits.jpg" alt="The eleven conversation portraits, 1997 beside HD: Alucard, Richter, Maria, Dracula, Death, Richter possessed, Lisa, Succubus, the Librarian, the Ferryman and Shaft.">
</picture>

### The enemies of the entrance

<picture>
  <source media="(max-width: 600px)" srcset="docs/media/enemies-phone.jpg">
  <img src="docs/media/enemies.jpg" alt="Enemies of the castle entrance as they show in the game, 1997 beside HD: zombie, bloody zombie, Bone Scimitar, two kinds of merman, bat, Owl Knight, Blade, Gurkha and Warg.">
</picture>

### The items

A few of the inventory icons. There are 272 of them.

<picture>
  <source media="(max-width: 600px)" srcset="docs/media/icons-phone.jpg">
  <img src="docs/media/icons.jpg" alt="Twenty-four inventory icons, 1997 beside HD: swords, shields, armor, cloaks, rings, relics, potions and food.">
</picture>

### The shop of the Long Library

<picture>
  <source media="(max-width: 600px)" srcset="docs/media/shop-phone.jpg">
  <img src="docs/media/shop.jpg" alt="The Librarian at his desk and the list of what he sells, 1997 beside HD: the frames, the letters, the potion on the desk and the two of them.">
</picture>

## From sprite to painting

<picture>
  <source media="(max-width: 600px)" srcset="docs/media/how-phone.jpg">
  <img src="docs/media/how.jpg" alt="Death in the same pose three times: the 1997 sprite, the painting laid over the outline of the sprite, and the painting in the running game.">
</picture>

The pose, the size and the place on the screen come from the 1997 sprite. The painting has to fit on top of it, or the hits would not look right.

The paintings start from the original sprites and from the official art of the game. They were generated with an AI image tool, then corrected and fitted to the game frame by frame. They were not painted by hand.

## What the port does: widescreen, 8x resolution, save anywhere

* **The same game underneath.** The art changes what is drawn, not what happens. For every clip above, the log that the game writes every 20 frames was compared between the two runs, and it was the same.
* **Then and now on a key.** <kbd>F10</kbd> switches the characters and <kbd>F3</kbd> the rooms.
* **High resolution**, up to 8 times the original, also with the original art.
* **Widescreen** on <kbd>F2</kbd>.
* **Save anywhere** with <kbd>F5</kbd>, and go back with <kbd>F9</kbd>.
* **A 3D view** on <kbd>F8</kbd>, just because.

## What is still missing

Most of the rooms, and nearly all of the inverted castle. This is version 0.4.0, and it is better that you know before you build it.

| | New art in 0.4.0 |
|---|---|
| Alucard, with his wolf, bat, mist and Axe Armor | yes |
| Richter, with the whip and the cross | yes |
| Maria | yes, with all her animals |
| Young Maria, in the prologue | yes, with the four guardians that answer her |
| The five familiars | yes |
| Dracula in the prologue | yes, as a man and as the demon |
| Rooms | the prologue, the whole castle entrance, the whole Alchemy Laboratory (23 rooms) and the save rooms of the normal castle |
| Other bosses | Death, Slogra and Gaibon, the Succubus (with partial nudity), the Doppelganger, the Hippogryph, the Werewolf and the Minotaur, Cerberus and Granfaloon. Scylla, except the woman. Olrox, his true form and the skeleton at the end. Shaft, without his orb |
| Enemies, area by area | the castle entrance, the Alchemy Laboratory, the Marble Gallery, the Outer Wall, the Long Library and the Royal Chapel, with an exception here and there, such as the Hunting Girl, who only has a new sword |
| Olrox's Quarters, the Colosseum and the Clock Tower | a part of the enemies, such as the Blade Master, the Valhalla Knight, the Hammer, the Grave Keeper, the prisoners and the Vandal Sword |
| Inverted castle | six enemies of its own, such as the Jack O'Bones and the Cave Troll, and the ones that also live in the areas above. Not the rooms, not the bosses |
| Talking characters | the eleven portraits. In the rooms, also the Librarian, the Ferryman and the Succubus |
| Weapons, items and magic | a part: the shields and their Shield Rod spells, the two-handed swords, the maces and rods, the weapons you throw, the 41 foods, and all the 272 inventory icons |
| Life bars, dialogue box, menus and map | yes, with the title, save, name and Game Over screens, the shop of the Librarian and what doors and relics tell |
| All the rest | no, it looks as it did in 1997 |

## Roadmap

In this order, with no dates:

1. The rooms of the Marble Gallery, and the bosses that are missing.
2. The rest of the castle, area by area, and then the inverted one.
3. The areas that only the Sega Saturn version had.
4. The fight against Maria, from the PSP version.

What enters in each version is in the [changelog](CHANGELOG.md).

## Questions

**Is there a Symphony of the Night remake?**
Not an official one: as of December 2026, Konami has not announced any. This project is not a remake either. A remake builds the game again from zero. Here the game is the one from 1997, with its code rebuilt and its art repainted on top, so the rooms, the enemies, the damage and the timing are the same.

**Is this an emulator, a decompilation or a recompilation?**
It is a native port made from a decompilation: the machine code of the disc was turned back into C, and that C is compiled for your computer. A recompilation translates the machine code automatically, and an emulator imitates the console while you play.

**Can I use the new art in an emulator, as an HD texture pack?**
No. It is made for this port, frame by frame, and emulators do not read it.

## Credits and rights

* **The game belongs to Konami.** *Castlevania*, *Symphony of the Night*, the characters, the art and the music are Konami's. This project is not made, approved or sponsored by Konami, and does not have its permission.
* **The code** comes from [sotn-decomp](https://github.com/Xeeynamo/sotn-decomp) and its contributors, and the port runs on [psyz](https://github.com/Xeeynamo/psyz). See [CREDITS.md](CREDITS.md).
* **No profit.** Nothing is sold, there are no ads, and donations are not accepted.
* **License.** The code is under the [AGPL-3.0](LICENSE), and the parts from other projects keep their own licenses. No license here covers the game, its characters or its trademarks.

The full text is in [DISCLAIMER.md](DISCLAIMER.md). If you love this game, buy it: that is also what you need to play this.
