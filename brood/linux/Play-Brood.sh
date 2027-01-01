#!/bin/sh
set -eu
here=$(dirname "$(readlink -f -- "$0")")
unset RTTR_PREFIX_DIR RTTR_BIN_DIR RTTR_EXTRA_BIN_DIR RTTR_DATA_DIR RTTR_GAME_DIR RTTR_LIB_DIR RTTR_DRIVER_DIR RTTR_RTTR_DIR
export RTTR_USERDATA_DIR="$here/UserData"
exec "$here/bin/s25client" "$@"
