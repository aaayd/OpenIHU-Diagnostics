#!/usr/bin/env python3
"""Writes content/guide.json: general advice about standardised fault codes.

The texts are this project's own, about what such a code means on diesel cars in general. No limits, procedures or part
numbers of any maker are in them, and none may be added without a source that can be named. Raise VERSION with every change."""
import json
import os

VERSION = "1.0"
E, F = [], []


def e(codes, means, related, causes, checks, live):
    E.append(dict(codes=codes.split(), means=means, related=related, causes=causes, checks=checks, live=live.split()))


def f(prefix, means, related, causes, checks, live=""):
    F.append(dict(prefix=prefix, means=means, related=related, causes=causes, checks=checks, live=live.split()))


LOOK = "With the engine off and cold, look for loose plugs, chafed wires and split hoses near the part."
CLEAR = "Note when it comes back: a code that returns at once is a different matter from one that shows up once a month."
WATCH = "Record the values to watch on a drive with a second person, and look at them afterwards."

e("P0299 P2262 P2263", "The turbo delivers less boost than the engine module asks for.", ["Turbo", "Intake", "EGR"],
  ["A split or loose charge air hose", "A leak at the charge air cooler", "Turbo vanes that stick or their actuator", "A boost pressure sensor that reads wrongly", "A clogged air filter"],
  ["Listen for a hiss or whistle under load.", LOOK, "Compare requested and actual boost at the same load. A gap that grows with load fits a leak.", WATCH], "boost_want boost_is boost_diff vgt_want vgt_is map rpm")
e("P0234", "The boost pressure is higher than the engine module asks for.", ["Turbo", "Intake"],
  ["Turbo vanes stuck in the closed position", "Their actuator or its supply", "A pressure sensor that reads too high"], [LOOK, "Drive gently: too much boost can harm the engine.", WATCH], "boost_want boost_is vgt_want vgt_is rpm")
e("P0401 P0400", "Less exhaust gas is recirculated than the engine module expects.", ["EGR", "Intake"],
  ["Soot in the EGR valve or its cooler", "A valve that sticks", "An air mass sensor that reads wrongly", "A leak in the intake"], ["Compare requested and actual EGR.", LOOK, WATCH], "egr_want egr_is egr_err egr_cmd egr_err2 maf")
e("P0402", "More exhaust gas is recirculated than the engine module expects.", ["EGR"], ["An EGR valve that does not close", "An air mass sensor that reads too low"], ["Compare requested and actual EGR at idle.", LOOK], "egr_want egr_is egr_err maf")
e("P0403 P0404 P0405 P0406 P0409", "The electrical side of the EGR valve or its position sensor is out of range.", ["EGR", "Wiring"], ["A plug or wire at the valve", "The valve's motor or position sensor"], [LOOK, CLEAR], "egr_want egr_is volts")
e("P2002 P2003", "The particulate filter does not hold back as much as it should, or its pressure drop is too low.", ["Particulate filter", "Exhaust"],
  ["A cracked or missing filter", "A pressure hose that is split or has come off", "A pressure difference sensor that reads wrongly"], ["Look at the two thin hoses of the pressure sensor.", "Compare the pressure difference at idle and at a higher engine speed: it should rise.", CLEAR], "dpf_dp dpf_t_in dpf_t_out")
e("P2463 P242F", "The particulate filter holds more soot or ash than the engine module allows.", ["Particulate filter", "EGR", "Fuel injection"],
  ["Many short trips, so that the filter never finishes burning clean", "Regenerations that were interrupted", "An underlying fault that makes more soot, such as low boost or an EGR fault", "Ash after a high mileage, which burning does not remove"],
  ["Look for other codes first: the engine module may refuse to regenerate while they are there.", "See how near the next regeneration is, and whether one runs.", "Follow the owner's manual on what to do when the filter is full. Do not force a regeneration at a standstill: the exhaust gets hot enough to start a fire."], "regen_due regen_on dpf_dp dpf_t_in regen_dist regen_time")
