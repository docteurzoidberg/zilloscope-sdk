# Zilloscope Cast add-on: the relay and the cast service, static binaries built on the PC (addon/build.sh), with
# ffmpeg from Alpine. Runs as root: the Supervisor writes /data/options.json readable by root only.
FROM alpine:3.22
RUN apk add --no-cache ffmpeg
COPY bin/zilloscope-relay bin/zilloscope-cast /usr/local/bin/
COPY run.sh /run.sh
EXPOSE 5569/udp 8781/tcp 8782/tcp 1900/udp
ENTRYPOINT ["/bin/sh", "/run.sh"]
