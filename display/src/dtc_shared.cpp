// Reuse the exact decoder and description database used by the web dashboard.
#include "../../src/core/dtc.cpp"
#include "../../src/core/dtc_decoder.cpp"
#include "../../src/core/dtc_database.cpp"

// Shared diagnostic response validation includes the VIN character check.
#include "../../src/core/isotp.cpp"
#include "../../src/core/obd_vin.cpp"
