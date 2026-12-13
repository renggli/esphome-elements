#!/bin/bash
set -euo pipefail

MODE="${1:-all}"

resolve_python() {
  if [[ -n "${PYTHON:-}" ]]; then
    echo "$PYTHON"
    return
  fi
  if command -v python3 >/dev/null 2>&1 && python3 -c "import esphome" >/dev/null 2>&1; then
    echo "python3"
    return
  fi
  if command -v esphome >/dev/null 2>&1; then
    local shebang
    shebang=$(head -n 1 "$(command -v esphome)")
    if [[ "$shebang" == "#!"* ]]; then
      echo "${shebang#\#!}"
      return
    fi
  fi
  echo "Error: Could not find a Python interpreter with 'esphome' installed." >&2
  return 1
}

run_python() {
  local py
  py=$(resolve_python)
  local -a py_cmd
  read -r -a py_cmd <<< "$py"
  echo "==> Running Python unit tests (${py_cmd[*]})"
  "${py_cmd[@]}" -m unittest discover -s tests/python -t tests/python -v
}

run_cpp() {
  echo "==> Compiling and running C++ unit tests (${CXX:-c++})"
  mkdir -p build
  "${CXX:-c++}" -std=c++20 -O2 -pthread -Wall -Wextra -Wno-unused-parameter -Wno-sign-compare \
    -fsanitize=address,undefined -DUSE_WEBSERVER -DUSE_LIGHT \
    -Itests/cpp/mocks -Icomponents/elements \
    components/elements/*.cpp tests/cpp/*.cpp -o build/test_cpp
  ./build/test_cpp
  echo "==> Compiling and running ESP32 stream C++ unit tests (${CXX:-c++})"
  "${CXX:-c++}" -std=c++20 -O2 -pthread -Wall -Wextra -Wno-unused-parameter -Wno-sign-compare \
    -fsanitize=address,undefined -DUSE_WEBSERVER -DELEMENTS_TEST_ESP32_STREAM \
    -Itests/cpp/mocks -Icomponents/elements \
    components/elements/web_server.cpp components/elements/component.cpp \
    components/elements/element.cpp components/elements/canvas.cpp \
    components/elements/color.cpp components/elements/font.cpp \
    components/elements/transition.cpp \
    tests/cpp/test_main.cpp tests/cpp/test_web_server_esp32.cpp \
    -o build/test_web_server_esp32
  ./build/test_web_server_esp32
}

case "$MODE" in
  all)
    run_python
    run_cpp
    ;;
  python)
    run_python
    ;;
  cpp)
    run_cpp
    ;;
  *)
    echo "Usage: $0 [all|python|cpp]" >&2
    exit 2
    ;;
esac
