#!/usr/bin/env bash
set -e

cd "$(git rev-parse --show-toplevel)"

echo "Applying Clang-Format linting"
clang-format -i --assume-filename=.cpp firmware/firmware.ino firmware/pins.h

echo "Done"
