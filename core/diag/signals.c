/* signals.c - the registry (signals.h).
 *
 * The parameters are those of SAE J1979 service 01. The layouts were compared between public descriptions of the
 * standard (docs/sources.md); only what at least two of them agree on is here. Several parameters have an older,
 * shorter layout whose bits mean something else, so a reply is decoded only if it has the length given here. */
#include "diag/signals.h"

#define READ -1, -1
#define NUM(pid, len, sup, at, size, mul, add, dec) pid, len, sup, at, size, K_NUM, dec, mul, add
#define BITS(pid, len, sup, byte, low, count) pid, len, sup, byte, (low) * 8 + (count), K_BITS, 0, 1, 0
#define VOLVO(len, at, size, kind, mul, add, dec) 0, len, 0, at, size, kind, dec, mul, add
#define STATE4 "Reserved|Open loop|Closed loop|Fault reported"

const sig_def SIG[] = {
  { "batt_adapter", "Battery voltage (at the OBD connector)", "Battery", "V", 0, 0, 0, 0, 0, K_NUM, 1, 1, 0, 8, 16, EVERY_SLOW, 0, "Measured by the OBD adapter itself.", READ },
  { "volts", "Control module voltage", "Battery", "V", NUM(0x42, 2, 0, 0, 2, 0.001, 0, 2), 8, 16, EVERY_FAST, 0, "The supply voltage as the engine module measures it.", READ },
  { "rpm", "Engine speed", "Engine", "rpm", NUM(0x0C, 2, 0, 0, 2, 0.25, 0, 0), 0, 5000, EVERY_FAST, 0, "Revolutions of the crankshaft per minute.", READ },
  { "speed", "Vehicle speed", "Engine", "km/h", NUM(0x0D, 1, 0, 0, 1, 1, 0, 0), 0, 200, EVERY_FAST, 0, "Road speed as the engine module has it.", READ },
  { "load", "Engine load", "Engine", "%", NUM(0x04, 1, 0, 0, 1, 100.0 / 255, 0, 0), 0, 100, EVERY_FAST, 0, "How much of what is possible at this speed the engine is giving.", READ },
  { "coolant", "Coolant temperature", "Engine", "\xC2\xB0""C", NUM(0x05, 1, 0, 0, 1, 1, -40, 0), -20, 130, EVERY_SLOW, 0, "Temperature of the engine coolant.", READ },
  { "oil_temp", "Engine oil temperature", "Engine", "\xC2\xB0""C", NUM(0x5C, 1, 0, 0, 1, 1, -40, 0), -20, 150, EVERY_SLOW, 0, "Temperature of the engine oil.", READ },
  { "pedal", "Accelerator pedal", "Engine", "%", NUM(0x49, 1, 0, 0, 1, 100.0 / 255, 0, 0), 0, 100, EVERY_FAST, 0, "Position of the accelerator pedal, sensor D.", READ },
  { "torque_want", "Torque asked for", "Engine", "%", NUM(0x61, 1, 0, 0, 1, 1, -125, 0), -25, 125, EVERY_FAST, 0, "Torque the driver asks for, in percent of the reference torque.", READ },
  { "torque_is", "Torque given", "Engine", "%", NUM(0x62, 1, 0, 0, 1, 1, -125, 0), -25, 125, EVERY_FAST, 0, "Torque the engine gives, in percent of the reference torque.", READ },
  { "torque_ref", "Reference torque", "Engine", "Nm", NUM(0x63, 2, 0, 0, 2, 1, 0, 0), 0, 600, EVERY_RARE, 0, "What 100 % torque stands for on this engine.", READ },
  { "run_time", "Time since the engine started", "Engine", "s", NUM(0x1F, 2, 0, 0, 2, 1, 0, 0), 0, 7200, EVERY_SLOW, 0, "Seconds since this engine start.", READ },
  { "ambient", "Outside temperature", "Engine", "\xC2\xB0""C", NUM(0x46, 1, 0, 0, 1, 1, -40, 0), -30, 50, EVERY_RARE, 0, "Air temperature outside the vehicle.", READ },
  { "fuel_level", "Fuel level", "Fuel", "%", NUM(0x2F, 1, 0, 0, 1, 100.0 / 255, 0, 0), 0, 100, EVERY_RARE, 0, "How full the tank is.", READ },
  { "fuel_rate", "Fuel consumption", "Fuel", "L/h", NUM(0x5E, 2, 0, 0, 2, 0.05, 0, 1), 0, 40, EVERY_FAST, 0, "Fuel the engine uses at this moment.", READ },
  { "rail", "Fuel rail pressure", "Fuel", "kPa", NUM(0x23, 2, 0, 0, 2, 10, 0, 0), 0, 250000, EVERY_FAST, 0, "Pressure in the fuel rail.", READ },
  { "rail_want", "Fuel pressure, requested", "Fuel", "kPa", NUM(0x6D, 11, 1, 1, 2, 10, 0, 0), 0, 250000, EVERY_FAST, 0, "Rail pressure the engine module asks for.", READ },
  { "rail_is", "Fuel pressure, actual", "Fuel", "kPa", NUM(0x6D, 11, 2, 3, 2, 10, 0, 0), 0, 250000, EVERY_FAST, 0, "Rail pressure that is there.", READ },
  { "rail_diff", "Fuel pressure, actual minus requested", "Fuel", "kPa", 0, 0, 0, 0, 0, K_NUM, 0, 1, 0, -20000, 20000, EVERY_FAST, 0, "Worked out by this app from the two values above.", 17, 16 },
  { "rail_temp", "Fuel temperature", "Fuel", "\xC2\xB0""C", NUM(0x6D, 11, 3, 5, 1, 1, -40, 0), -20, 120, EVERY_SLOW, 0, "Temperature of the fuel in the rail.", READ },
  { "maf", "Air mass flow", "Air and turbo", "g/s", NUM(0x10, 2, 0, 0, 2, 0.01, 0, 1), 0, 300, EVERY_FAST, 0, "Air that goes into the engine.", READ },
  { "map", "Intake manifold pressure", "Air and turbo", "kPa", NUM(0x0B, 1, 0, 0, 1, 1, 0, 0), 0, 255, EVERY_FAST, 0, "Absolute pressure in the intake manifold. The sensor's reading ends at 255 kPa.", READ },
  { "baro", "Barometric pressure", "Air and turbo", "kPa", NUM(0x33, 1, 0, 0, 1, 1, 0, 0), 60, 110, EVERY_RARE, 0, "Absolute pressure of the air outside.", READ },
  { "iat", "Intake air temperature", "Air and turbo", "\xC2\xB0""C", NUM(0x0F, 1, 0, 0, 1, 1, -40, 0), -20, 100, EVERY_SLOW, 0, "Temperature of the air going in.", READ },
  { "cact", "Charge air temperature", "Air and turbo", "\xC2\xB0""C", NUM(0x77, 5, 1, 1, 1, 1, -40, 0), -20, 150, EVERY_SLOW, 0, "Air temperature after the charge air cooler, bank 1 sensor 1.", READ },
  { "boost_want", "Boost pressure, requested", "Air and turbo", "kPa", NUM(0x70, 10, 1, 1, 2, 0.03125, 0, 1), 0, 350, EVERY_FAST, 0, "Boost the engine module asks for, turbo A. Absolute pressure.", READ },
  { "boost_is", "Boost pressure, actual", "Air and turbo", "kPa", NUM(0x70, 10, 2, 3, 2, 0.03125, 0, 1), 0, 350, EVERY_FAST, 0, "Boost that is there, turbo A. Absolute pressure.", READ },
  { "boost_diff", "Boost pressure, actual minus requested", "Air and turbo", "kPa", 0, 0, 0, 0, 0, K_NUM, 1, 1, 0, -100, 100, EVERY_FAST, 0, "Worked out by this app from the two values above.", 26, 25 },
  { "boost_state", "Boost control", "Air and turbo", "", BITS(0x70, 10, 3, 9, 0, 2), 0, 3, EVERY_SLOW, STATE4, "How the engine module says it is controlling the boost.", READ },
  { "vgt_want", "Turbo vanes, requested", "Air and turbo", "%", NUM(0x71, 6, 1, 1, 1, 100.0 / 255, 0, 0), 0, 100, EVERY_FAST, 0, "Position asked of the turbo's variable geometry, turbo A.", READ },
  { "vgt_is", "Turbo vanes, actual", "Air and turbo", "%", NUM(0x71, 6, 2, 2, 1, 100.0 / 255, 0, 0), 0, 100, EVERY_FAST, 0, "Position the turbo's variable geometry has, turbo A.", READ },
  { "egr_want", "EGR valve, requested", "EGR", "%", NUM(0x69, 7, 1, 1, 1, 100.0 / 255, 0, 0), 0, 100, EVERY_FAST, 0, "Opening asked of exhaust gas recirculation valve A.", READ },
  { "egr_is", "EGR valve, actual", "EGR", "%", NUM(0x69, 7, 2, 2, 1, 100.0 / 255, 0, 0), 0, 100, EVERY_FAST, 0, "Opening that exhaust gas recirculation valve A has.", READ },
  { "egr_err", "EGR valve, error", "EGR", "%", NUM(0x69, 7, 3, 3, 1, 100.0 / 128, -100, 0), -100, 100, EVERY_FAST, 0, "How far valve A is from where it should be, as the engine module works it out.", READ },
  { "egr_cmd", "EGR, commanded", "EGR", "%", NUM(0x2C, 1, 0, 0, 1, 100.0 / 255, 0, 0), 0, 100, EVERY_FAST, 0, "Exhaust gas recirculation asked for. The older form of this value.", READ },
  { "egr_temp", "EGR temperature", "EGR", "\xC2\xB0""C", NUM(0x6B, 5, 1, 1, 1, 1, -40, 0), -20, 215, EVERY_SLOW, 0, "Temperature of the recirculated exhaust gas, bank 1 sensor 1.", READ },
  { "egt1", "Exhaust gas temperature 1", "Exhaust and DPF", "\xC2\xB0""C", NUM(0x78, 9, 1, 1, 2, 0.1, -40, 0), 0, 900, EVERY_SLOW, 0, "Exhaust temperature sensor 1, bank 1. Where it sits is up to the maker.", READ },
  { "egt2", "Exhaust gas temperature 2", "Exhaust and DPF", "\xC2\xB0""C", NUM(0x78, 9, 2, 3, 2, 0.1, -40, 0), 0, 900, EVERY_SLOW, 0, "Exhaust temperature sensor 2, bank 1.", READ },
  { "egt3", "Exhaust gas temperature 3", "Exhaust and DPF", "\xC2\xB0""C", NUM(0x78, 9, 3, 5, 2, 0.1, -40, 0), 0, 900, EVERY_SLOW, 0, "Exhaust temperature sensor 3, bank 1.", READ },
  { "egt4", "Exhaust gas temperature 4", "Exhaust and DPF", "\xC2\xB0""C", NUM(0x78, 9, 4, 7, 2, 0.1, -40, 0), 0, 900, EVERY_SLOW, 0, "Exhaust temperature sensor 4, bank 1.", READ },
  { "dpf_dp", "DPF pressure difference", "Exhaust and DPF", "kPa", 0x7A, 7, 1, 1, 2, K_SIGNED, 2, 0.01, 0, 0, 40, EVERY_FAST, 0, "Pressure lost across the particulate filter. It rises with exhaust flow as well as with soot and ash, so compare it at the same engine speed and load.", READ },
  { "dpf_t_in", "DPF inlet temperature", "Exhaust and DPF", "\xC2\xB0""C", NUM(0x7C, 9, 1, 1, 2, 0.1, -40, 0), 0, 800, EVERY_SLOW, 0, "Exhaust temperature before the particulate filter.", READ },
  { "dpf_t_out", "DPF outlet temperature", "Exhaust and DPF", "\xC2\xB0""C", NUM(0x7C, 9, 2, 3, 2, 0.1, -40, 0), 0, 800, EVERY_SLOW, 0, "Exhaust temperature after the particulate filter.", READ },
  { "regen_on", "DPF regeneration", "Exhaust and DPF", "", BITS(0x8B, 7, 1, 1, 0, 1), 0, 1, EVERY_SLOW, "Not running|Running", "Whether the filter is being burnt clean at this moment.", READ },
  { "regen_kind", "DPF regeneration type", "Exhaust and DPF", "", BITS(0x8B, 7, 2, 1, 1, 1), 0, 1, EVERY_SLOW, "Passive|Active", "Passive: by the heat of normal driving. Active: the engine module raises the exhaust temperature.", READ },
  { "regen_due", "DPF regeneration trigger", "Exhaust and DPF", "%", NUM(0x8B, 7, 5, 2, 1, 100.0 / 255, 0, 0), 0, 100, EVERY_SLOW, 0, "How near the next regeneration is: 0 % just after one, 100 % when one is due. It follows soot loading, but it is not the soot mass and says nothing about ash.", READ },
  { "regen_time", "Average time between regenerations", "Exhaust and DPF", "min", NUM(0x8B, 7, 6, 3, 2, 1, 0, 0), 0, 1500, EVERY_RARE, 0, "Average the engine module keeps.", READ },
  { "regen_dist", "Average distance between regenerations", "Exhaust and DPF", "km", NUM(0x8B, 7, 7, 5, 2, 1, 0, 0), 0, 1000, EVERY_RARE, 0, "Average the engine module keeps.", READ },
  { "def_level", "AdBlue level", "Exhaust and DPF", "%", NUM(0x85, 10, 3, 5, 1, 100.0 / 255, 0, 0), 0, 100, EVERY_RARE, 0, "How full the reagent tank is, on vehicles that have one.", READ },
  { "nox1", "NOx sensor 1", "Exhaust and DPF", "ppm", NUM(0x83, 9, 1, 1, 2, 1, 0, 0), 0, 1500, EVERY_SLOW, 0, "Nitrogen oxides at bank 1 sensor 1.", READ },
  { "nox2", "NOx sensor 2", "Exhaust and DPF", "ppm", NUM(0x83, 9, 2, 3, 2, 1, 0, 0), 0, 1500, EVERY_SLOW, 0, "Nitrogen oxides at bank 1 sensor 2.", READ },
  { "mil", "Engine warning lamp", "Status", "", BITS(0x01, 4, 0, 0, 7, 1), 0, 1, EVERY_SLOW, "Off|Requested", "Whether the engine module asks for the engine warning lamp.", READ },
  { "dtc_count", "Confirmed emission fault codes", "Status", "", BITS(0x01, 4, 0, 0, 0, 7), 0, 10, EVERY_SLOW, 0, "How many confirmed codes the module counts. Other modules are not in it.", READ },
  { "odo", "Odometer", "Status", "km", NUM(0xA6, 4, 0, 0, 4, 0.1, 0, 0), 0, 400000, EVERY_RARE, 0, "Total distance, on vehicles that offer it here.", READ },
  { "dist_mil", "Distance with the warning lamp on", "Status", "km", NUM(0x21, 2, 0, 0, 2, 1, 0, 0), 0, 5000, EVERY_RARE, 0, "Driven since the engine warning lamp came on.", READ },
  { "dist_clr", "Distance since codes were cleared", "Status", "km", NUM(0x31, 2, 0, 0, 2, 1, 0, 0), 0, 65535, EVERY_RARE, 0, "Driven since the fault codes were last cleared.", READ },
  { "warmups", "Warm-ups since codes were cleared", "Status", "", NUM(0x30, 1, 0, 0, 1, 1, 0, 0), 0, 255, EVERY_RARE, 0, "Engine warm-ups since the fault codes were last cleared.", READ },
  { "rail_abs", "Fuel rail pressure (absolute)", "Fuel", "kPa", NUM(0x59, 2, 0, 0, 2, 10, 0, 0), 0, 250000, EVERY_FAST, 0, "Absolute pressure in the fuel rail.", READ },
  { "timing", "Fuel injection timing", "Fuel", "\xC2\xB0", NUM(0x5D, 2, 0, 0, 2, 0.0078125, -210, 1), -20, 30, EVERY_FAST, 0, "Start of the main injection, in degrees of the crankshaft before top dead centre.", READ },
  { "egr_err2", "EGR error", "EGR", "%", NUM(0x2D, 1, 0, 0, 1, 100.0 / 128, -100, 0), -100, 100, EVERY_FAST, 0, "How far the exhaust gas recirculation is from what is asked for. The older form of this value.", READ },
  { "load_abs", "Absolute load", "Engine", "%", NUM(0x43, 2, 0, 0, 2, 100.0 / 255, 0, 0), 0, 400, EVERY_FAST, 0, "Air in each cylinder compared with a full one at normal pressure. A turbo takes it above 100 %.", READ },
#include "diag/volvo_signals.inc"
  /* of this unit and of the link: no request to the vehicle */
  { "ihu_cpu", "Head unit processor load", "Head unit", "%", 0, 0, 0, 0, 0, K_NUM, 0, 1, 0, 0, 100, EVERY_SLOW, 0, "How busy the head unit's processor is, from the time it was idle.", READ },
  { "ihu_mem", "Head unit memory in use", "Head unit", "%", 0, 0, 0, 0, 0, K_NUM, 0, 1, 0, 0, 100, EVERY_SLOW, 0, "Working memory in use, of what the system reports as its total.", READ },
  { "link_ms", "Answer time of the vehicle", "Link", "ms", 0, 0, 0, 0, 0, K_NUM, 0, 1, 0, 0, 500, EVERY_SLOW, 0, "Time from the last request to its answer, adapter and Wi-Fi included.", READ },
  { "link_lost", "Requests without an answer", "Link", "%", 0, 0, 0, 0, 0, K_NUM, 1, 1, 0, 0, 100, EVERY_SLOW, 0, "Share of all requests of this connection that got no usable answer.", READ },
};
const u32 SIGS = sizeof SIG / sizeof *SIG;
typedef char signals_fit[sizeof SIG / sizeof *SIG <= SIGS_MAX ? 1 : -1];

