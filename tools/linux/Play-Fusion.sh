#!/bin/sh
# Use the settings screen on a normal launch. Steam's optional --direct
# argument starts the last verified game after setup.
set -eu
here=$(CDPATH= cd -- "$(dirname -- "$0")" && pwd)
if [ "${0##*/}" = "Play-Deck.sh" ]; then export SteamDeck=1; fi
if [ "${1:-}" = "--deck" ]; then
    export SteamDeck=1
    shift
fi
exec "$here/lasrecomp" "$@"
