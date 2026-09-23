#!/usr/bin/env sh
set -eu

c++ -std=c++17 -Wall -Wextra -Werror \
  -Isrc/core \
  tests/native_smoke.cpp \
  src/core/isotp.cpp \
  src/core/decoders.cpp \
  src/core/dtc.cpp \
  src/core/dtc_decoder.cpp \
  src/core/dtc_database.cpp \
  src/core/trip_computer.cpp \
  -o /tmp/greatscan35_v2_native_tests

/tmp/greatscan35_v2_native_tests

c++ -std=c++17 -Wall -Wextra -Werror \
  -Isrc/core tests/century_protocol_test.cpp src/core/century_protocol.cpp \
  -o /tmp/greatscan35_v2_century_tests

/tmp/greatscan35_v2_century_tests

c++ -std=c++17 -Wall -Wextra -Werror tests/telemetry_protocol_test.cpp \
  -o /tmp/greatscan35_v2_telemetry_tests
/tmp/greatscan35_v2_telemetry_tests
