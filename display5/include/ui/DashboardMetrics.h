#pragma once
#include <Arduino.h>
#include <cmath>
#include "../../../shared/telemetry_protocol.h"
namespace DashboardMetrics {
using namespace Telemetry;
enum class TileKind : uint8_t {Metric,Vin};
struct Tile { Field field; const char* label; const char* unit; uint8_t decimals; TileKind kind=TileKind::Metric; };
constexpr int Drive2Page=13;
constexpr int Drive2CardsPerPanel=4;
const Tile drive2[]={
 {Coolant,"ENGINE TEMP","C",1},{Atf,"TRANS TEMP","C",1},
 {BoostPsi,"BOOST","psi",1},{StarterVoltage,"STARTER VOLTAGE","V",1},
 {Speed,"SPEED","km/h",1},{Rpm,"RPM","rpm",1},{EgtPre,"PRE-DPF","C",1},{FuelRemaining,"FUEL LEFT","L",1}};
const Tile drive[]={
 {Speed,"SPEED","km/h",1},{Rpm,"RPM","rpm",1},{BoostPsi,"BOOST","psi",1},
 {Coolant,"COOLANT","C",1},{Atf,"TRANSMISSION","C",1},{Gear,"ENGAGED GEAR","",0},
 {FuelRemaining,"FUEL LEFT","L",1},{EgtPre,"PRE-DPF","C",1},{Dpf,"DPF SOOT LOAD","%",1}};
const Tile trip[]={
 {DriveDistance,"DISTANCE","km",1},{DriveSeconds,"TRIP TIME","h:mm",0},{DriveEconomy,"AVG. ECONOMY","L/100 km",1},
 {DriveFuel,"FUEL USED","L",2},{DriveRange,"EST. RANGE","km",0},{DriveSpeed,"AVG. MOVING","km/h",1}};
const Tile peaks[]={
 {DrivePeakBoost,"MAX BOOST","psi",1},{DrivePeakPre,"MAX PRE-DPF","C",0},{DrivePeakPost,"MAX POST-DPF","C",0},
 {DrivePeakCoolant,"MAX COOLANT","C",1},{DrivePeakRail,"MAX RAIL","MPa",1},{DriveMovingSeconds,"MOVING TIME","h:mm",0}};
const Tile engine[]={
 {Load,"ENGINE LOAD","%",1},{Map,"MAP","kPa",1},{Maf,"MAF","g/s",1},
 {Throttle,"THROTTLE","%",1},{Intake,"INTAKE","C",1},{ChargeAir,"CHARGE AIR","C",1},
 {FuelRate,"FUEL RATE","L/h",2},{Rail,"RAIL PRESSURE","MPa",2},{Dpf,"DPF SOOT","%",1},
 {EgtPre,"EGT PRE","C",1},{EgtPost,"EGT POST","C",1},{ModuleVoltage,"PCM VOLTAGE","V",1},
 {FuelLevel,"FUEL LEVEL","%",1},{FuelRemaining,"FUEL LEFT","L",1},{DesiredRail,"DESIRED RAIL","MPa",2},
 {FuelTemp,"FUEL TEMP","C",1},{Egr,"COMMANDED EGR","%",1},{EgrError,"EGR ERROR","%",1}};
const Tile battery[]={
 {StarterVoltage,"STARTER VOLTAGE","V",1},{StarterSoc,"STARTER CHARGE","%",1},
 {StarterCurrent,"STARTER CURRENT","A",1},{StarterTemp,"STARTER TEMP","C",1}};
const Tile trans[]={
 {Gear,"ENGAGED GEAR","",0},{Selector,"RANGE SELECTOR","",0},{ShiftInput,"SPORT / MANUAL","",0},
 {OutputShaft,"OUTPUT SHAFT","rpm",0},{Atf,"ATF TEMP","C",1},{TcmVoltage,"TCM SUPPLY","V",3}};
const Tile vehicle[]={
 {Odometer,"ODOMETER","km",1},{OutsideAir,"OUTSIDE AIR","C",1},{Ambient,"AMBIENT AIR","C",1},
 {DistanceMil,"DISTANCE / MIL","km",0},{DistanceClear,"SINCE CLEAR","km",0},{Dimmer,"AUTO DIMMER","",0},
 {StarterVoltage,"STARTER","V",2},{StarterSoc,"STARTER CHARGE","%",0},{StarterCurrent,"STARTER CURRENT","A",1},
 {StarterTemp,"STARTER TEMP","C",1},{Steering,"STEERING WHEEL","degrees",1},{Can2State,"CAN2 / IPC","",0}};
constexpr Tile reference[]={
 // Preserve the original source-specific reference readings first.
 {PcmHighSpeed,"PCM 1505","km/h",1},{PcmCoolant,"PCM F405","C",1},{PcmRpm,"PCM F40C","rpm",0},
 {PcmSpeed,"PCM F40D","speed km/h",0},{PcmIntake,"PCM F40F","C",1},{PcmAmbient,"PCM F446","C",1},
 {PcmFuelRate,"PCM F45E","L/h",2},{TcmHighSpeed,"TCM 1505","km/h",1},{TcmRpm,"TCM F40C","rpm",0},
 {TcmSpeed,"TCM F40D","speed km/h",0},{StandardSpeed,"PID 0D","speed km/h",0},{Ambient,"PID 46","C",1},
 // Engine, fuel and emissions.
 {Speed,"SPEED","km/h",1},{Rpm,"ENGINE RPM","rpm",0},{BoostPsi,"BOOST","psi",1},
 {Coolant,"COOLANT","C",1},{Load,"ENGINE LOAD","%",1},{Map,"MAP","kPa",1},
 {Baro,"BAROMETRIC","kPa",1},{Maf,"MAF","g/s",1},{Throttle,"THROTTLE","%",1},
 {Intake,"INTAKE","C",1},{ChargeAir,"CHARGE AIR","C",1},{EngineSeconds,"ENGINE RUNTIME","h:mm",0},
 {ModuleVoltage,"PCM VOLTAGE","V",2},{FuelLevel,"FUEL LEVEL","%",1},{FuelRemaining,"FUEL LEFT","L",1},
 {FuelRate,"FUEL RATE","L/h",2},{Rail,"ACTUAL RAIL","MPa",2},{DesiredRail,"DESIRED RAIL","MPa",2},
 {FuelTemp,"FUEL TEMP","C",1},{Egr,"COMMANDED EGR","%",1},{EgrError,"EGR ERROR","%",1},
 {EgtPre,"PRE-DPF EGT","C",1},{EgtPost,"POST-DPF EGT","C",1},{Dpf,"DPF SOOT LOAD","%",1},
 // Transmission, including readings removed from the smaller Trans page.
 {Gear,"ENGAGED GEAR","",0},{CommandedGear,"COMMANDED GEAR","",0},{Selector,"RANGE SELECTOR","",0},
 {ShiftInput,"SPORT / MANUAL","",0},{OutputShaft,"OUTPUT SHAFT","rpm",0},{Atf,"ATF TEMP","C",1},
 {AtfSensorVoltage,"ATF SENSOR","V",3},{TcmVoltage,"TCM SUPPLY","V",3},
 // Vehicle starter battery.
 {StarterVoltage,"STARTER VOLTAGE","V",2},{StarterSoc,"STARTER CHARGE","%",1},
 {StarterCurrent,"STARTER CURRENT","A",1},{StarterTemp,"STARTER TEMP","C",1},
 // Vehicle and link readings.
 {Odometer,"ODOMETER","km",1},{OutsideAir,"OUTSIDE AIR","C",1},{DistanceMil,"DISTANCE / MIL","km",0},
 {DistanceClear,"SINCE CLEAR","km",0},{Steering,"STEERING WHEEL","degrees",1},{Dimmer,"AUTO DIMMER","",0},
 {Can2State,"CAN2 / IPC","",0},{InstantEconomy,"INSTANT ECONOMY","L/100 km",1},
 // Separate trip accumulators have distinct labels and appear once each.
 {DriveDistance,"THIS DRIVE DISTANCE","km",1},{DriveSeconds,"THIS DRIVE TIME","h:mm",0},{DriveEconomy,"THIS DRIVE ECONOMY","L/100 km",1},
 {DriveFuel,"THIS DRIVE FUEL","L",2},{DriveRange,"THIS DRIVE RANGE","km",0},{DriveSpeed,"THIS DRIVE AVG SPEED","km/h",1},
 {DrivePeakBoost,"THIS DRIVE MAX BOOST","psi",1},{DrivePeakPre,"THIS DRIVE MAX PRE-DPF","C",1},{DrivePeakPost,"THIS DRIVE MAX POST-DPF","C",1},
 {DrivePeakCoolant,"THIS DRIVE MAX COOLANT","C",1},{DrivePeakRail,"THIS DRIVE MAX RAIL","MPa",2},{DriveMovingSeconds,"THIS DRIVE MOVING","h:mm",0},
 {TripDistance,"TRIP A DISTANCE","km",1},{TripSeconds,"TRIP A TIME","h:mm",0},{TripEconomy,"TRIP A ECONOMY","L/100 km",1},
 {TripFuel,"TRIP A FUEL","L",2},{TripRange,"TRIP A RANGE","km",0},{TripSpeed,"TRIP A AVG SPEED","km/h",1},
 {TripPeakBoost,"TRIP A MAX BOOST","psi",1},{TripPeakPre,"TRIP A MAX PRE-DPF","C",1},{TripPeakPost,"TRIP A MAX POST-DPF","C",1},
 {TripPeakCoolant,"TRIP A MAX COOLANT","C",1},{TripPeakRail,"TRIP A MAX RAIL","MPa",2},{TripMovingSeconds,"TRIP A MOVING","h:mm",0},
 {TripBDistance,"TRIP B DISTANCE","km",1},{TripBSeconds,"TRIP B TIME","h:mm",0},{TripBEconomy,"TRIP B ECONOMY","L/100 km",1},
 {TripBFuel,"TRIP B FUEL","L",2},{TripBRange,"TRIP B RANGE","km",0},{TripBSpeed,"TRIP B AVG SPEED","km/h",1},
 {TripBPeakBoost,"TRIP B MAX BOOST","psi",1},{TripBPeakPre,"TRIP B MAX PRE-DPF","C",1},{TripBPeakPost,"TRIP B MAX POST-DPF","C",1},
 {TripBPeakCoolant,"TRIP B MAX COOLANT","C",1},{TripBPeakRail,"TRIP B MAX RAIL","MPa",2},{TripBMovingSeconds,"TRIP B MOVING","h:mm",0},
 {Count,"VIN / LAST READ","",0,TileKind::Vin}};
constexpr bool referenceComplete() {
 bool seen[Count]{};bool vin=false;
 for(const auto& tile:reference) {
  if(tile.kind==TileKind::Vin) {if(vin) return false;vin=true;continue;}
  if(tile.field>=Count || isCenturyField(tile.field) || seen[tile.field]) return false;
  seen[tile.field]=true;
 }
 for(int i=0;i<Count;++i) if(!isCenturyField(Field(i)) && !seen[i]) return false;
 return vin;
}
static_assert(referenceComplete(),"Reference must contain every active telemetry field exactly once, plus VIN");
constexpr int gaugeCount() {
 int result=0;for(int i=0;i<Count;++i) if(!isCenturyField(Field(i))) ++result;
 return result;
}
constexpr int GaugeCount=gaugeCount();
inline Tile metricTile(Field field) {
 for(const auto& tile:drive) if(tile.field==field) return tile;
 for(const auto& tile:reference) if(tile.field==field && tile.kind==TileKind::Metric) return tile;
 return {Count,"UNAVAILABLE","",0};
}
constexpr Field gaugeField(int index) {
 for(int i=0;i<Count;++i) if(!isCenturyField(Field(i)) && index--==0) return Field(i);
 return Count;
}
const Tile linkTiles[]={
 {Can2State,"CAN2 / IPC","",0},{Dimmer,"AUTO DIMMER","",0},
 {Speed,"VEHICLE SPEED","km/h",1},{Rpm,"ENGINE","rpm",0},{Odometer,"ODOMETER","km",1},
 {Baro,"BAROMETRIC","kPa",0},{EngineSeconds,"ENGINE RUNTIME","h:mm",0},
 {Count,"VIN / LAST READ","",0,TileKind::Vin}};
template<size_t N> constexpr int count(const Tile (&)[N]) { return N; }
inline int tileCount(int page) {
 switch(page) {
  case 0:return count(drive);
  case Drive2Page:return count(drive2);
  case 1:return count(trip)+count(peaks);
  case 2:return count(engine);
  case 3:return count(battery);
  case 5:return count(trans);
  case 6:return count(vehicle);
  case 9:return count(reference);
  case 11:return count(linkTiles);
  default:return 0;
 }
}
inline int panelCapacity(int page,int defaultCapacity) {return page==Drive2Page?Drive2CardsPerPanel:defaultCapacity;}
inline int panelCount(int page,int cardsPerPanel) {const int capacity=panelCapacity(page,cardsPerPanel);return (tileCount(page)+capacity-1)/capacity;}
inline String number(const Packet& p,Field f,bool live,unsigned d=0) { return live && has(p,f) ? String(p.values[f],d):"--"; }
inline String gearNumber(const Packet& p,Field field,bool live) {
 return live && has(p,field) && p.values[field]>=1 && p.values[field]<=10?String(p.values[field],0):"--";
}
inline String selector(float v) {
 switch(int(v)) { case 70:return "P";case 60:return "R";case 50:return "N";case 46:return "D";case 10:return "S";default:return "--"; }
}
inline String driveGear(const Packet& p,bool live) {
 if(!live) return "--";
 const String range=has(p,Selector)?selector(p.values[Selector]):"--";
 if(range=="P" || range=="R" || range=="N") return range;
 const String engaged=gearNumber(p,Gear,live);
 if(engaged=="--") return engaged;
 if(range=="D" || range=="S") return range+"-"+engaged;
 return engaged;
}
inline bool sportMode(const Packet& p) {
 if(has(p,Selector) && p.values[Selector]==10) return true;
 if(!has(p,ShiftInput)) return false;
 const float input=p.values[ShiftInput];
 return input==196608 || input==65536 || input==131072; // S, S-, S+.
}
inline String formatted(const Packet& p,const Tile& t,bool live) {
 if(!live || (!has(p,t.field) && !(t.field==Gear && has(p,Selector)))) return "--";
 const float v=p.values[t.field];
 if(t.field==Gear) {
  String s=has(p,Selector)?selector(p.values[Selector]):"--";
  String g=gearNumber(p,Gear,live);
  return s=="D" || s=="S" ? s+(g=="--"?"":" "+g) : s!="--"?s:g;
 }
 if(t.field==CommandedGear) return gearNumber(p,CommandedGear,live);
 if(t.field==Selector) return selector(v);
 if(t.field==ShiftInput) { switch(int(v)) { case 458752:return "D";case 196608:return "S";case 65536:return "S-";case 131072:return "S+";default:return "--"; } }
 if(t.field==Dimmer) return v==1?"NIGHT":"DAY";
 if(t.field==Can2State) { const int flags=int(v);return !(flags&1)?"FAILED":flags&2?"SEARCH":flags&4?"RETRY":flags&32?"LIVE":"IDLE"; }
 if(t.field==TripBSeconds || t.field==TripBMovingSeconds || t.field==DriveSeconds || t.field==TripSeconds || t.field==DriveMovingSeconds || t.field==TripMovingSeconds || t.field==EngineSeconds) {
  const uint32_t m=uint32_t(fmaxf(0,fminf(v,4.0e9f))/60); char text[24];snprintf(text,sizeof(text),"%lu:%02lu",(unsigned long)(m/60),(unsigned long)(m%60));return text;
 }
 return number(p,t.field,live,t.decimals);
}
inline Tile tileAt(int current,bool tripB,int i) {
 if(current==0) return drive[i];
 if(current==Drive2Page) return drive2[i];
 if(current==1) {
  Tile t=i>=6?peaks[i%6]:trip[i%6];
  t.field=Field(t.field+(i>=6?(tripB?TripBPeakBoost:TripPeakBoost)-DrivePeakBoost:(tripB?TripBDistance:TripDistance)-DriveDistance));
  return t;
 }
 const Tile* list=current==2?engine:current==3?battery:current==5?trans:current==6?vehicle:current==9?reference:linkTiles;
 return list[i];
}
}
