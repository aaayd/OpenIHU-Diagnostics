/* volvo_signals.inc - values that Volvo's own modules give under identifiers that are not standardised.
 *
 * Vehicle signal definitions from the OBDb (https://github.com/OBDb), by OBDb contributors, licensed under CC BY-SA 4.0
 * (https://creativecommons.org/licenses/by-sa/4.0/). This file is a selection from its Volvo repositories, put into this
 * app's form with names and texts of its own, and is under the same licence.
 *
 * Taken were only identifiers whose recorded answers, from at least six cars of this platform (model years 2017 to 2022),
 * gave believable values when decoded this way. Battery voltage, charge and service distance are read in the same way by
 * the polestar-diag project, from recordings of its own. None of it comes from Volvo or was confirmed by it. The first
 * number is the module's address, the second the identifier; core/link/guard.c lets exactly these through. */
#define RECORDED " Volvo's own identifier, known from public recordings of other cars."
  { "bat_v", "Battery voltage (battery sensor)", "Battery", "V", VOLVO(2, 0, 2, K_NUM, 0.025, 5, 2), 8, 16, EVERY_SLOW, 0, "Voltage of the starter battery as the central electronic module has it." RECORDED, READ, 0x1A01, 0x40CD },
  { "bat_soc", "Battery state of charge", "Battery", "%", VOLVO(2, 0, 2, K_NUM, 0.1, 0, 0), 0, 100, EVERY_SLOW, 0, "How full the starter battery is, as the central electronic module works it out. It is not the battery's health." RECORDED, READ, 0x1A01, 0x4028 },
  { "bat_a", "Battery current", "Battery", "A", VOLVO(2, 0, 2, K_NUM, 0.0625, -512, 1), -100, 100, EVERY_SLOW, 0, "Current of the starter battery. Above zero it is being charged." RECORDED, READ, 0x1A01, 0x4090 },
  { "bat_t", "Battery temperature", "Battery", "\xC2\xB0""C", VOLVO(1, 0, 1, K_NUM, 1, -50, 0), -30, 70, EVERY_RARE, 0, "Temperature of the starter battery as the central electronic module has it." RECORDED, READ, 0x1A01, 0x40D3 },
  { "tcm_t", "Gearbox oil temperature", "Gearbox", "\xC2\xB0""C", VOLVO(2, 0, 2, K_SIGNED, 1, 0, 0), -20, 140, EVERY_SLOW, 0, "Temperature of the automatic gearbox's oil." RECORDED, READ, 0x1632, 0xDA3B },
  { "tcm_gear", "Gear", "Gearbox", "", VOLVO(2, 1, 1, K_NUM, 1, 0, 0), 0, 8, EVERY_SLOW, 0, "The gear the gearbox is in, 0 when it is in none." RECORDED, READ, 0x1632, 0xDA85 },
  { "tcm_want", "Gear ratio, requested", "Gearbox", "", VOLVO(2, 0, 2, K_NUM, 0.001, 0, 3), 0, 6, EVERY_SLOW, 0, "The ratio the gearbox module asks for." RECORDED, READ, 0x1632, 0xDA47 },
  { "tcm_is", "Gear ratio, actual", "Gearbox", "", VOLVO(2, 0, 2, K_NUM, 0.000244, 0, 3), 0, 6, EVERY_SLOW, 0, "The ratio the gearbox module measures. It differs from the requested one during every change of gear and with the torque converter open, so a difference alone is no sign of slip." RECORDED, READ, 0x1632, 0xDA34 },
  { "brake_fl", "Brake disc temperature, front left", "Brakes", "\xC2\xB0""C", VOLVO(8, 0, 2, K_NUM, 0.1, 0, 0), 0, 500, EVERY_SLOW, 0, "Worked out by the brake module, not measured." RECORDED, READ, 0x1631, 0xFEE7 },
  { "brake_fr", "Brake disc temperature, front right", "Brakes", "\xC2\xB0""C", VOLVO(8, 2, 2, K_NUM, 0.1, 0, 0), 0, 500, EVERY_SLOW, 0, "Worked out by the brake module, not measured." RECORDED, READ, 0x1631, 0xFEE7 },
  { "brake_rl", "Brake disc temperature, rear left", "Brakes", "\xC2\xB0""C", VOLVO(8, 4, 2, K_NUM, 0.1, 0, 0), 0, 500, EVERY_SLOW, 0, "Worked out by the brake module, not measured." RECORDED, READ, 0x1631, 0xFEE7 },
  { "brake_rr", "Brake disc temperature, rear right", "Brakes", "\xC2\xB0""C", VOLVO(8, 6, 2, K_NUM, 0.1, 0, 0), 0, 500, EVERY_SLOW, 0, "Worked out by the brake module, not measured." RECORDED, READ, 0x1631, 0xFEE7 },
  { "odo_dim", "Odometer (driver display)", "Status", "km", VOLVO(3, 0, 3, K_NUM, 1, 0, 0), 0, 400000, EVERY_RARE, 0, "Total distance as the driver display has it." RECORDED, READ, 0x1801, 0x61BB },
  { "service_km", "Distance since the last service", "Status", "km", VOLVO(2, 0, 2, K_NUM, 1, 0, 0), 0, 30000, EVERY_RARE, 0, "Driven since the service reminder was last reset." RECORDED, READ, 0x1801, 0xD903 },
  { "cabin_t", "Temperature inside", "Climate", "\xC2\xB0""C", VOLVO(1, 0, 1, K_NUM, 0.8, -60, 0), -20, 60, EVERY_SLOW, 0, "Air temperature in the cabin, as the climate module has it." RECORDED, READ, 0x1A11, 0x9843 },
#undef RECORDED
