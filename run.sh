#!/bin/sh
# Convenience script: build everything and run yuasm on the given file.
#
# Usage:
#     ./run.sh                       # builds and runs every sample test
#     ./run.sh tests/valid1.yu       # builds and runs one input file
#     ./run.sh some.yu -o out.txt    # any extra args go to yuasm
set -e

make -s all

if [ $# -eq 0 ]; then
    make -s test
else
    ./yuasm "$@"
fi
