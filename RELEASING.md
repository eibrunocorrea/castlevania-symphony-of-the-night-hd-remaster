# How to make a release

1. **Number.** `MAJOR.MINOR.PATCH`, in `VERSION`. New art or something new to
   do in the game: the middle number. Only fixes: the last one.
2. **Changelog.** In `CHANGELOG.md`, give what is under *Unreleased* the new
   number and the date, leave *Unreleased* empty above it, and add the link at
   the end of the file.
3. **Commit** both: `Release 0.2.0`.
4. **Art.** `scripts/make-art-pack.sh <art folder> <output folder>`. It refuses
   anything that is not a picture made for this project. The art goes in every
   release, also when it did not change: `play.sh` looks for it in the newest
   one.
5. **Try it** as a new player would, in an empty folder, with no window:

   ```sh
   git clone . /tmp/try && cd /tmp/try
   ./play.sh --art-pack <output folder>/sotn-hd-art.zip "/path/to/your/game.cue"
   ```

   The other files of the art, if there are more, are taken from the same folder.
   Do it on macOS, on Linux and on Windows, there with `play.bat`. See the title, the first corridor with the new
   art, and the prologue.
6. **Look for what must not be there**: `git diff` since the last release
   without paths, names of computers, addresses, keys or files of the disc.
7. **Tag and publish.** Tag `v0.2.0` on that commit. Attach
   `sotn-hd-art.zip`, `sotn-hd-art.zip.sha256` and every `sotn-hd-art-2.zip`
   that the script made, with exactly those names. GitHub does not take a file of
   more than 2 GB. Push the tag, attach the files to a draft, publish it, and push
   `main` last: who updates before that would get the code without its art.
   The text is what the changelog says about that version.
8. **Check** that `./play.sh --update` brings the new version to a copy of the
   old one.
