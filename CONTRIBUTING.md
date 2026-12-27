# Contributing

Problems of the port, the new art or the build: open an issue here. Say where
in the castle it happens, and if it also happens with the original art (F3 and
F10 turn the new art off).

Work on the decompilation itself, such as matching code, names or the PS1, PSP
and Saturn builds, belongs in
[sotn-decomp](https://github.com/Xeeynamo/sotn-decomp). It has its own rules:
read its `CONTRIBUTING.md` before you send anything, and please do not report
problems of this port there.

For code:

* The game itself (`src/st`, `src/boss`, `src/dra`, `src/ric`, `src/weapon`,
  `src/servant`) has to keep matching the disc. A change that is only for the
  port goes inside `#ifdef PLATFORM_PSYZ`, `PLATFORM_64BIT` or `FIX_UB`. What
  is in `src/pc` is free.
* Follow [docs/STYLE.md](docs/STYLE.md).
* psyz and SDL are changed through [patches/](patches/README.md).

Never add files of the disc, a BIOS, or anything extracted from them. That
includes screenshots of whole sprite sheets and dumps in source files.
