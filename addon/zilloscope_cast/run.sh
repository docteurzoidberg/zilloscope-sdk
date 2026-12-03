#!/bin/sh
# Zilloscope Cast add-on: the relay, and the cast service (one renderer per display, none if the cast option is
# off). Both read /data/options.json. A program that ends by itself is started again, alone: the other goes on. After
# 5 such ends in 10 minutes, both are stopped and the add-on fails (the Supervisor's watchdog, when it is on,
# restarts it). A stop of the add-on (SIGTERM) ends both cleanly.
# Root only for what needs it: the options (the Supervisor writes them readable by root alone; nothing secret in them)
# copied for the programs, the casts' CIDs created (zilloscope-cast ids), the gallery given to the relay's user. The
# relay and the cast then run under users of their own (su-exec), ffmpeg under the cast's; none of them can write in
# /data but the relay in its gallery. Not root or without su-exec (a test of this script): they run as it does.
# ZS_RELAY_BIN and ZS_CAST_BIN: other programs, for a test of this script.

RELAY_BIN=${ZS_RELAY_BIN:-/usr/local/bin/zilloscope-relay}
CAST_BIN=${ZS_CAST_BIN:-/usr/local/bin/zilloscope-cast}
MAX_ENDS=5
WINDOW=600

signalled=
ends=

as_relay=
as_cast=
if [ "$(id -u)" = 0 ] && command -v su-exec >/dev/null 2>&1; then
    if ! install -m 0444 "${ZS_OPTIONS_FILE:-/data/options.json}" /tmp/zs-options.json; then
        echo "the options cannot be read: the add-on stops"
        exit 1
    fi
    export ZS_OPTIONS_FILE=/tmp/zs-options.json
    "$CAST_BIN" ids || echo "the casts' CIDs were not created: the cast says why"
    gallery=${ZS_GALLERY_DIR:-/data/gallery}
    mkdir -p "$gallery" && chown -R zs-relay:zs-relay "$gallery" || echo "$gallery: not given to the relay's user"
    as_relay="su-exec zs-relay"
    as_cast="su-exec zs-cast"
    echo "the relay runs as zs-relay, the cast and its ffmpeg as zs-cast"
fi

start_relay() {
    ZS_LOG_TAG=relay $as_relay "$RELAY_BIN" &
    relay=$!
}
start_cast() {
    ZS_LOG_TAG=cast $as_cast "$CAST_BIN" serve &
    cast=$!
}

# Counts an end; true when there were MAX_ENDS within WINDOW seconds.
too_many_ends() {
    now=$(date +%s)
    kept=
    count=0
    for at in $ends $now; do
        if [ $((now - at)) -lt $WINDOW ]; then
            kept="$kept $at"
            count=$((count + 1))
        fi
    done
    ends=$kept
    [ "$count" -ge $MAX_ENDS ]
}

trap 'signalled=yes' TERM INT
# The image's ffmpeg (Alpine's, installed when Home Assistant builds the image): its version, for a cast that differs
ffmpeg_version=$(ffmpeg -version 2>/dev/null | head -n 1)
echo "${ffmpeg_version:-ffmpeg not found}"
start_relay
start_cast
failed=
while [ -z "$signalled" ]; do
    sleep 1
    [ -n "$signalled" ] && break
    for program in relay cast; do
        eval "pid=\$$program"
        if ! kill -0 "$pid" 2>/dev/null; then
            wait "$pid"
            status=$?
            if too_many_ends; then
                echo "the $program ended by itself ($status), $MAX_ENDS ends in $((WINDOW / 60)) minutes: the add-on stops"
                failed=yes
                break 2
            fi
            echo "the $program ended by itself ($status): started again"
            "start_$program"
        fi
    done
done
kill -TERM "$relay" "$cast" 2>/dev/null
wait
if [ -n "$failed" ]; then
    exit 1
fi
exit 0
