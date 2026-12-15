#!/bin/zsh
set -eu
cd "${0:A:h}"
export PATH="/opt/homebrew/bin:$PATH"
exec "$HOME/.local/share/bolt-xnu/.venv/bin/python" -Bu devices/bolt/xnu/ios27/layout/daybreak.py "$@"
