#!/bin/sh
# Downloads what the port is built with and applies the changes in patches/.
# play.sh runs it. It can run again at any time, also after git pull.
set -eu
cd "$(dirname "$0")/.."
# with other ends of lines, as Git for Windows likes them, no patch applies
export GIT_CONFIG_COUNT=1 GIT_CONFIG_KEY_0=core.autocrlf GIT_CONFIG_VALUE_0=false
root=$(pwd)
psyz=tools/psyz
sdl=tools/psyz/external/SDL

# Each patch is kept, as it was applied, in the git folder of what it changes.
applied() { echo "$(git -C "$1" rev-parse --absolute-git-dir)/sotn-applied.patch"; }

# unpatch <folder> <patch>: when the one of today is another one
unpatch() {
    [ -e "$1/.git" ] || return 0
    was=$(applied "$1")
    if [ -e "$was" ] && ! cmp -s "$was" "$2"; then
        git -C "$1" apply --reverse --whitespace=nowarn "$was"
        rm "$was"
    fi
}

# patch <folder> <patch>
patch() {
    [ ! -e "$(applied "$1")" ] || return 0
    if ! git -C "$1" apply --reverse --check "$2" 2>/dev/null; then
        git -C "$1" apply --whitespace=nowarn "$2"
        echo "applied ${2#"$root"/}"
    fi
    cp "$2" "$(applied "$1")"
}

unpatch $sdl "$root/patches/sdl/0001-sotn-hd-remaster.patch"
unpatch $psyz "$root/patches/psyz/0001-sotn-hd-remaster.patch"
git submodule update --init --depth 1 $psyz
git -C $psyz submodule update --init --depth 1 external/SDL external/cimgui
git -C $psyz/external/cimgui submodule update --init --depth 1 imgui
patch $psyz "$root/patches/psyz/0001-sotn-hd-remaster.patch"
patch $sdl "$root/patches/sdl/0001-sotn-hd-remaster.patch"
