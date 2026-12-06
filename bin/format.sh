#!/bin/bash

clang-format -i components/elements/*.h components/elements/*.cpp \
  $(find tests/cpp -name '*.h' -o -name '*.cpp')
