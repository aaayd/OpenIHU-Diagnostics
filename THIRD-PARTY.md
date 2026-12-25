# Whose work this is

`LICENSE.md` covers this project's own code. These parts keep their own licences.

| Part | By | Licence |
|---|---|---|
| `core/diag/volvo_signals.inc` | Vehicle signal definitions from the [OBDb](https://github.com/OBDb), by OBDb contributors. A selection, put into this app's form. | [CC BY-SA 4.0](https://creativecommons.org/licenses/by-sa/4.0/), and so is this file |
| `content/dtc.tsv` | [OBDex](https://github.com/foerbsnavi/OBDex), generic titles, put into another form by `tools/make-dtc.py` | CC0 1.0, `licenses/obdex.txt` |
| `qml/icons/`, `assets/` | drawn by `tools/make-icons.py` from Google's [Material Icons](https://github.com/google/material-design-icons) | Apache 2.0, `licenses/material-icons.txt` |
| `ihu/openihu/` | [OpenIHU](https://github.com/x119/OpenIHU) (X119) | MIT, `licenses/openihu.txt` |
| start-up, HMI, network permit and toolchain code in `view/`, `core/` and `ihu/` | [Homebrew / SPAppstore](https://github.com/aaayd/SPAppstore); the HMI sequence follows sls13n's [sensus-sdk](https://github.com/sls13n/sensus-sdk) | PolyForm Noncommercial 1.0.0, as this project |

The general advice about fault codes (`content/guide.json`) was written for this project. It is not from Volvo.

[docs/sources.md](docs/sources.md) says where the facts about the vehicle come from.
