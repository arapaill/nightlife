#!/bin/bash
# Run a command in the build container, as the calling user.
set -e
cd "$(dirname "$0")/.."
docker build -q -t nightlife-build docker >/dev/null
[ -t 0 ] && tty=-it
exec docker run --rm $tty -u "$(id -u):$(id -g)" -v "$PWD:/n" -w /n nightlife-build "$@"
