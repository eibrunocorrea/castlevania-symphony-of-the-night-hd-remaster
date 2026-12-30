#!/usr/bin/env bash
# Builds the game out of your own disc, the first time, and opens it.
#
#   ./play.sh "/path/to/your/game.cue"     the first time
#   ./play.sh                              from then on
#
# Options, before the ones of the game:
#   --no-art          play with the original art, and do not download the new one
#   --update          get the newest version of the game and of the art
#   --psp <iso>       add playable Maria, out of the European PSP disc (ULES-00841)
#   --art-pack <zip>  take the new art from a file instead of downloading it
#   --build-only      get everything ready and do not open the game
#   --help            show this text
#
# Anything else goes to the game: ./play.sh --scale 4, or ./play.sh --wide
# On Windows, write play.bat instead of ./play.sh
set -u

REPOSITORY=https://github.com/eibrunocorrea/castlevania-symphony-of-the-night-hd-remaster
RELEASE=$REPOSITORY/releases/latest/download
PACK=sotn-hd-art.zip
SERIAL=SLUS_000.67

say() { printf '%s\n' "$*"; }
fail() {
    printf '\nStopped: %s\n' "$1" >&2
    shift
    for line in "$@"; do printf '  %s\n' "$line" >&2; done
    exit 1
}
full() { # the full path of a file that the user wrote
    [ "$system" != Windows ] || { cygpath -ua "$1" && return; }
    case $1 in
    /*) printf '%s\n' "$1" ;;
    "~/"*) printf '%s\n' "$HOME/${1#"~/"}" ;;
    *) printf '%s\n' "$PWD/$1" ;;
    esac
}

shown() { # a path as the system of the user writes it
    if [ "$system" = Windows ]; then cygpath -w "$1"; else printf '%s\n' "$1"; fi
}

system=$(uname -s) machine=$(uname -m) me=./play.sh example=/path/to/your/game.cue
case $system in *_NT-*) system=Windows me=play.bat example='D:\path\to\your\game.cue' ;; esac
here=$(cd "$(dirname "${BASH_SOURCE[0]}")" && pwd)
disc='' psp='' pack=${SOTN_ART_PACK:-} art=yes update=no open=yes
while [ $# -gt 0 ]; do
    case $1 in
    --help | -h) sed -n '2,/^set -u/{/^set -u/d;s/^# \{0,1\}//;p;}' "$here/play.sh"; exit 0 ;;
    --no-art) art=no ;;
    --update) update=yes ;;
    --build-only) open=no ;;
    --psp | --art-pack)
        [ $# -ge 2 ] || fail "$1 needs the path of a file after it."
        [ -f "$(full "$2")" ] || fail "there is no file at $2"
        if [ "$1" = --psp ]; then psp=$(full "$2"); else pack=$(full "$2"); fi
        shift ;;
    -*) break ;;
    *)
        [ -e "$(full "$1")" ] || fail "there is no file at $1" \
            "Write the path of your .cue file between quotes, like this:" \
            "$me \"$example\""
        disc=$(full "$1") ;;
    esac
    shift
done
cd "$here" || exit 1
work=$here/build/play log=$here/build/play/log.txt
mkdir -p "$work" disks || exit 1
if [ "$system" != Windows ]; then
    export PATH="$HOME/.cargo/bin:$PATH:/opt/homebrew/bin:/usr/local/bin"
else
    # all that the tools keep goes in the folder of MSYS2 too
    tools=$(cygpath -m /home)
    export CARGO_HOME=$tools/cargo GOPATH=$tools/go GOCACHE=$tools/go-build
    export GOFLAGS=-buildvcs=false
    export UV_CACHE_DIR=$tools/uv UV_PYTHON_INSTALL_DIR=$tools/python
    # the Python of MSYS2 has no OpenCV of a reasonable size
    python3() { uv run --quiet --no-project --managed-python --python 3.13 python "$@"; }
fi

# run <what it is> <command>...: quietly, and with the end of the log if it fails
run() {
    local what=$1 since
    shift
    say "$what"
    printf '\n=== %s: %s\n' "$what" "$*" >>"$log"
    since=$(wc -l <"$log")
    "$@" >>"$log" 2>&1 && return 0
    printf '\nWhat it said:\n' >&2
    tail -n +"$((since + 1))" "$log" >"$work/failed.txt"
    grep -aE -A 4 '(^| )(error|fatal|panic): ' "$work/failed.txt" | head -n 20 >&2
    tail -n 5 "$work/failed.txt" >&2
    fail "this step did not work: $what" "The whole log is in $(shown "$log")" \
        "Run $me again to go on from here. If it fails again, open an" \
        "issue and attach the log."
}

works() { "$@" >/dev/null 2>&1; }

# ---- what the computer needs -------------------------------------------------

check_system() {
    case $system in
    Darwin) [ "$machine" = arm64 ] || say "Note: nobody has tried this on a Mac with an Intel processor yet." ;;
    Linux) [ "$machine" = x86_64 ] || say "Note: nobody has tried this on Linux with a $machine processor yet." ;;
    Windows)
        [ "${MSYSTEM:-}" = CLANG64 ] || fail "on Windows the game opens with play.bat." \
            "Two clicks on it, or from a terminal:" "$me \"$example\""
        # some of the names in here are 125 letters long, and Windows takes 260
        [ "$(cygpath -m "$here" | wc -m)" -le 120 ] || fail "the path of this folder is too long for Windows." \
            "Move it to a shorter one, such as C:\\sotn, and try again."
        [ $open = no ] || [ -f "$(cygpath -S)/vulkan-1.dll" ] || fail "the graphics driver of this computer does not have Vulkan, which the game needs." \
            "Install the newest driver from the site of NVIDIA, AMD or Intel, and try again." ;;
    *) fail "this system is not supported: $system" "It works on macOS, Linux and Windows." ;;
    esac
}

check_tools() {
    local missing='' tool library
    if [ "$system" = Darwin ]; then
        works xcode-select -p || fail "Apple's command line tools are missing." \
            "Run this, wait for it to finish, and try again:" "xcode-select --install"
        for tool in cmake go cargo; do
            case $tool in go) works go version ;; *) works $tool --version ;; esac ||
                missing="$missing ${tool/cargo/rust}"
        done
        [ -z "$missing" ] && return
        works brew --version && fail "some tools are missing:$missing" \
            "Run this and try again:" "brew install$missing"
        fail "some tools are missing:$missing" \
            "Install Homebrew from https://brew.sh and then run:" "brew install$missing"
    fi
    if [ "$system" = Windows ]; then
        for tool in git cmp make cmake ninja clang cargo curl unzip uv; do
            works $tool --version || works $tool -v || missing="$missing $tool"
        done
        works go version || missing="$missing go"
        [ -z "$missing" ] && return
        fail "some tools are missing:$missing" \
            "Open play.bat again. If they are still missing, delete the folder" \
            "$(shown /) and open it once more."
    fi

    for tool in git make cmake clang cargo curl unzip python3 pkg-config; do
        works $tool --version || works $tool -v || missing="$missing $tool"
    done
    works go version || missing="$missing go"
    works python3 -c 'import ensurepip' || missing="$missing python3-venv"
    for library in zlib alsa x11 xext xrandr xcursor xfixes xi xscrnsaver xtst \
        wayland-client xkbcommon egl libudev dbus-1; do
        works pkg-config --exists $library || missing="$missing $library"
    done
    # the graphics driver is only needed to play
    [ -z "$missing" ] && return
    if works apt-get --version; then
        fail "some tools are missing:$missing" "Run this and try again:" \
            "sudo apt-get install git make cmake clang cargo golang-go curl unzip python3 python3-venv pkg-config xxd zlib1g-dev libasound2-dev libpulse-dev libx11-dev libxext-dev libxrandr-dev libxcursor-dev libxfixes-dev libxi-dev libxss-dev libxtst-dev libwayland-dev wayland-protocols libxkbcommon-dev libdecor-0-dev libegl1-mesa-dev libudev-dev libdbus-1-dev libvulkan1 mesa-vulkan-drivers"
    elif works dnf --version; then
        fail "some tools are missing:$missing" "Run this and try again:" \
            "sudo dnf install git make cmake clang cargo golang curl unzip python3 pkgconf-pkg-config vim-common zlib-devel alsa-lib-devel pulseaudio-libs-devel libX11-devel libXext-devel libXrandr-devel libXcursor-devel libXfixes-devel libXi-devel libXScrnSaver-devel libXtst-devel wayland-devel wayland-protocols-devel libxkbcommon-devel libdecor-devel mesa-libEGL-devel systemd-devel dbus-devel vulkan-loader mesa-vulkan-drivers"
    elif works pacman --version; then
        fail "some tools are missing:$missing" "Run this and try again:" \
            "sudo pacman -S --needed git make cmake clang rust go curl unzip python pkgconf vim zlib alsa-lib libpulse libx11 libxext libxrandr libxcursor libxfixes libxi libxss libxtst wayland wayland-protocols libxkbcommon libdecor libglvnd mesa systemd-libs dbus vulkan-icd-loader"
    fi
    fail "some tools are missing:$missing" \
        "Install them with the package manager of your system and try again."
}

check_space() { # <GB>
    local free
    free=$(df -Pk "$here" | awk 'NR == 2 { print int($4 / 1048576) }')
    [ "$free" -ge "$1" ] || fail "there is not enough space: $free GB free, and this needs $1 GB."
}

check_copy() {
    local commit
    [ "$(git rev-parse --show-toplevel 2>/dev/null)" -ef . ] && works git rev-parse --verify HEAD && return
    commit=$(cat scripts/commit.txt 2>/dev/null)
    [[ $commit =~ ^[0-9a-f]{40}$ ]] || fail "this folder was not made by git." \
        "Get the code with git clone, or with the ZIP file of GitHub."
    run "Getting what the ZIP file of GitHub does not have..." from_zip "$commit"
}
# The ZIP has the files and not where psyz comes from, nor how to update
from_zip() {
    git init -q -b main . || return
    git config remote.origin.url $REPOSITORY.git
    git config remote.origin.fetch '+refs/heads/*:refs/remotes/origin/*'
    git config branch.main.remote origin
    git config branch.main.merge refs/heads/main
    git fetch -q --depth 1 origin "$1" && git reset -q "$1" && git checkout -q -- scripts/commit.txt
}

# ---- your disc ---------------------------------------------------------------

# the files that a .cue names, one per line
tracks() { tr -d '\r' <"$1" | sed -nE 's/^[[:space:]]*FILE[[:space:]]+"?([^"]*[^" ])"?[[:space:]]+[A-Za-z0-9]+[[:space:]]*$/\1/p'; }

use_disc() {
    local folder name file first='' found count=0
    if [ -d "$disc" ]; then
        for file in "$disc"/*.cue "$disc"/*.CUE; do [ -f "$file" ] && found=$file && break; done
        [ -n "${found:-}" ] || fail "there is no .cue file in $(shown "$disc")"
        disc=$found
    fi
    case $disc in
    *.cue | *.CUE) ;;
    *.bin | *.BIN)
        for file in "${disc%.*}.cue" "${disc%/*}"/*.cue; do [ -f "$file" ] && found=$file && break; done
        [ -n "${found:-}" ] || fail "there is no .cue file next to $(shown "$disc")" \
            "The .cue file says where the music of the disc is. Make the copy of your disc again, as BIN and CUE."
        disc=$found ;;
    *) fail "this is not a .cue file: $(shown "$disc")" \
        "The game needs a copy of your disc as one .cue file and its .bin files. Other formats, such as .iso, .chd, .pbp or .zip, do not work." ;;
    esac
    folder=$(cd "$(dirname "$disc")" && pwd)

    # everything is checked before anything is changed
    while IFS= read -r name; do
        file=$folder/$name
        [ -f "$file" ] || file=$(find "$folder" -maxdepth 1 -iname "$name" 2>/dev/null | head -n 1)
        [ -n "$file" ] && [ -f "$file" ] || fail "a file of the disc is missing: $name" \
            "The .cue file says that it is in $(shown "$folder")" \
            "Put it there. If you gave it another name, change it back."
        case $name in *.wav | *.WAV | *.mp3 | *.MP3 | *.ogg | *.flac)
            fail "the music of this copy is in another format: $name" \
                "Make the copy of your disc again, as BIN and CUE." ;;
        esac
        [ -n "$first" ] || first=$file
        count=$((count + 1))
    done < <(tracks "$disc")
    [ $count -gt 0 ] || fail "this .cue file does not name any .bin file: $(shown "$disc")"

    found=$(head -c 4000000 "$first" | LC_ALL=C grep -aoE 'S[CL][EUPK][SMD]_[0-9]{3}\.[0-9]{2}' | head -n 1)
    [ "$found" = "$SERIAL" ] || {
        found=${found/_/-}
        fail "this is not the disc that the game needs." \
            "Found: ${found:-no PlayStation game}. Needed: the version of the United States, SLUS-00067." \
            "Versions of Europe and Japan do not work."
    }
    [ $count -gt 1 ] || say "Note: this copy has all of the disc in one .bin file. If there is no music, make it again with one file per track."

    [ "$folder" = "$here/disks" ] || while IFS= read -r name; do
        file=$folder/$name
        [ -f "$file" ] || file=$(find "$folder" -maxdepth 1 -iname "$name" | head -n 1)
        link "$file" "disks/$name"
    done < <(tracks "$disc")
    [ "$disc" = "$here/disks/sotn.us.cue" ] || tr -d '\r' <"$disc" >disks/sotn.us.cue
    say "Your disc is the right one."
}

# Windows only lets administrators make a link like the ones of other systems.
# This one is the same file with two names, or a copy when it is in another disk
link() {
    [ "$system" = Windows ] || { ln -sfn "$1" "$2"; return; }
    [ ! "$1" -ef "$2" ] || return 0
    ln -f "$1" "$2" 2>/dev/null && return
    say "Copying $(basename "$1")..."
    check_space 1
    rm -f "$2" # it may be the other name of a file of the user
    cp "$1" "$2" || fail "it was not possible to copy $(shown "$1")"
}

ask_disc() { # who opens play.bat with two clicks has nowhere to write a path
    MSYS2_ARG_CONV_EXCL='*' powershell.exe -NoProfile -STA -Command "
        [Console]::OutputEncoding = New-Object System.Text.UTF8Encoding \$false
        Add-Type -AssemblyName System.Windows.Forms
        \$window = New-Object System.Windows.Forms.OpenFileDialog
        \$window.Title = 'Your copy of the disc, SLUS-00067'
        \$window.Filter = 'Disc (*.cue)|*.cue'
        \$front = New-Object System.Windows.Forms.Form -Property @{TopMost = \$true}
        if (\$window.ShowDialog(\$front) -eq 'OK') { \$window.FileName }" </dev/null 2>>"$log" | tr -d '\r'
}

check_disc() {
    local name file
    if [ -z "$disc" ] && [ ! -f disks/sotn.us.cue ]; then
        for file in disks/*.cue disks/*.CUE; do [ -f "$file" ] && disc=$here/$file && break; done
        if [ -z "$disc" ] && [ "$system" = Windows ] && [ -t 0 ]; then
            say "Choose the .cue file of your disc in the window that is opening."
            file=$(ask_disc)
            [ ! -f "$file" ] || disc=$(full "$file")
        fi
        [ -n "$disc" ] || fail "the game needs a copy of your own disc, and there is none yet." \
            "PlayStation, version of the United States (SLUS-00067), as a .cue file and its .bin files." \
            "Say where it is:" "$me \"$example\""
    fi
    if [ -n "$disc" ]; then
        use_disc
        return
    fi
    while IFS= read -r name; do
        [ -f "disks/$name" ] || fail "your disc is not where it was: $name" \
            "The game reads the music from it. Say where it is now:" \
            "$me \"$example\""
    done < <(tracks disks/sotn.us.cue)
    [ -d disks/us ] || { disc=$here/disks/sotn.us.cue && use_disc; }
}

use_psp() {
    local maria=PSP_GAME/USRDIR/res/ps/PSPBIN/maria.bin
    check_space 2
    mkdir -p disks/pspeu
    say "Reading the PSP disc..."
    python3 scripts/read-iso.py "$psp" disks/pspeu PSP_GAME/PARAM.SFO PSP_GAME/USRDIR/res/ps
    [ -f disks/pspeu/$maria ] && LC_ALL=C grep -aq ULES00841 disks/pspeu/PSP_GAME/PARAM.SFO && return
    rm -r disks/pspeu
    fail "this is not the PSP disc that has Maria." \
        "Needed: Castlevania: The Dracula X Chronicles, version of Europe, ULES-00841."
}

# ---- the game ----------------------------------------------------------------

version() { printf '%s %s\n' "$(git rev-parse HEAD)" "$([ -f disks/pspeu/PSP_GAME/USRDIR/res/ps/PSPBIN/maria.bin ] && echo maria)"; }

build() {
    local jobs flags=()
    [ -d build/pc ] || check_space 8
    jobs=${JOBS:-$( (nproc || sysctl -n hw.ncpu) 2>/dev/null || echo 4)}
    say "Getting the game ready. The first time takes a few minutes."
    run "1 of 5: downloading psyz, SDL and Dear ImGui..." scripts/setup.sh
    [ -f "$work/extracted" ] || {
        run "2 of 5: taking the files out of your disc..." make extract_disk
        touch "$work/extracted"
    }
    run "3 of 5: finding the pictures, maps and texts in them..." make extract_assets
    run "4 of 5: getting them ready for the game..." make build_assets
    if [ "$system" = Linux ]; then
        flags=(-DCMAKE_C_COMPILER=clang -DCMAKE_CXX_COMPILER=clang++)
        # a computer without a desktop has no window system, and that is fine
    elif [ "$system" = Windows ]; then
        flags=(-G Ninja -DCMAKE_C_COMPILER=clang -DCMAKE_CXX_COMPILER=clang++)
    fi
    run "5 of 5: building the game, with $jobs processors..." cmake -B build/pc \
        -DCMAKE_C_FLAGS_DEBUG=-g0 -DCMAKE_CXX_FLAGS_DEBUG=-g0 ${flags[@]+"${flags[@]}"}
    # without that, the game goes wrong in small things, and nothing else says so
    grep -q '^CAN_ZERO_LOCALS:INTERNAL=1$' build/pc/CMakeCache.txt ||
        say "       Your compiler is too old for the game to be all right. It will open," \
            "but get clang 16 or newer if you can."
    run "       this is the long part..." cmake --build build/pc -j "$jobs"
    version >"$work/built"
}

# ---- the new art -------------------------------------------------------------

sum_of() { if works sha256sum --version; then sha256sum "$1"; else shasum -a 256 "$1"; fi | cut -c 1-64; }
no_art() {
    say "The new art is not there: $1"
    say "The game opens with what it has. Run $me --update to try again."
}

# The .sha256 of a release has a line for each file that the art comes in
get_art() {
    local sums='' sum name file list=$work/$PACK.sha256 new=$work/art-new files=()
    if [ -d art ] && [ ! -f art/.sha256 ]; then
        say "Using the folder art/ that you made."
        return
    fi
    if [ -n "$pack" ]; then
        [ -f "$pack.sha256" ] || { no_art "there is no $(shown "$pack.sha256")" && return; }
        list=$pack.sha256
    else
        [ $update = yes ] || [ ! -d art ] || return
        curl -fsSL --retry 3 -o "$list" "$RELEASE/$PACK.sha256" ||
            { no_art "there is no answer from GitHub." && return; }
    fi
    while read -r sum name; do
        [[ $sum =~ ^[0-9a-f]{64}$ && $name =~ ^[A-Za-z0-9][A-Za-z0-9._-]*$ ]] ||
            { no_art "this is not a list of the files of the art: $list" && return; }
        sums="$sums$sum "
    done <"$list"
    [ -n "$sums" ] || { no_art "$list is empty." && return; }
    [ "$(cat art/.sha256 2>/dev/null)" != "$sums" ] || return
    [ -n "$pack" ] && check_space 3 || check_space 5

    # all of them first: if the download stops, the next time goes on from there
    [ -n "$pack" ] || say "Downloading the new art..."
    while read -r sum name; do
        file=$work/$name
        if [ -n "$pack" ]; then
            [ ${#files[@]} = 0 ] && file=$pack || file=$(dirname "$pack")/$name
            [ -f "$file" ] || { no_art "there is no $(shown "$file")" && return; }
        elif [ ! -f "$file" ] || [ "$(sum_of "$file")" != "$sum" ]; then
            curl -fL --retry 3 -C - --progress-bar -o "$file" "$RELEASE/$name" || {
                # 22: GitHub has nothing after what is here, so it is another file
                [ $? != 22 ] || rm -f "$file"
                no_art "the download stopped." && return
            }
        fi
        if [ "$(sum_of "$file")" != "$sum" ]; then
            [ -n "$pack" ] || rm "$file"
            no_art "a file did not arrive whole: $name" && return
        fi
        files+=("$file")
    done <"$list"
    [ ! -d "$new" ] || rm -r "$new"
    mkdir "$new"
    for file in "${files[@]}"; do
        run "Unpacking the new art..." unzip -q "$file" -d "$new"
        [ -n "$pack" ] || rm "$file"
    done
    make_light "$new/art/sprites"
    printf '%s\n' "$sums" >"$new/art/.sha256"
    [ ! -d art ] || rm -r art
    mv "$new/art" art && rm -r "$new"
}

# The light of the blades is not in the pack: it is made out of your disc
make_light() {
    local python=$work/python/bin/python
    [ "$system" != Windows ] || python=$work/python/Scripts/python.exe
    say "Making the light of the blades out of your disc..."
    {
        [ -x "$python" ] || python3 -m venv "$work/python"
        "$python" -m pip install -q pillow numpy opencv-python-headless
        "$python" tools/port/weapon_light.py "$1"
    } >>"$log" 2>&1 || say "It did not work, and the blades keep their original light. The reason is in $(shown "$log")"
}

# ------------------------------------------------------------------------------

check_system
check_copy
if [ $update = yes ]; then
    run "Looking for a newer version..." git pull --ff-only
    # this file may be a new one too
    [ -n "${SOTN_UPDATED:-}" ] || {
        options=(--update)
        [ $art = yes ] || options+=(--no-art)
        [ $open = yes ] || options+=(--build-only)
        [ -z "$pack" ] || options+=(--art-pack "$pack")
        [ -z "$psp" ] || options+=(--psp "$psp")
        [ -z "$disc" ] || options+=("$disc")
        SOTN_UPDATED=1 exec "$here/play.sh" "${options[@]}" "$@"
    }
fi
[ -x build/pc/sotn ] && [ -z "$psp" ] && [ $update = no ] || check_tools
check_disc
[ -z "$psp" ] || use_psp
[ -x build/pc/sotn ] && [ "$(cat "$work/built" 2>/dev/null)" = "$(version)" ] || build
[ $art = no ] || get_art
[ $open = yes ] || { say "Everything is ready. $me opens the game."; exit 0; }

if [ $art = yes ] && [ -d art ]; then
    export SOTN_ART="${SOTN_ART-art}" SOTN_SPRITES="${SOTN_SPRITES-art/sprites/alucard}"
    export SOTN_ART_WAIT=1 SOTN_SPRITES_WAIT=1
fi
# the names RICHTER and MARIA of a new game work without finishing it first
export SOTN_CLEARED="${SOTN_CLEARED-1}"
# the game runs at the rhythm of the screen
export PSYZ_FOLLOW_DISPLAY="${PSYZ_FOLLOW_DISPLAY-1}" PSYZ_REALTIME="${PSYZ_REALTIME-1}"
say "Opening the game."
if [ "$system" = Windows ]; then
    # in a file, because a click on this window would stop who is writing in it
    build/pc/sotn --scale 6 "$@" >"$work/game.txt" 2>&1 && exit
    tail -n 5 "$work/game.txt" >&2
    fail "the game closed by itself." "What it said is in $(shown "$work/game.txt")" \
        "If that is about a GPU device, install the newest driver of the graphics card."
fi
exec build/pc/sotn --scale 6 "$@"
