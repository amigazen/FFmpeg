#!/bin/sh
# Compile everything the current build directory is configured for, going
# past errors, and summarise what AC rejects.   Run it in the build directory.
mkdir -p aclog
make -k -j"${JOBS:-8}" > survey.log 2>&1
python3 -I "$(dirname "$0")/survey.py" survey.log
