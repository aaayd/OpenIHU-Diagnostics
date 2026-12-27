# OpenIHU Diagnostics

Fault codes, live values and reports on the screen of a Volvo with a Sensus head unit: Windows CE 7, ARM, Qt 5.1.

> [!CAUTION]
> **This project is unfinished and should not be used.** Do not install it in a car. It has been tested with simulated cars only,
> not in a real one, and unofficial software can damage the head unit. The code is here for development; the install steps below
> describe how it is meant to work once it is ready.

> [!WARNING]
> Volvo [warns](https://static.nhtsa.gov/odi/tsbs/2017/MC-10130194-9999.pdf) that devices in the OBD socket can cause warnings and
> fault codes, for example about stability control. If you use an adapter, take it out when you are done, or if a warning appears.

## Nothing to plug in, if the car lets it

The head unit is wired to the car's connectivity module (VCM), and workshop tools reach the car's modules with the standard
"diagnostics over IP". The app asks the VCM for exactly that, from the inside.

**Whether the VCM answers the head unit is not known.** Nobody has published a try. What is known: the module is the head unit's
gateway at `198.18.32.1`, and apps can get through the unit's firewall. If it does not answer, open **Connect**, then **Check what
this unit can reach**: it writes to a USB stick what the module said, and which functions of the unit's own programs give values
of the car. That shows whether there is another way in.

The app also works with a Wi-Fi OBD adapter (ELM327) in the socket under the dashboard, for cars where the built-in way does not
work. Volvo's warning above is about such adapters.

You need a head unit with [Homebrew](https://github.com/aaayd/SPAppstore), IHU 3.2.

## Install

1. In Homebrew open **Repositories**, choose `aaayd/SPAppstore-Repo`, then **Branch**, and pick `beta`.
2. Install **OpenIHU Diagnostics** from the app list.
3. Switch the ignition on, open the app, and tap **Connect**. Once that has worked, the app connects by itself when you open it.

## What it does

| Page | |
|---|---|
| Overview | battery, coolant, particulate filter, codes, oil and modules, each with its state; a full scan with one tap |
| Diagnostics | codes with state, snapshot, general advice and what to watch; which modules were read; comparison with an older scan; what works on this car |
| Live data | search, bookmarks, presets, graphs, recording |
| Modules | part numbers, answer times and codes of each module, as a list or a map |
| History | sessions, notes, replay with zoom and markers, and trends: this car compared with its own past |
| Head unit | processor, memory, storage, programs, starts, USB, logs, touch test |
| Export | a report as HTML, PDF and text, tables as CSV, everything as JSON or ZIP, on a USB stick. Each file is read back and compared before the app says it is done. |

A black box keeps the last readings. When a new code or a drop in voltage appears, what was before and after it is saved.

**It only reads.** Requests go through a list of what is allowed (`core/link/guard.c`); clearing codes, writing, resets and routines
are not on it, and no setting changes that. It sends nothing to the internet. The VIN and serial numbers stay out of a report
unless you choose otherwise.

## What it does not do

- Most cars offer only some of the values. On a recorded V90 of 2017, oil temperature, requested boost and the particulate filter's
  values were missing. The app then says "Not supported" and never shows an estimate in their place.
- Not read, because no public source says how: injector corrections, cylinder balance, soot and ash in grams, oil quality, battery health
  in percent, and how busy the car's networks are.
- A maker's own fault codes are shown as they are. Their meaning is not public.
- While the car moves the app is locked; recording goes on. It can only know this if the car reports its speed.
- It cannot see what happens while the head unit is off, such as current drawn overnight.

## Build

Python 3.9 or later and `pip install ziglang`.

```sh
python build.py host             # the service as a Windows program
python tools/preview.py          # the app in a window on the PC (pip install PySide6-Essentials)
python tests/run.py              # every test; the ones with screens need PySide6 as well
python build.py package          # build/pkg, the app folder for the unit
python build.py repo <folder>    # puts it into a Homebrew repository; needs SPAppstore next to this folder
```

For an update raise `Version` and `VersionName` in `app.conf`.

| Folder | |
|---|---|
| `core/` | the service in C: links to the car, scans, sessions, reports, and a web API on the unit itself |
| `view/`, `qml/` | the program that draws, and the screens |
| `ihu/` | toolchain and headers for the unit |
| `content/` | titles of the codes and the general advice |
| `tests/` | simulated adapters, gateways and cars, and tests that tap the real screens |

## Licence

[PolyForm Noncommercial 1.0.0](LICENSE.md). Parts by others: [THIRD-PARTY.md](THIRD-PARTY.md). Where the facts about the car come from:
[docs/sources.md](docs/sources.md).

This project is not affiliated with Volvo.
