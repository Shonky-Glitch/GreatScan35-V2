#include <cassert>
#include <cmath>
#include <cstdint>
#include <iostream>

#include "decoders.h"
#include "functional_discovery.h"
#include "isotp.h"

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
    assert(decodeMode01(0x49, throttle, sizeof(throttle), 130, data));
    assert(near(data.throttlePct.value, 25.098f));
    const uint8_t oilTemp[] = {115};
    assert(decodeMode01(0x5C, oilTemp, sizeof(oilTemp), 140, data));
    assert(near(data.oilTempC.value, 75.0f));

    const uint8_t atf[] = {0x06, 0x95};
    assert(decodeFordDid(0x7E9, 0x1E1C, atf, sizeof(atf), 150, data));
    assert(near(data.atfRaw.value, 1685.0f));
    const uint8_t fuelTemp[] = {90};
    assert(decodeFordDid(0x7E8, 0x0522, fuelTemp, sizeof(fuelTemp), 160, data));
    assert(near(data.fuelTempC.value, 50.0f));
    const uint8_t ambient[] = {65};
    assert(decodeFordDid(0x7E8, 0xDD05, ambient, sizeof(ambient), 170, data));
    assert(near(data.ambientC.value, 25.0f));

    const uint8_t pcmSupplyVoltage[] = {0x38, 0x18};
    assert(decodeFordDid(0x7E8, FordTestDids::PcmSupplyVoltage, pcmSupplyVoltage, sizeof(pcmSupplyVoltage), 180, data));
    assert(near(data.pcmSupplyVoltageV.value, 14.36f));
    const uint8_t pcmRaw[] = {0x01, 0x4F};
    assert(decodeFordDid(0x7E8, 0x033C, pcmRaw, sizeof(pcmRaw), 190, data));
    assert(near(data.pcmTestRaw[2].value, 335.0f));

    const uint8_t odometer[] = {0x1B, 0xA2, 0xE7};
    assert(decodeFordDid(0x728, 0x404C, odometer, sizeof(odometer), 200, data));
    assert(near(data.odometerKm.value, 181117.5f));
    const uint8_t batterySoc[] = {0x55};
    assert(decodeFordDid(0x72E, 0x4028, batterySoc, sizeof(batterySoc), 210, data));
    assert(near(data.batterySocPct.value, 85.0f));
    const uint8_t batteryTemp[] = {60};
    assert(decodeFordDid(0x72E, 0x4029, batteryTemp, sizeof(batteryTemp), 220, data));
    assert(near(data.batteryTempC.value, 20.0f));
    const uint8_t batteryVoltage[] = {168};
    assert(decodeFordDid(0x72E, 0x402A, batteryVoltage, sizeof(batteryVoltage), 230, data));
    assert(near(data.batteryVoltageV.value, 14.4f));
    const uint8_t batteryCurrent[] = {129};
    assert(decodeFordDid(0x72E, 0x402B, batteryCurrent, sizeof(batteryCurrent), 240, data));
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

    std::cout << "GreatScan 3.5 V2 native smoke tests passed\n";
    return 0;
}