e("P2458 P2459", "Regeneration of the particulate filter lasts too long or comes too often.", ["Particulate filter"], ["Short trips", "Something that makes too much soot", "Exhaust temperature that does not get high enough"], ["Look for other codes about boost, EGR or exhaust temperature.", WATCH], "regen_dist regen_time regen_due egt1 dpf_t_in")
e("P2452 P2453 P2454 P2455", "The sensor for the pressure difference across the particulate filter is out of range.", ["Particulate filter", "Wiring"], ["The sensor or its plug", "Hoses that are blocked, split or swapped"], ["Look at both hoses from end to end.", "With the ignition on and the engine off the difference should be near zero."], "dpf_dp")
e("P0087 P0093", "The pressure in the fuel rail is too low.", ["Fuel supply", "Fuel injection"],
  ["A clogged fuel filter", "Low fuel, or air in the fuel", "A leak", "The high pressure pump or its regulator", "An injector that returns too much fuel"],
  ["Is there enough fuel, and was the right kind filled in?", "Look and smell for a leak, with the engine off. Never feel for a leak at a running engine: the pressure can inject fuel through the skin.", "Compare requested and actual pressure under load."], "rail_want rail_is rail_diff rail rail_abs load rpm")
e("P0088", "The pressure in the fuel rail is too high.", ["Fuel injection"], ["The pressure regulator or its wiring", "A pressure sensor that reads wrongly", "A blocked return line"], ["Compare requested and actual pressure.", CLEAR], "rail_want rail_is rail_diff rail rail_abs")
e("P0190 P0191 P0192 P0193", "The fuel rail pressure sensor is out of range or not believable.", ["Fuel injection", "Wiring"], ["The sensor's plug or wiring", "The sensor"], [LOOK, CLEAR], "rail_is rail rail_abs volts")
e("P0201 P0202 P0203 P0204 P0205", "The electrical circuit of an injector is faulty. The last digit is the cylinder.", ["Fuel injection", "Wiring"], ["The injector's plug or wiring", "The injector", "Its driver in the engine module"], ["Leave this to a workshop: injectors work at a high voltage and are under high fuel pressure.", CLEAR], "rpm load")
e("P0300 P0301 P0302 P0303 P0304 P0305", "The engine module noticed that a cylinder does not contribute as it should. The last digit is the cylinder, 0 means several.", ["Fuel injection", "Engine"], ["An injector", "Low compression", "Air in the fuel"], ["Is it there only when cold, or always?", "Look for fuel pressure or injector codes set at the same time."], "rpm load rail_diff")
e("P0101 P0102 P0103 P0100", "The air mass sensor is out of range or does not fit the other values.", ["Intake"], ["A dirty sensor or air filter", "A leak between the sensor and the turbo", "The plug or wiring"], [LOOK, "Check that the air filter is seated and clean.", WATCH], "maf map rpm load")
e("P0106 P0107 P0108 P0236 P0237 P0238", "A pressure sensor of the intake is out of range or not believable.", ["Intake", "Wiring"], ["Soot on the sensor", "The plug or wiring", "The sensor"], ["With the engine off, manifold and barometric pressure should be nearly the same.", LOOK], "map baro boost_is")
e("P0128", "The coolant takes too long to get warm.", ["Cooling"], ["A thermostat that stays open", "Low coolant", "A temperature sensor that reads wrongly", "Very cold weather with little load"], ["Check the coolant level when the engine is cold. Never open a hot cooling system.", "Record the coolant temperature from a cold start."], "coolant ambient oil_temp")
e("P0115 P0116 P0117 P0118", "The coolant temperature sensor is out of range or not believable.", ["Cooling", "Wiring"], ["The sensor or its plug"], ["After a night outside, coolant, intake air and outside temperature should be close together."], "coolant iat ambient")
e("P0217", "The engine got too hot.", ["Cooling"], ["Low coolant", "A fan or water pump that does not work", "A blocked radiator"], ["Do not drive on. Let it cool down before anything is opened.", "Check the coolant level when it is cold."], "coolant oil_temp")
e("P0380 P0670 P0671 P0672 P0673 P0674 P0675 P0676", "A glow plug, or the control of the glow plugs, is faulty.", ["Cold start"], ["A worn glow plug", "The glow plug control unit", "Wiring"], ["Does the engine start badly when it is cold? In warm weather this is often not noticed."], "coolant ambient")
e("P0420", "The catalytic converter works less well than expected.", ["Exhaust"], ["An aged converter", "A leak in the exhaust", "A sensor that reads wrongly"], ["Listen for a leak in the exhaust when the engine is cold.", CLEAR], "egt1 egt2")
e("P0471 P0472 P0473 P0470", "The exhaust pressure sensor is out of range or not believable.", ["Exhaust"], ["Soot in the sensor's pipe", "The sensor or its plug"], [LOOK], "dpf_dp")
e("P0544 P0545 P0546 P2031 P2032 P2033", "An exhaust temperature sensor is out of range.", ["Exhaust", "Particulate filter"], ["The sensor, which ages from heat", "Its plug or wiring"], ["After a cold night all exhaust temperatures should be close to the outside temperature.", LOOK], "egt1 egt2 egt3 egt4 ambient")
e("P0560 P0561 P0562 P0563", "The supply voltage of the module was not where it should be.", ["Battery and charging", "Wiring"], ["A weak battery", "The alternator or its control", "A poor connection at the battery or a ground point", "A recent jump start"], ["Record the voltage with the engine off, at the start and with the engine running.", "Look for loose or corroded battery terminals.", "Codes like this often come in many modules at once after a low battery."], "volts bat_v bat_soc bat_a batt_adapter")
e("P0335 P0336 P0340 P0341", "The signal of a crankshaft or camshaft sensor is missing or not believable.", ["Engine", "Wiring"], ["The sensor or its plug", "Metal dust on the sensor", "The timing of the engine"], ["If the engine runs unevenly or makes new noises, stop it and have it checked.", LOOK], "rpm")
e("P0520 P0521 P0522 P0523 P0524", "The oil pressure, or its sensor, is not where it should be.", ["Lubrication"], ["Low oil", "The sensor or its plug", "Worn bearings or oil pump"], ["Check the oil level at once. If the oil pressure warning is on, stop the engine and do not start it again."], "oil_temp rpm")
e("P20EE P229F P2200 P2201 P2202 P2203", "The reduction of nitrogen oxides, or a NOx sensor, is not as expected.", ["Exhaust", "AdBlue"], ["A NOx sensor", "Poor or old AdBlue", "Deposits at its injector", "An aged converter"], ["Is there enough AdBlue of the right kind?", "The owner's manual says whether the car will refuse to start after some distance."], "nox1 nox2 def_level")
e("P203B P203F P204F P20E8", "The AdBlue system reports a problem with level, pressure or quality.", ["AdBlue"], ["An empty tank", "A level sensor", "The pump or a blocked line"], ["Check the level and fill up with the right fluid."], "def_level")
e("P0601 P0602 P0603 P0604 P0605 P0606 P0607", "The module reports a fault inside itself or in its software.", ["Control module"], ["Low voltage while it was starting or being updated", "The module"], ["Check battery and charging first.", CLEAR], "volts bat_v")
e("P0700", "The gearbox module asks the engine module to turn on the warning lamp. The actual fault is stored in the gearbox module.", ["Gearbox"], ["See the codes of the gearbox module"], ["Run a full scan, so that the gearbox module is read too."], "tcm_t tcm_gear")
e("P0217 P0218", "The gearbox oil got too hot.", ["Gearbox", "Cooling"], ["Heavy towing or long hill starts", "Low oil", "A blocked cooler"], ["Stop and let it cool down in P with the engine idling, as the owner's manual describes."], "tcm_t coolant")
e("P0730 P0731 P0732 P0733 P0734 P0735 P0736", "The ratio of the gearbox does not fit the gear that is engaged.", ["Gearbox"], ["Low or old oil", "A valve in the gearbox", "Worn clutches"], ["Have it looked at soon: driving on can make it worse.", WATCH], "tcm_want tcm_is tcm_gear tcm_t")
E[:] = [x for x in E if x["codes"] != ["P0217", "P0218"]] + [dict([x for x in E if x["codes"] == ["P0217", "P0218"]][0], codes=["P0218"])]

