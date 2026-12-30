#!/usr/bin/env bash
# What play.bat runs in MSYS2 to get the tools that the game is built with.
#
#   windows-tools.sh update     twice: MSYS2 closes itself after the first one
#   windows-tools.sh install    what windows-packages.txt says
set -eu
list=$(dirname "$0")/windows-packages.txt
case ${1:-} in
update) pacman --noconfirm -Syuu ;;
install)
    # shellcheck disable=SC2046 # one name in each line
    pacman --noconfirm --needed -S $(tr -d '\r' <"$list")
    rm -f /var/cache/pacman/pkg/* # what it downloaded, 0.5 GB
    cp "$list" /sotn-packages.txt # play.bat looks at it
    ;;
*) sed -n '2,5s/^# \{0,1\}//p' "$0" ;;
esac
