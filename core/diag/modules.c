/* modules.c - the modules a car of this platform can have, and where they are asked.
 *
 * The addresses are from public sources, not from Volvo (docs/sources.md); each entry says how sure it is. No car has them
 * all: what does not answer is shown as "no answer", never as a fault of the car. */
#include "diag/diag.h"

const mod_def MOD[] = {
  { "ECM", "Engine Control Module", "Runs the engine and its emission control.", 0x1630, "In two public lists of this platform's addresses", 1 },
  { "TCM", "Transmission Control Module", "Runs the automatic gearbox.", 0x1632, "In a public list, and in recorded answers of cars of this platform", 1 },
  { "CEM", "Central Electronic Module", "The gateway between networks, and much of the body electrics.", 0x1A01, "In two public lists of this platform's addresses", 1 },
  { "BCM", "Brake Control Module", "Brakes, stability control and wheel speeds.", 0x1631, "In a public list, and in recorded answers of cars of this platform", 1 },
  { "DIM", "Driver Information Module", "The driver display.", 0x1801, "In two public lists of this platform's addresses", 1 },
  { "IHU", "Infotainment Head Unit", "The centre display: the unit this app runs on.", 0x1201, "In two public lists, and in Volvo's own software files for this unit", 1 },
  { "TVM", "Telematics Module", "Mobile network and emergency call. Later cars have a TCAM in its place.", 0x1202, "In one public list only", 1 },
  { "CCM", "Climate Control Module", "Heating, ventilation and air conditioning.", 0x1A11, "In two public lists of this platform's addresses", 1 },
  { "VCM", "Vehicle Connectivity Module", "The gateway to diagnostics over IP.", 0x1001, "In one public list only", 0 },
  { "SRS", "Supplemental Restraint System", "Airbags and belt tensioners.", 0x1C01, "In two public lists of this platform's addresses", 0 },
  { "PSCM", "Power Steering Control Module", "Electric power steering.", 0x1612, "In two public lists of this platform's addresses", 0 },
  { "DEM", "Differential Electronic Module", "The rear axle coupling of all-wheel drive cars.", 0x1638, "In a public list, and in recorded answers of cars of this platform", 0 },
  { "EGSM", "Electronic Gear Selector Module", "The gear selector.", 0x1633, "In two public lists of this platform's addresses", 0 },
  { "SAS", "Steering Angle Sensor", "", 0x1616, "In two public lists of this platform's addresses", 0 },
  { "SCL", "Steering Column Lock", "", 0x1615, "In two public lists of this platform's addresses", 0 },
  { "SWM", "Steering Wheel Module", "", 0x1B91, "In two public lists of this platform's addresses", 0 },
  { "AUD", "Audio Module", "The amplifier.", 0x1212, "In two public lists of this platform's addresses", 0 },
  { "WAM", "Wide-Angle Module", "The parking cameras.", 0x1431, "In two public lists of this platform's addresses", 0 },
  { "SODL", "Side Obstacle Detection Left", "", 0x1432, "In two public lists of this platform's addresses", 0 },
  { "SODR", "Side Obstacle Detection Right", "", 0x1433, "In two public lists of this platform's addresses", 0 },
  { "DDM", "Driver Door Module", "", 0x1A12, "In two public lists of this platform's addresses", 0 },
  { "PDM", "Passenger Door Module", "", 0x1A13, "In two public lists of this platform's addresses", 0 },
  { "POT", "Power Operated Tailgate", "", 0x1A15, "In two public lists of this platform's addresses", 0 },
  { "OHC", "Overhead Console", "", 0x1B22, "In two public lists of this platform's addresses", 0 },
  { "BBS", "Battery Backed-up Sounder", "The alarm siren.", 0x1B51, "In two public lists of this platform's addresses", 0 },
  { "BMS", "Battery Monitoring Sensor", "The sensor at the starter battery.", 0x1B61, "In two public lists of this platform's addresses", 0 },
  { "HCML", "Headlight Control Module Left", "", 0x1BB3, "In two public lists of this platform's addresses", 0 },
  { "HCMR", "Headlight Control Module Right", "", 0x1BB4, "In two public lists of this platform's addresses", 0 },
};
const u32 MODS = sizeof MOD / sizeof *MOD;