NET = ["A module that had no power or was still starting", "Low battery voltage", "A plug or wire of the network", "The module that is not heard"]
NETCHECK = ["See in the module list whether the module that is named answers now.", "Check battery and charging: low voltage makes many modules complain about each other.", "Codes that only one module has point to that module; the same code in many points to the one they name."]
f("P00", "A fault in the control of fuel and air, or their extra sensors.", ["Engine", "Intake"], ["A sensor, its plug or wiring", "A leak", "The part that is controlled"], [LOOK, CLEAR], "rpm load")
f("P01", "A fault in measuring fuel or air.", ["Intake", "Fuel supply"], ["A sensor, its plug or wiring", "A leak in the intake"], [LOOK, CLEAR], "maf map iat coolant")
f("P02", "A fault in fuel injection or boost.", ["Fuel injection", "Turbo"], ["A plug or wire", "An injector or actuator"], [LOOK, CLEAR], "rail_diff boost_diff rpm")
f("P03", "A fault in combustion, in the crankshaft or camshaft signal, or in glowing.", ["Engine"], ["A sensor, its plug or wiring", "A cylinder that does not work as it should"], [LOOK, CLEAR], "rpm load")
f("P04", "A fault in emission control.", ["EGR", "Exhaust"], ["Soot or deposits", "A sensor, its plug or wiring"], [LOOK, CLEAR], "egr_want egr_is dpf_dp")
f("P05", "A fault in speed, idle or auxiliary inputs.", ["Engine", "Battery and charging"], ["A sensor or switch", "Supply voltage"], [LOOK, CLEAR], "volts speed rpm")
f("P06", "A fault inside a control module or in one of its outputs.", ["Control module"], ["Supply voltage", "The module or its software"], ["Check battery and charging first.", CLEAR], "volts")
f("P07", "A fault in the gearbox.", ["Gearbox"], ["Oil level or condition", "A sensor or valve in the gearbox"], [CLEAR, "Run a full scan, so that the gearbox module is read too."], "tcm_t tcm_gear")
f("P2", "A fault of the engine or its emission control, from the newer part of the standard's list.", ["Engine", "Exhaust"], ["A sensor, its plug or wiring", "The part that the title names"], [LOOK, CLEAR], "rpm load")
f("P3", "A fault of the engine, from the newest part of the standard's list.", ["Engine"], ["The part that the title names"], [LOOK, CLEAR], "")
f("P0", "A fault of the engine or gearbox.", ["Engine", "Gearbox"], ["The part that the title names"], [LOOK, CLEAR], "")
f("U0", "A module does not hear from another one, or gets something from it that it cannot use.", ["Network", "Battery and charging"], NET, NETCHECK, "volts bat_v link_lost")
f("U3", "A fault in a module's software, supply or network connection.", ["Network", "Battery and charging"], NET, NETCHECK, "volts bat_v")
f("C0", "A fault in brakes, steering or suspension.", ["Brakes", "Steering"], ["A sensor, its plug or wiring", "Damage or dirt at a wheel sensor"], ["If a brake or steering warning is on, do not drive until it has been checked.", LOOK], "")
f("B0", "A fault in the body, airbags or comfort systems.", ["Body"], ["A plug or wire", "The part that the title names"], ["Leave everything about airbags and belt tensioners to a workshop: they can go off.", CLEAR], "")

out = os.path.join(os.path.dirname(os.path.dirname(os.path.abspath(__file__))), "content", "guide.json")
json.dump(dict(version=VERSION, about="General advice of the OpenIHU Diagnostics project about standardised codes. Not from Volvo.", entries=E, families=F), open(out, "w", encoding="utf-8", newline="\n"), ensure_ascii=False, indent=1)
codes = [c for x in E for c in x["codes"]]
titles = {l.split("\t")[0] for l in open(os.path.join(os.path.dirname(out), "dtc.tsv"), encoding="utf-8")}
assert not [c for c in codes if c not in titles], [c for c in codes if c not in titles]
assert len(codes) == len(set(codes)), [c for c in set(codes) if codes.count(c) > 1]
print("%d entries for %d codes, %d families" % (len(E), len(codes), len(F)))
