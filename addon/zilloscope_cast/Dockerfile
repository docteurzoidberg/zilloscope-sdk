# Zilloscope Cast add-on: the relay and the cast service, static binaries built on the PC (tools/build_addon.py), with
# ffmpeg from Alpine. Runs as root: the Supervisor writes /data/options.json readable by root only; ffmpeg and ffprobe,
# which decode what the network gives, run as nobody (the cast's player.rs).
# Alpine 3.22 pinned by its digest (the index of every architecture): the same base on every installation. Its ffmpeg
# is the branch's at the build (Alpine keeps one version per branch): run.sh writes it in the log.
FROM alpine:3.22@sha256:49340b346798875b5592e5d420241f2f9cfba5f47e62ebb1446a1b34734e898f
RUN apk add --no-cache ffmpeg
COPY bin/zilloscope-relay bin/zilloscope-cast /usr/local/bin/
# Executable whatever the copy kept: a copy by ssh (cat > file) or by hand gives 0644.
RUN chmod 0755 /usr/local/bin/zilloscope-relay /usr/local/bin/zilloscope-cast
COPY run.sh /run.sh
EXPOSE 5568/udp 8771/tcp 8772/tcp 1900/udp
ENTRYPOINT ["/bin/sh", "/run.sh"]
