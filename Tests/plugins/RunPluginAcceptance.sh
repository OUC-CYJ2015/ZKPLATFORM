#!/usr/bin/env sh
set -eu
exec cmake "-DBUILD_DIR=${1:?Supply build directory}" "-DCONFIG=${2:-Release}" -P "$(dirname "$0")/RunPluginAcceptance.cmake"