int sig_find(const char *id)
{
  u32 i;
  for (i = 0; i < SIGS; i++) if (st_eq(SIG[i].id, id)) return (int)i;
  return -1;
}

int sig_local(u32 i) { return i != SIG_VOLTS_ADAPTER && !SIG[i].pid && !SIG[i].did && SIG[i].plus < 0; }

int sig_decode(const sig_def *s, const u8 *d, u32 n, double *v)
{
  u32 raw = 0, i;
  if (s->did ? n < s->len : !s->pid || n != s->len) return Q_UNSUPPORTED;
  if (s->sup && !(d[0] & (1u << (s->sup - 1)))) return Q_UNSUPPORTED;
  if (s->kind == K_BITS) { *v = (double)((d[s->at] >> (s->size >> 3)) & ((1u << (s->size & 7)) - 1u)); return Q_OK; }
  if ((u32)s->at + s->size > n) return Q_UNSUPPORTED;
  for (i = 0; i < s->size; i++) raw = raw << 8 | d[s->at + i];
  if (s->pid == 0x83 && raw == 0xFFFFu) return Q_INVALID;      /* the sensor has no result yet */
  if (s->kind == K_SIGNED && (raw & 0x8000u)) *v = -(double)(0x10000u - raw) * s->mul + s->add;
  else *v = (double)raw * s->mul + s->add;
  return Q_OK;
}

void sig_label(const sig_def *s, double v, char *out, u32 cap)
{
  const char *p = s->labels;
  u32 k, n = 0;
  if (!p) { st_real(out, cap, v, s->dec); return; }
  for (k = (u32)v; k && *p; p++) if (*p == '|') k--;
  for (; *p && *p != '|' && n + 1 < cap; p++) out[n++] = *p;
  out[n] = 0;
}
