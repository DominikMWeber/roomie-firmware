#!/bin/sh
# Starts the roomie assistant on macOS/Linux. Installs uv first if it's missing;
# uv then fetches Python and the dependencies (pinned in uv.lock) on the first run.
cd "$(dirname "$0")" || exit 1

# Where the uv installer puts uv. It isn't added to the shell profile
# (UV_NO_MODIFY_PATH), this script finds it on its own.
PATH="${XDG_BIN_HOME:-$HOME/.local/bin}:$HOME/.local/bin:$PATH"

if ! command -v uv >/dev/null 2>&1; then
    echo "uv wird installiert ... / Installing uv ..."
    if command -v curl >/dev/null 2>&1; then
        curl -LsSf https://astral.sh/uv/install.sh | UV_NO_MODIFY_PATH=1 sh
    elif command -v wget >/dev/null 2>&1; then
        wget -qO- https://astral.sh/uv/install.sh | UV_NO_MODIFY_PATH=1 sh
    else
        false
    fi
    if ! command -v uv >/dev/null 2>&1; then
        echo "uv konnte nicht installiert werden (Internetverbindung? curl oder wget vorhanden?)."
        echo "Could not install uv (internet connection? curl or wget installed?)."
        exit 1
    fi
fi

exec uv run --frozen --no-dev roomie-assistant "$@"
