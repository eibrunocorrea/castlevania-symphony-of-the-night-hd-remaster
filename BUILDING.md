# Building and playing

```sh
git clone https://github.com/eibrunocorrea/castlevania-symphony-of-the-night-hd-remaster.git
cd castlevania-symphony-of-the-night-hd-remaster
./play.sh "/path/to/your/game.cue"
```

That is all, the first time. From then on, `./play.sh` opens the game.

| System | State |
|---|---|
| macOS (Apple Silicon) | played daily |
| Linux x86-64 | beta: runs on Ubuntu 24.04 and Fedora 43, tested without a graphics card. [Tell us how it goes](../../issues/new/choose) |
| Steam Deck, WSL | should work, not tested |
| Windows | planned |

## What you need

* **Your copy of the game**: PlayStation, United States version, `SLUS-00067`,
  as a `.cue` file with its `.bin` files next to it. Other versions do not work.
  The files can be in any folder, and stay there: the game reads the music from
  them.
* **The build tools.** `play.sh` tells you what is missing and the command that
  installs it, with Homebrew, apt, dnf or pacman. On a Mac it is:

  ```sh
  xcode-select --install
  brew install cmake go rust
  ```

  On Linux, playing also needs a graphics card with a Vulkan driver.
* **Memory**: the game takes up to about 3 GB with the new art at the default
  resolution. `--scale 3` takes less.
* **Space**: about 5.5 GB when everything is ready, and 8 GB while it gets there.

## What play.sh does

1. Checks the tools and your disc, before anything else.
2. Downloads psyz, SDL and Dear ImGui, and applies [patches/](patches/README.md).
3. Takes the files out of your disc and builds the game with them.
4. Downloads the new art (about 2.4 GB) from the newest release and checks that it
   arrived whole.
5. Makes the light of the blades out of your disc.
6. Opens the game.

On a Mac mini M4 that was two minutes, plus the download of the art. If it stops, it
says why; run it again and it goes on from there. The whole log is in
`build/play/log.txt`.

| Option | |
|---|---|
| `--no-art` | the original art, and no download of the new one |
| `--update` | the newest version of the game and of the art |
| `--psp "/path/to/the/psp.iso"` | adds playable Maria, see below |
| `--art-pack "/path/to/sotn-hd-art.zip"` | the new art from a file, with its `.sha256` and the other files of the art next to it |
| `--build-only` | gets everything ready and does not open the game |

Anything after those goes to the game. `./play.sh --scale 4` draws at four times
the original resolution (the default here is 6), `--wide` starts in widescreen,
and `build/pc/sotn --help` lists the rest.

## Playing

Controllers work without any setup.

| Key | |
|---|---|
| F1, or a click on the touchpad of the controller | debug menu: volume, items, relics |
| F2 | widescreen |
| F3 | new art of the rooms |
| F5, F9 | save where you are, and go back there |
| F8, F7 | 3D view, and its angle |
| F10 | new art of the characters |

To play as Richter, start a new game with the name `RICHTER`. You do not need to
finish the game first.

Your saves are in `bu00/` and `quicksave/`, in this folder. `--update` does not
touch them.

## Playable Maria

As a character of her own she is only in the European PSP version, *The Dracula
X Chronicles* (`ULES-00841`). With a copy of yours:

```sh
./play.sh --psp "/path/to/the/psp.iso"
```

Once is enough. Then start a new game with the name `MARIA`. Without that disc
everything else works.

## The font of the console

The original takes the letters of the item descriptions from the BIOS of the
PlayStation. The port does not need a BIOS: it has a free font, a little
different. If you have a dump of your own console, `disks/SCPH1001.BIN` makes the
texts look the same as there.

## By hand

For who changes the code. `play.sh` builds again when there is a new commit, not
when you edit a file.

```sh
scripts/setup.sh            # the libraries and their patches
make extract_disk           # disks/sotn.us.cue and its .bin files to disks/us
make extract_assets
make build_assets
cmake -B build/pc
cmake --build build/pc
build/pc/sotn --help
```

On Linux, add `-DCMAKE_C_COMPILER=clang -DCMAKE_CXX_COMPILER=clang++` to the first
`cmake`. The messages about `tools/mipsmatch` do not matter.

* The game reads the folder `data` next to the executable. `SOTN_DATA=/some/folder`
  changes that.
* The new art is on when `SOTN_ART=art` and `SOTN_SPRITES=art/sprites/alucard` are
  set. The format is in the comments of `src/pc/roomart.c`, `spriteart.c` and
  `effectart.c`.
* The automatic runs are described at the top of `src/pc/testmode.c`.
* What only the Sega Saturn version has is an experiment, and `play.sh` leaves it
  out. With the files of that disc in `disks/saturn`, `cmake` turns it on by itself,
  and `--saturn` opens the doors in the game.
