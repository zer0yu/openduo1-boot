#!/bin/bash
# Build and run host-side unit tests for the OBM core.
# Run from the repository root: ./scripts/run_host_tests.sh
set -euo pipefail
cd "$(dirname "$0")/.."

python3 scripts/gen_fixtures.py

mkdir -p build/host-tests
cc -std=c11 -Wall -Wextra -Werror -O0 -g \
   -fsanitize=address,undefined \
   -o build/host-tests/test_main \
   tests/host/test_main.c \
   src/common/bootimg.c src/common/entries.c \
   src/common/loadplan.c src/common/menu.c

cc -std=c11 -Wall -Wextra -Werror -O0 -g \
   -fsanitize=address,undefined -Isrc/common \
   -o build/host-tests/imginfo \
   tests/host/imginfo.c src/common/bootimg.c src/common/loadplan.c

./build/host-tests/test_main
