#!/bin/sh
# Run a command with a disposable Secret Service. The test process starts
# only after the new bus confirms our own daemon holds the service name.
set -eu
[ "$#" -gt 0 ] || exit 2
umask 077
home=$(mktemp -d "${TMPDIR:-/tmp}/exact-account-XXXXXXXX")
trap 'rm -rf -- "$home"' EXIT
unset DBUS_SESSION_BUS_ADDRESS DBUS_STARTER_ADDRESS DBUS_STARTER_BUS_TYPE GNOME_KEYRING_CONTROL AT_SPI_BUS_ADDRESS
export HOME="$home" XDG_DATA_HOME="$home/data" XDG_RUNTIME_DIR="$home/run"
export XDG_CONFIG_HOME="$home/config" XDG_CACHE_HOME="$home/cache" XDG_STATE_HOME="$home/state"
mkdir "$XDG_DATA_HOME" "$XDG_RUNTIME_DIR" "$XDG_CONFIG_HOME" "$XDG_CACHE_HOME" "$XDG_STATE_HOME"
dbus-run-session -- sh -eu -c '
    head -c 32 /dev/urandom | base64 | tr -d "\n" |
        gnome-keyring-daemon --foreground --components=secrets --unlock \
            --control-directory="$XDG_RUNTIME_DIR/keyring" >/dev/null &
    pid=$!
    finish() {
        kill "$pid" 2>/dev/null || :
        wait "$pid" 2>/dev/null || :
    }
    trap finish EXIT
    gdbus wait --session --timeout 8 org.freedesktop.secrets
    owner=$(gdbus call --session --dest org.freedesktop.DBus --object-path /org/freedesktop/DBus \
        --method org.freedesktop.DBus.GetConnectionUnixProcessID org.freedesktop.secrets)
    [ "$owner" = "(uint32 $pid,)" ] && [ -f "$XDG_DATA_HOME/keyrings/login.keyring" ] ||
        { echo "No isolated test keyring" >&2; exit 1; }
    EXACT_TEST_KEYRING_PID="$pid" "$@"
' sh "$@"
