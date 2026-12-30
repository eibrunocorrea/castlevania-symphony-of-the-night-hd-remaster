# Changes to psyz and SDL

The port needs changes that are not in the original projects. They are kept
here as patches, on top of the exact commits that git has recorded, and
`scripts/setup.sh`, which `play.sh` runs, applies them.

| Patch | On top of | What it does |
|---|---|---|
| `psyz/0001-sotn-hd-remaster.patch` | psyz `35c673ec` | higher resolutions, wide screen, places where the new art is drawn, the rhythm of the screen on macOS, sequenced music, fixes in sound and video memory, the shaders of Linux and the clang of MinGW on Windows |
| `sdl/0001-sotn-hd-remaster.patch` | SDL `fa2c02bb` | a crash when two threads submit work to the GPU at the same time (Metal and Vulkan), and memory that kept growing on Vulkan with the window hidden or minimized |

Each patch has the license of the files that it changes:

* psyz says in its `LICENSE`: MPL 2.0 for `psyz/src/platform` and
  `psyz/src/psyz`, where nearly all the changes are, new files included. The
  text is at <https://mozilla.org/MPL/2.0/>.
* SDL: the zlib license, in its `LICENSE.txt`. This is an altered version, and
  the changed places are marked with "SOTN port".

To change something: edit the files in `tools/psyz`, then write the patch again
from there with `git add -N . && git diff --ignore-submodules > ../../patches/psyz/0001-sotn-hd-remaster.patch`.
After changing a shader, run `psyz/src/platform/shaders/build_shaders.sh` first.
