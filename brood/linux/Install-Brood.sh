#!/bin/sh
set -eu
if ! command -v python3 >/dev/null; then
    echo "Install Python 3 first. See README.txt." >&2
    exit 1
fi
exec python3 -I "$(dirname "$(readlink -f -- "$0")")/install.py" "$@"
