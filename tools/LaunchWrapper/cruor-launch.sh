#!/bin/bash
# Steam launch wrapper for Exanima mods (Hearth Loader) under Proton.
# Launch option:  WINEDLLOVERRIDES=winmm=n,b <this script> %command%
# (The name is historical; this just starts the game.)
#
# To start the game completely unmodded, create an empty file named "mods-off"
# next to this script; delete it to turn the mods back on.
here="$(dirname "$(readlink -f "$0")")"
if [ -e "$here/mods-off" ]; then
  export WINEDLLOVERRIDES="winmm=b"
fi
exec "$@"
