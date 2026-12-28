#!/usr/bin/env bash
set -e

cd "$(git rev-parse --show-toplevel)"

echo "Applying Clang-Format linting"
clang-format -i --assume-filename=.cpp firmware/firmware.ino firmware/pins.h

echo "Runing Cppcheck"
cppcheck \
    --enable=warning,style,performance,portability \
    --language=c++ \
    --std=c++23 \
    --suppress=missingIncludeSystem \
    --suppress=unusedFunction \
    --error-exitcode=1 \
    firmware/firmware.ino firmware/pins.h

echo "Done"
