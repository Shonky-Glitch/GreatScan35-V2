#pragma once
#include "ui/DashboardFeatures.h"
#include "ui/DashboardMetrics.h"
#include <algorithm>
#include <limits>
namespace DriveDials {
using Settings=DashboardFeatures::DialSettings;
struct Dial {
    Telemetry::Field field;
    const char* title;
    const char* unit;
    float low,high,orange,red;
    bool lowWarning=false;
    uint8_t decimals=1;
    float valueScale=1;
};
enum class Band { Green,Orange,Red };
inline uint16_t color(Band band) {return band==Band::Green?0x47E4:band==Band::Orange?0xFD20:0xF800;}
inline Band band(const Dial& dial,float value) {
    return dial.lowWarning?(value<dial.red?Band::Red:value<dial.orange?Band::Orange:Band::Green):
        (value>=dial.red?Band::Red:value>=dial.orange?Band::Orange:Band::Green);
}
inline Dial at(int slot,const DashboardFeatures::Settings& warnings,const Settings& settings) {
    using namespace Telemetry;using namespace DashboardFeatures;
    switch(slot) {
        case 0:return {Coolant,"ENGINE TEMP","C",40,std::max(130.0f,warnings.limits[HotCoolant]+15),warnings.limits[HotCoolant]-10,warnings.limits[HotCoolant]};
        case 1:return {Atf,"TRANS TEMP","C",20,std::max(150.0f,warnings.limits[HotTransmission]+15),warnings.limits[HotTransmission]-10,warnings.limits[HotTransmission]};
        case 2:return {BoostPsi,"BOOST","psi",0,std::max(25.0f,settings.boostRed+4),settings.boostOrange,settings.boostRed};
        default:return {StarterVoltage,"STARTER VOLTAGE","V",std::min(10.0f,warnings.limits[LowStarter]-1),16,warnings.limits[LowStarter]+0.5f,warnings.limits[LowStarter],true};
    }
}
inline Dial forField(Telemetry::Field field,const DashboardFeatures::Settings& warnings,const Settings& settings,float rawValue=0) {
    using namespace Telemetry;using namespace DashboardFeatures;
    const auto tile=DashboardMetrics::metricTile(field);
    const float neutral=std::numeric_limits<float>::infinity();
    Dial dial{field,tile.label,tile.unit,0,100,neutral,neutral,false,tile.decimals};
    switch(field) {
        case Coolant: case PcmCoolant: case DrivePeakCoolant: case TripPeakCoolant: case TripBPeakCoolant:
            dial.low=40;dial.high=std::max(130.0f,warnings.limits[HotCoolant]+15);dial.orange=warnings.limits[HotCoolant]-10;dial.red=warnings.limits[HotCoolant];
            if(field==Coolant) dial.title="ENGINE TEMP";
            break;
        case Atf:dial=at(1,warnings,settings);break;
        case BoostPsi: case DrivePeakBoost: case TripPeakBoost: case TripBPeakBoost:
            dial.high=std::max(25.0f,settings.boostRed+4);dial.orange=settings.boostOrange;dial.red=settings.boostRed;break;
        case StarterVoltage:dial=at(3,warnings,settings);break;
        case ModuleVoltage: case TcmVoltage:
            dial.low=std::min(10.0f,warnings.limits[LowStarter]-1);dial.high=16;dial.orange=warnings.limits[LowStarter]+0.5f;dial.red=warnings.limits[LowStarter];dial.lowWarning=true;break;
        case AtfSensorVoltage:dial.high=5;break;
        case Speed: case PcmSpeed: case StandardSpeed: case TcmSpeed: case PcmHighSpeed: case TcmHighSpeed:
        case DriveSpeed: case TripSpeed: case TripBSpeed:dial.high=200;break;
        case Rpm: case PcmRpm: case TcmRpm:dial.high=6000;break;
        case OutputShaft:dial.high=10000;break;
        case Map:dial.high=350;break;
        case Baro:dial.low=60;dial.high=120;break;
        case Maf:dial.high=300;break;
        case FuelRemaining:
            dial.high=80;dial.lowWarning=true;dial.red=warnings.limits[LowFuel];dial.orange=dial.red+10;break;
        case FuelLevel:
            dial.lowWarning=true;dial.red=warnings.limits[LowFuel]*100/80;dial.orange=std::min(100.0f,dial.red+12.5f);break;
        case FuelRate: case PcmFuelRate:dial.high=60;break;
        case Rail: case DesiredRail: case DrivePeakRail: case TripPeakRail: case TripBPeakRail:dial.high=200;break;
        case EgtPre: case EgtPost: case DrivePeakPre: case DrivePeakPost: case TripPeakPre: case TripPeakPost: case TripBPeakPre: case TripBPeakPost:
            dial.high=1000;break;
        case Intake: case PcmIntake: case ChargeAir: case FuelTemp: case StarterTemp:
            dial.low=-20;dial.high=120;break;
        case OutsideAir: case Ambient: case PcmAmbient:dial.low=-20;dial.high=60;break;
        case StarterCurrent:dial.low=-250;dial.high=250;break;
        case EgrError:dial.low=-100;break;
        case Steering:dial.low=-780;dial.high=780;break;
        case Odometer:dial.high=500000;break;
        case DistanceMil: case DistanceClear: case DriveDistance: case TripDistance: case TripBDistance:
            dial.high=1000;break;
        case DriveRange: case TripRange: case TripBRange:dial.high=1200;break;
        case DriveFuel: case TripFuel: case TripBFuel:dial.high=80;break;
        case InstantEconomy: case DriveEconomy: case TripEconomy: case TripBEconomy:dial.high=30;break;
        case EngineSeconds: case DriveSeconds: case TripSeconds: case TripBSeconds: case DriveMovingSeconds: case TripMovingSeconds: case TripBMovingSeconds:
            dial.unit="min";dial.valueScale=1.0f/60;dial.high=600;dial.decimals=1;break;
        default:break; // Percentages use 0-100; categorical readings use cards.
    }
    const float value=rawValue*dial.valueScale;
    // Counters and unexpected live ranges expand rather than pinning the needle.
    if(std::isfinite(value) && (value>dial.high || value<dial.low)) {
        const float step=std::pow(10.0f,std::floor(std::log10(std::max(1.0f,std::fabs(value)))));
        dial.high=std::max(dial.high,std::ceil(value/step)*step);
        dial.low=std::min(dial.low,std::floor(value/step)*step);
    }
    return dial;
}
inline float fraction(const Dial& dial,float value) {return std::max(0.0f,std::min(1.0f,(value-dial.low)/(dial.high-dial.low)));}
}
