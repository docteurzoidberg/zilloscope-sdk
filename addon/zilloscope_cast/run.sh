#!/bin/sh
# Zilloscope Cast add-on: the relay, and the cast service (one renderer per display, none if the cast option is
# off). Both read /data/options.json. When one of them ends by itself, the other is stopped and the add-on fails,
# so that the Supervisor's watchdog restarts both; a stop of the add-on (SIGTERM) ends both cleanly.

signalled=

ZS_LOG_TAG=relay /usr/local/bin/zilloscope-relay &
relay=$!
# One renderer per display, or none if the cast option is off (the service then only waits).
ZS_LOG_TAG=cast /usr/local/bin/zilloscope-cast serve &
cast=$!

trap 'signalled=yes' TERM INT

running() {
    kill -0 "$relay" 2>/dev/null && kill -0 "$cast" 2>/dev/null
}
while [ -z "$signalled" ] && running; do
    sleep 1
done
kill -TERM "$relay" $cast 2>/dev/null
wait
if [ -n "$signalled" ]; then
    exit 0
fi
echo "a program ended by itself: the add-on stops"
exit 1
