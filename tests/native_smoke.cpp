#include <cassert>
#include <cmath>
#include <cstdint>
#include <cstring>
#include <iostream>

#include "decoders.h"
#include "dtc.h"
#include "dtc_baseline.h"
#include "functional_discovery.h"
#include "isotp.h"
#include "trip_computer.h"

namespace
{
bool near(const float left, const float right, const float tolerance = 0.01f)
{
    return std::fabs(left - right) <= tolerance;
}
}

int main()
{
    const ModuleRoute confirmedCan2Routes[] = {
        FordRoutes::Ipma,
        FordRoutes::Gwm,
        FordRoutes::Ipc,
        FordRoutes::Sccm,
        FordRoutes::Acm,
        FordRoutes::Pscm,
        FordRoutes::Rcm,
        FordRoutes::Rtm,
        FordRoutes::Abs,
        FordRoutes::Trm,
        FordRoutes::Fcim,
    };
    const uint32_t confirmedRequestIds[] = {
        0x706, 0x716, 0x720, 0x724, 0x727, 0x730, 0x737, 0x751, 0x760, 0x791, 0x7A7,
    };
    const uint32_t confirmedResponseIds[] = {
        0x70E, 0x71E, 0x728, 0x72C, 0x72F, 0x738, 0x73F, 0x759, 0x768, 0x799, 0x7AF,
    };
    for (size_t index = 0; index < sizeof(confirmedCan2Routes) / sizeof(confirmedCan2Routes[0]); ++index)
    {
        assert(confirmedCan2Routes[index].bus == CanBus::Can2);
        assert(confirmedCan2Routes[index].requestId == confirmedRequestIds[index]);
        assert(confirmedCan2Routes[index].responseId == confirmedResponseIds[index]);
    }
    assert(FordRoutes::Bdycm.bus == CanBus::Can1);
    assert(FordRoutes::Bdycm.requestId == 0x726);
    assert(FordRoutes::Bdycm.responseId == 0x72E);
    assert(FordPx2Profile::ModuleCount == 14);
    assert(std::strcmp(FordPx2Profile::Modules[0].route.name, "PCM") == 0);
    assert(FordPx2Profile::Modules[0].session == DiagnosticSessionRequirement::None);
    assert(std::strcmp(FordPx2Profile::Modules[2].route.name, "BdyCM") == 0);
    assert(FordPx2Profile::Modules[2].session == DiagnosticSessionRequirement::Default);
    assert(std::strcmp(FordPx2Profile::Modules[4].route.name, "GWM") == 0);
    assert(FordPx2Profile::Modules[4].session == DiagnosticSessionRequirement::Default);
    assert(std::strcmp(FordPx2Profile::Modules[5].route.name, "IPC") == 0);
    assert(FordPx2Profile::Modules[5].session == DiagnosticSessionRequirement::Extended);
    assert(std::strcmp(FordPx2Profile::Modules[13].route.name, "FCIM") == 0);

    DtcReport dtcReport;
    const uint8_t emptyDtcResponse[] = {0x59, 0x02, 0xFF};
    assert(parseDtcReport(emptyDtcResponse, sizeof(emptyDtcResponse), dtcReport) == DtcParseResult::Complete);
    assert(dtcReport.reportedCount == 0);

    // Captured BdyCM response from Decoding 2000 log_001.csv.
    const uint8_t capturedBdycmDtcResponse[] = {0x59, 0x02, 0xCA, 0xC2, 0x53, 0x87, 0x0A};
    assert(parseDtcReport(capturedBdycmDtcResponse, sizeof(capturedBdycmDtcResponse), dtcReport) == DtcParseResult::Complete);
    assert(dtcReport.reportedCount == 1);
    char dtcCode[9] = {};
    char dtcRaw[12] = {};
    assert(formatDtcCode(dtcReport.records[0], dtcCode, sizeof(dtcCode)));
    assert(formatDtcRaw(dtcReport.records[0], dtcRaw, sizeof(dtcRaw)));
    assert(std::strcmp(dtcCode, "U0253:87") == 0);
    assert(std::strcmp(dtcRaw, "C2 53 87 0A") == 0);
    assert(std::strcmp(dtcStatusLabel(dtcReport.records[0].status), "Stored") == 0);

    const uint8_t malformedDtcResponse[] = {0x59, 0x02, 0xCA, 0xC2};
    assert(parseDtcReport(malformedDtcResponse, sizeof(malformedDtcResponse), dtcReport) == DtcParseResult::Malformed);
    assert(dtcReport.rawLength == sizeof(malformedDtcResponse));
    assert(std::memcmp(dtcReport.rawResponse, malformedDtcResponse, sizeof(malformedDtcResponse)) == 0);

    uint8_t fullDtcResponse[255] = {0x59, 0x02, 0xFF};
    for (size_t i = 3; i < sizeof(fullDtcResponse); ++i) fullDtcResponse[i] = static_cast<uint8_t>(i);
    assert(parseDtcReport(fullDtcResponse, sizeof(fullDtcResponse), dtcReport) == DtcParseResult::Complete);
    assert(dtcReport.storedCount == 63 && dtcReport.reportedCount == 63 && !dtcReport.truncated);
    assert(dtcReport.records[62].status == 254);
    assert(std::memcmp(dtcReport.rawResponse, fullDtcResponse, sizeof(fullDtcResponse)) == 0);
    uint8_t oversizedDtcResponse[259] = {0x59, 0x02, 0xFF};
    assert(parseDtcReport(oversizedDtcResponse, sizeof(oversizedDtcResponse), dtcReport) == DtcParseResult::Malformed);
    assert(dtcReport.truncated && dtcReport.rawLength == 256);
    char statusText[256];
    assert(formatDtcStatus(0x0A, 0xCA, statusText, sizeof(statusText)));
    assert(std::strcmp(statusText, "0x0A / testFailedThisOperationCycle / confirmedDTC") == 0);
    assert(formatDtcStatus(0x04, 0xCA, statusText, sizeof(statusText)));
    assert(std::strcmp(statusText, "0x04") == 0); // Unsupported bit: do not guess.
    assert(formatDtcStatus(0xFF, 0xFF, statusText, sizeof(statusText)));
    assert(std::strstr(statusText, "warningIndicatorRequested"));
    assert(formatDtcStatus(0, 0xFF, statusText, sizeof(statusText)));
    assert(std::strcmp(statusText, "0x00") == 0);

    StoredDtcBaseline baseline;
    for (size_t i = 0; i < FordPx2Profile::ModuleCount; ++i)
    {
        auto& module = baseline.modules[i];
        const auto& confirmed = FordPx2Profile::Modules[i];
        std::strcpy(module.shortName, confirmed.route.name);
        std::strcpy(module.fullName, confirmed.fullName);
        module.bus = static_cast<uint8_t>(confirmed.route.bus);
        module.requestId = confirmed.route.requestId;
        module.responseId = confirmed.route.responseId;
        module.rawLength = sizeof(fullDtcResponse);
        module.dtcCount = 63;
        std::memcpy(module.raw, fullDtcResponse, sizeof(fullDtcResponse));
    }
    baseline.checksum = dtcBaselineChecksum(baseline);
    assert(validDtcBaseline(baseline));
    baseline.modules[13].raw[4] ^= 1;
    assert(!validDtcBaseline(baseline)); // Corruption must not appear as a good scan.
    baseline.modules[13].raw[4] ^= 1;
    baseline.modules[13].rawLength = 0;
    baseline.checksum = dtcBaselineChecksum(baseline);
    assert(!validDtcBaseline(baseline)); // A missing module cannot become a baseline.
    baseline.modules[13].rawLength = 255;
    baseline.modules[13].requestId ^= 1;
    baseline.checksum = dtcBaselineChecksum(baseline);
    assert(!validDtcBaseline(baseline)); // Reject an incompatible route map.
    baseline.modules[13].requestId ^= 1;
    baseline.modules[13].dtcCount = 0;
    baseline.checksum = dtcBaselineChecksum(baseline);
    assert(!validDtcBaseline(baseline)); // Counts must agree with preserved payloads.

    LiveData data;
    const uint8_t rpm[] = {0x1F, 0x40};
    assert(decodeMode01(0x0C, rpm, sizeof(rpm), 100, data));
    assert(near(data.rpm.value, 2000.0f));

    const uint8_t intakeAir[] = {70};
    assert(decodeMode01(0x0F, intakeAir, sizeof(intakeAir), 110, data));
    assert(near(data.intakeAirC.value, 30.0f));
    const uint8_t fuelLevel[] = {128};
    assert(decodeMode01(0x2F, fuelLevel, sizeof(fuelLevel), 120, data));
    assert(near(data.fuelLevelPct.value, 50.196f));
    const uint8_t throttle[] = {64};
    assert(decodeMode01(0x11, throttle, sizeof(throttle), 130, data));
    assert(near(data.throttlePct.value, 25.098f));
    const uint8_t engineRuntime[] = {0x00, 0x78};
    assert(decodeMode01(0x1F, engineRuntime, sizeof(engineRuntime), 140, data));
    assert(near(data.engineRunTimeS.value, 120.0f));
    const uint8_t milDistance[] = {0x00, 0x0A};
    assert(decodeMode01(0x21, milDistance, sizeof(milDistance), 145, data));
    assert(near(data.distanceMilOnKm.value, 10.0f));
    const uint8_t commandedEgr[] = {128};
    assert(decodeMode01(0x2C, commandedEgr, sizeof(commandedEgr), 150, data));
    assert(near(data.commandedEgrPct.value, 50.196f));
    const uint8_t egrError[] = {192};
    assert(decodeMode01(0x2D, egrError, sizeof(egrError), 155, data));
    assert(near(data.egrErrorPct.value, 50.0f));
    const uint8_t distanceSinceClear[] = {0x04, 0xD2};
    assert(decodeMode01(0x31, distanceSinceClear, sizeof(distanceSinceClear), 160, data));
    assert(near(data.distanceSinceCodesClearedKm.value, 1234.0f));
    const uint8_t standardAmbient[] = {65};
    assert(decodeMode01(0x46, standardAmbient, sizeof(standardAmbient), 165, data));
    assert(near(data.ambientC.value, 25.0f));

    const uint8_t desiredRail[] = {0x0C, 0x9B};
    assert(decodeFordDid(0x7E8, 0x03DC, desiredRail, sizeof(desiredRail), 170, data));
    assert(near(data.desiredFuelPressureMpa.value, 32.27f));
    const uint8_t egt13[] = {100};
    assert(decodeFordDid(0x7E8, 0x03F5, egt13, sizeof(egt13), 175, data));
    assert(near(data.egt13C.value, 500.0f));
    const uint8_t egt12[] = {95};
    assert(decodeFordDid(0x7E8, 0x03F6, egt12, sizeof(egt12), 180, data));
    assert(near(data.egt12C.value, 475.0f));
    const uint8_t airCharge[] = {70};
    assert(decodeFordDid(0x7E8, 0x051C, airCharge, sizeof(airCharge), 185, data));
    assert(near(data.airChargeTempC.value, 30.0f));
    const uint8_t fuelTemp[] = {90};
    assert(decodeFordDid(0x7E8, 0x0522, fuelTemp, sizeof(fuelTemp), 190, data));
    assert(near(data.fuelTempC.value, 50.0f));
    const uint8_t dpfSoot[] = {0x00, 0x48};
    assert(decodeFordDid(0x7E8, 0x0579, dpfSoot, sizeof(dpfSoot), 195, data));
    assert(near(data.dpfPct.value, 72.0f));
    const uint8_t highSpeed[] = {0x3D, 0x4E};
    assert(decodeFordDid(0x7E8, 0x1505, highSpeed, sizeof(highSpeed), 200, data));
    assert(near(data.pcmHighResolutionSpeedKph.value, 122.609375f));
    const uint8_t engagedGear[] = {5};
    assert(decodeFordDid(0x7E8, 0x1E1F, engagedGear, sizeof(engagedGear), 205, data));
    assert(near(data.pcmEngagedGear.value, 5.0f));
    const uint8_t ambient[] = {65};
    assert(decodeFordDid(0x7E8, 0xDD05, ambient, sizeof(ambient), 210, data));
    assert(near(data.outsideAirC.value, 25.0f));
    const uint8_t pcmCoolant[] = {115};
    assert(decodeFordDid(0x7E8, 0xF405, pcmCoolant, sizeof(pcmCoolant), 215, data));
    assert(near(data.pcmCoolantC.value, 75.0f));
    const uint8_t pcmRpm[] = {0x20, 0x00};
    assert(decodeFordDid(0x7E8, 0xF40C, pcmRpm, sizeof(pcmRpm), 220, data));
    assert(near(data.pcmRpm.value, 2048.0f));
    const uint8_t pcmSpeed[] = {109};
    assert(decodeFordDid(0x7E8, 0xF40D, pcmSpeed, sizeof(pcmSpeed), 225, data));
    assert(near(data.pcmSpeedKph.value, 109.0f));
    const uint8_t pcmIntake[] = {69};
    assert(decodeFordDid(0x7E8, 0xF40F, pcmIntake, sizeof(pcmIntake), 230, data));
    assert(near(data.pcmIntakeAirC.value, 29.0f));
    const uint8_t pcmAmbient[] = {63};
    assert(decodeFordDid(0x7E8, 0xF446, pcmAmbient, sizeof(pcmAmbient), 235, data));
    assert(near(data.pcmAmbientC.value, 23.0f));
    const uint8_t pcmFuelRate[] = {0x00, 0xD8};
    assert(decodeFordDid(0x7E8, 0xF45E, pcmFuelRate, sizeof(pcmFuelRate), 240, data));
    assert(near(data.pcmFuelRateLph.value, 10.8f));

    assert(decodeFordDid(0x7E9, 0x1505, highSpeed, sizeof(highSpeed), 245, data));
    assert(near(data.tcmHighResolutionSpeedKph.value, 122.609375f));
    const uint8_t commandedGear[] = {6};
    assert(decodeFordDid(0x7E9, 0x1E12, commandedGear, sizeof(commandedGear), 250, data));
    assert(near(data.tcmCommandedGear.value, 6.0f));
    const uint8_t shiftInput[] = {0x00, 0x02, 0x00, 0x00};
    assert(decodeFordDid(0x7E9, 0x1E18, shiftInput, sizeof(shiftInput), 255, data));
    assert(near(data.tcmShiftInputRaw.value, 131072.0f));
    const uint8_t outputShaft[] = {0x2D, 0xD2};
    assert(decodeFordDid(0x7E9, 0x1E1B, outputShaft, sizeof(outputShaft), 260, data));
    assert(near(data.tcmOutputShaftRpm.value, 2932.5f));
    const uint8_t atfTemperature[] = {0x03, 0x4F};
    assert(decodeFordDid(0x7E9, 0x1E1C, atfTemperature, sizeof(atfTemperature), 263, data));
    assert(near(data.tcmAtfC.value, 41.8194f));
    const uint8_t temperatureSensorVoltage[] = {0x01, 0xDE};
    assert(decodeFordDid(0x7E9, 0x1E1D, temperatureSensorVoltage, sizeof(temperatureSensorVoltage), 265, data));
    assert(near(data.tcmTemperatureSensorVoltageV.value, 0.478f));
    const uint8_t rangeSelector[] = {0x2E};
    assert(decodeFordDid(0x7E9, 0x1E23, rangeSelector, sizeof(rangeSelector), 270, data));
    assert(near(data.tcmRangeSelectorRaw.value, 46.0f));
    assert(decodeFordDid(0x7E9, 0xF40C, pcmRpm, sizeof(pcmRpm), 275, data));
    assert(near(data.tcmRpm.value, 2048.0f));
    assert(decodeFordDid(0x7E9, 0xF40D, pcmSpeed, sizeof(pcmSpeed), 280, data));
    assert(near(data.tcmSpeedKph.value, 109.0f));
    const uint8_t tcmSupplyVoltage[] = {0x36, 0xD2};
    assert(decodeFordDid(0x7E9, 0xF442, tcmSupplyVoltage, sizeof(tcmSupplyVoltage), 285, data));
    assert(near(data.tcmSupplyVoltageV.value, 14.034f));

    const uint8_t odometer[] = {0x1B, 0xA2, 0xE7};
    assert(decodeFordDid(0x728, 0x404C, odometer, sizeof(odometer), 290, data));
    assert(near(data.odometerKm.value, 181117.5f));
    const uint8_t cornerLampOff[] = {0x00, 0x00, 0x04, 0x00};
    assert(decodeFordDid(0x728, 0x61A5, cornerLampOff, sizeof(cornerLampOff), 291, data));
    assert(near(data.cornerLampDashDimActive.value, 0.0f));
    const uint8_t cornerLampOn[] = {0x00, 0x80, 0x04, 0x00};
    assert(decodeFordDid(0x728, 0x61A5, cornerLampOn, sizeof(cornerLampOn), 292, data));
    assert(near(data.cornerLampDashDimActive.value, 1.0f));
    const uint8_t steeringCenter[] = {0x1E, 0x85};
    assert(decodeFordDid(0x738, 0x3302, steeringCenter, sizeof(steeringCenter), 293, data));
    assert(near(data.steeringWheelAngleDeg.value, 1.3f));
    const uint8_t steeringFullRight[] = {0x07, 0x82};
    assert(decodeFordDid(0x738, 0x3302, steeringFullRight, sizeof(steeringFullRight), 294, data));
    assert(near(data.steeringWheelAngleDeg.value, -587.8f));
    const uint8_t batterySoc[] = {0x55};
    assert(decodeFordDid(0x72E, 0x4028, batterySoc, sizeof(batterySoc), 295, data));
    assert(near(data.batterySocPct.value, 85.0f));
    const uint8_t batteryTemp[] = {60};
    assert(decodeFordDid(0x72E, 0x4029, batteryTemp, sizeof(batteryTemp), 300, data));
    assert(near(data.batteryTempC.value, 20.0f));
    const uint8_t batteryVoltage[] = {168};
    assert(decodeFordDid(0x72E, 0x402A, batteryVoltage, sizeof(batteryVoltage), 305, data));
    assert(near(data.batteryVoltageV.value, 14.4f));
    const uint8_t batteryCurrent[] = {129};
    assert(decodeFordDid(0x72E, 0x402B, batteryCurrent, sizeof(batteryCurrent), 310, data));
    assert(near(data.batteryCurrentA.value, 2.0f));

    const uint8_t functionalSingle[] = {0x04, 0x62, 0x02, 0x02, 0x00, 0, 0, 0};
    assert(classifyFunctionalDidResponse(functionalSingle, sizeof(functionalSingle), 0x0202) ==
           FunctionalDidResponse::PositiveSingleFrame);
    const uint8_t functionalFirst[] = {0x10, 0x0A, 0x62, 0x02, 0x02, 0x00, 0, 0};
    assert(classifyFunctionalDidResponse(functionalFirst, sizeof(functionalFirst), 0x0202) ==
           FunctionalDidResponse::PositiveFirstFrame);
    const uint8_t functionalNegative[] = {0x03, 0x7F, 0x22, 0x31, 0, 0, 0, 0};
    assert(classifyFunctionalDidResponse(functionalNegative, sizeof(functionalNegative), 0x0202) ==
           FunctionalDidResponse::Negative);

    IsoTpReassembler isoTp;
    const uint8_t single[] = {0x04, 0x62, 0x40, 0x4C, 0x55, 0, 0, 0};
    assert(isoTp.ingest(0x728, single, sizeof(single), 300) == IsoTpReassembler::Result::Complete);
    assert(isoTp.payloadLength() == 4);
    assert(isoTp.payload()[0] == 0x62);

    const uint8_t first[] = {0x10, 0x0A, 0x62, 0xF1, 0x90, 'A', 'B', 'C'};
    const uint8_t next[] = {0x21, 'D', 'E', 'F', 'G', 0, 0, 0};
    assert(isoTp.ingest(0x7E8, first, sizeof(first), 400) == IsoTpReassembler::Result::Started);
    assert(isoTp.ingest(0x7E8, next, sizeof(next), 410) == IsoTpReassembler::Result::Complete);
    assert(isoTp.payloadLength() == 10);
    assert(isoTp.payload()[0] == 0x62);
    assert(isoTp.payload()[9] == 'G');

    TripComputer tripComputer;
    tripComputer.begin(0);
    TripSample tripSample;
    tripSample.engineRunning = true;
    tripSample.speedValid = true;
    tripSample.speedKph = 100.0f;
    tripSample.fuelRateValid = true;
    tripSample.fuelRateLph = 10.0f;
    tripSample.boostValid = true;
    tripSample.boostKpa = 120.0f;
    tripSample.egt12Valid = true;
    tripSample.egt12C = 480.0f;
    tripSample.egt13Valid = true;
    tripSample.egt13C = 510.0f;
    tripSample.coolantValid = true;
    tripSample.coolantC = 88.0f;
    tripSample.railPressureValid = true;
    tripSample.railPressureMpa = 145.0f;
    for (uint32_t second = 1; second <= 3600; ++second)
    {
        tripComputer.tick(second * 1000U, tripSample);
    }
    assert(near(static_cast<float>(tripComputer.currentDrive().distanceKm), 100.0f, 0.01f));
    assert(near(static_cast<float>(tripComputer.currentDrive().fuelUsedL), 10.0f, 0.01f));
    assert(near(static_cast<float>(TripComputer::averageEconomyLPer100Km(tripComputer.currentDrive())), 10.0f));
    assert(near(static_cast<float>(TripComputer::averageSpeedKph(tripComputer.currentDrive())), 100.0f));
    assert(near(tripComputer.currentDrive().maxEgt13C, 510.0f));

    tripSample.engineRunning = false;
    tripComputer.tick(3601000U, tripSample);
    assert(!tripComputer.currentDriveActive());
    tripSample.engineRunning = true;
    tripComputer.tick(3602000U, tripSample);
    assert(tripComputer.currentDriveActive());
    assert(tripComputer.currentDrive().distanceKm < 0.1);
    assert(tripComputer.tripA().distanceKm > 100.0);
    tripComputer.resetTripA();
    assert(tripComputer.tripA().distanceKm == 0.0);
    assert(tripComputer.tripB().distanceKm > 100.0);
    const auto savedB = tripComputer.tripB();
    tripComputer.tick(3603000U, tripSample);
    const auto savedA = tripComputer.tripA();
    const auto driveBeforeReset = tripComputer.currentDrive();
    tripComputer.resetTripB();
    assert(tripComputer.tripB().distanceKm == 0.0);
    assert(tripComputer.tripA().distanceKm == savedA.distanceKm);
    assert(tripComputer.currentDrive().distanceKm == driveBeforeReset.distanceKm);
    TripComputer restoredTrips;
    restoredTrips.restoreTripA(savedA);
    restoredTrips.restoreTripB(savedB);
    restoredTrips.begin(0);
    restoredTrips.tick(1000, tripSample);
    assert(restoredTrips.tripA().distanceKm > savedA.distanceKm);
    assert(restoredTrips.tripB().distanceKm > savedB.distanceKm);
    assert(restoredTrips.tripB().maxEgt13C == savedB.maxEgt13C);

    std::cout << "GreatScan 3.5 V2 native smoke tests passed\n";
    return 0;
}
