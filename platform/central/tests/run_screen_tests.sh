#!/usr/bin/env bash
# Tests des écrans sur ordinateur, pour chaque carte. Usage : run_screen_tests.sh <dossier de ArduinoJson.h> [dossier d'images]
set -euo pipefail
cd "$(dirname "$0")/.."
g++ -std=c++17 -Wall -Wextra -g -fsanitize=address,undefined -Isrc tests/pairing_tests.cpp -o /tmp/pairing_tests && /tmp/pairing_tests
g++ -std=c++11 -Wall -Wextra -g -fsanitize=address,undefined -I"$1" -Isrc tests/bins_tests.cpp -o /tmp/bins_tests && /tmp/bins_tests
g++ -std=c++11 -Wall -Wextra -g -fsanitize=address,undefined -I"$1" -Isrc tests/update_tests.cpp src/update_logic.cpp -o /tmp/update_tests && /tmp/update_tests
g++ -std=c++17 -Wall -Wextra -g -fsanitize=address,undefined -I"$1" -Isrc tests/remote_tests.cpp src/remote_logic.cpp -o /tmp/remote_tests && /tmp/remote_tests
g++ -std=c++17 -Wall -Wextra -g -fsanitize=address,undefined -I"$1" -Isrc tests/messages_tests.cpp src/messages_logic.cpp -o /tmp/messages_tests && /tmp/messages_tests
g++ -std=c++17 -Wall -Wextra -g -fsanitize=address,undefined -Isrc tests/env_tests.cpp src/env.cpp -o /tmp/env_tests && /tmp/env_tests
g++ -std=c++17 -Wall -Wextra -g -fsanitize=address,undefined -I"$1" -Isrc -Iboards/lilygo_thmi tests/outlook_tests.cpp src/outlook.cpp src/life.cpp src/hp_core_link.cpp -o /tmp/outlook_tests && /tmp/outlook_tests
g++ -std=c++17 -Wall -Wextra -g -fsanitize=address,undefined -I"$1" -Isrc tests/dash_tests.cpp src/dash.cpp src/life.cpp src/hp_core_link.cpp \
  -o /tmp/dash_tests && /tmp/dash_tests
for board in boards/*/; do
  name="$(basename "$board")"
  g++ -std=c++17 -Wall -Wextra -g -fsanitize=address,undefined -I"$1" -Isrc -I"$board" \
    tests/screen_tests.cpp src/screen.cpp src/screen_wide.cpp src/screen_mono.cpp src/screen_dash.cpp src/outlook.cpp src/dash.cpp src/draw.cpp src/fonts.cpp src/fonts_hd.cpp src/life.cpp src/hp_core_link.cpp -o "/tmp/screen_tests_$name"
  if [ -n "${2:-}" ]; then mkdir -p "$2/$name"; "/tmp/screen_tests_$name" "$2/$name"; else "/tmp/screen_tests_$name"; fi
done
