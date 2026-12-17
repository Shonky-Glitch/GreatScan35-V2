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
  -Isrc/core tests/boost_response_test.cpp src/core/decoders.cpp \
  -o /tmp/greatscan35_v2_boost_response_tests
/tmp/greatscan35_v2_boost_response_tests

c++ -std=c++17 -Wall -Wextra -Werror \
  -Isrc/core tests/century_protocol_test.cpp src/core/century_protocol.cpp \
  -o /tmp/greatscan35_v2_century_tests

/tmp/greatscan35_v2_century_tests

c++ -std=c++17 -Wall -Wextra -Werror tests/telemetry_protocol_test.cpp src/core/obd_vin.cpp src/core/isotp.cpp \
  -o /tmp/greatscan35_v2_telemetry_tests
/tmp/greatscan35_v2_telemetry_tests

c++ -std=c++17 -Wall -Wextra -Werror tests/fuel_calibration_test.cpp -o /tmp/greatscan35_v2_fuel_calibration_tests
/tmp/greatscan35_v2_fuel_calibration_tests

c++ -std=c++17 -Wall -Wextra -Werror \
  tests/read_only_dtc_test.cpp src/core/obd_dtc.cpp src/core/obd_vin.cpp src/core/isotp.cpp \
  -o /tmp/greatscan35_v2_read_only_dtc_tests
/tmp/greatscan35_v2_read_only_dtc_tests

c++ -std=c++17 -Wall -Wextra -Werror \
  tests/vehicle_mode_test.cpp src/core/obd_dtc.cpp src/core/obd_vin.cpp src/core/isotp.cpp \
  -o /tmp/greatscan35_v2_vehicle_mode_tests
/tmp/greatscan35_v2_vehicle_mode_tests

c++ -std=c++17 -Wall -Wextra -Werror tests/obd_vin_test.cpp src/core/obd_vin.cpp src/core/isotp.cpp -o /tmp/greatscan35_v2_vin_tests
/tmp/greatscan35_v2_vin_tests
