#!/usr/bin/env bash
set -euo pipefail
# Supply the physical and logical core counts for the measurement machine.
make all
python3 measure.py "${1:?physical cores}" "${2:?logical cores}" --only D1
