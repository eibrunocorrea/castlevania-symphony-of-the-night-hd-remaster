# Libraries and fonts

What the port uses besides [sotn-decomp](https://github.com/Xeeynamo/sotn-decomp)
(AGPL-3.0) and [psyz](https://github.com/Xeeynamo/psyz) (MIT and MPL 2.0, by
folder). None of it is copied in this repository: `scripts/setup.sh` downloads it
from where its authors publish it.

| | By | License |
|---|---|---|
| [SDL](https://github.com/libsdl-org/SDL) | Sam Lantinga and contributors | zlib |
| [Dear ImGui](https://github.com/ocornut/imgui) | Omar Cornut and contributors | MIT |
| [cimgui](https://github.com/cimgui/cimgui) | Stephan Dilly and contributors | MIT |
| [Shinonome](http://openlab.ring.gr.jp/efont/shinonome/), the letters of the item descriptions, inside psyz | Yasuyuki Furukawa and the /efont/ project | public domain |
| [EB Garamond](https://github.com/octaviopardo/EBGaramond12), the letters of the dialogs, as pictures in the new art | Georg Duffner and Octavio Pardo | SIL Open Font License 1.1 |

On Windows, `play.bat` also downloads [MSYS2](https://www.msys2.org), whose packages
have their own licenses. The game takes in from it zlib (zlib license), the runtime of
mingw-w64 (public domain, MIT and others) and the one of LLVM (Apache 2.0 with LLVM
exceptions).

The tools of sotn-decomp have their own licenses, in their folders.
