# Where the facts come from

Nothing here comes from Volvo's own diagnostic documents. Each fact the app relies on is public, and most of it was recorded on
cars other than yours. None of it has been confirmed on a car with this app yet.

| What | Source | How sure |
|---|---|---|
| Standard live values, readiness, freeze frames, codes (services 01, 02, 03, 07, 09, 0A) | SAE J1979, as described by [OBDb's SAEJ1979 set](https://github.com/OBDb/SAEJ1979) | A standard. Which values a car offers is asked of the car. |
| Which standard values a V90 of 2017 offers | [recordings in OBDb/Volvo-V90](https://github.com/OBDb/Volvo-V90/blob/HEAD/tests/test_cases/2017/command_support.yaml) | One car. No oil temperature, no requested boost and no particulate filter values were among them. |
| Volvo's own identifiers: battery, gearbox, brakes and others | OBDb's Volvo repositories. Taken only where recordings of at least six cars of this platform, 2017 to 2022, gave believable values. | Recorded, not confirmed by Volvo |
| Addresses of the modules | OBDb; [polestar-diag](https://github.com/martti/polestar-diag) (facts only, no code); [wican-fw's XC60 profile](https://github.com/meatpiHQ/wican-fw/blob/HEAD/vehicle_profiles/volvo/xc60.json); [sls13n's vcm-simulator](https://github.com/sls13n/vcm-simulator); [a public list of the modules](https://forums.spaycetech.com/showthread.php?tid=647); [notes on the EX30](https://github.com/ifmeidan/ex-30-driver-display/blob/HEAD/ex30-companion-runner/docs/pid_map.md) for comparison | Several agree. The module page names where each address is from. |
| How fault codes, snapshots and part numbers are read (services 19 and 22) | ISO 14229, by its public descriptions | A standard. What a snapshot holds is the maker's own layout, so it is shown as it came. |
| Titles of standardised codes | [OBDex](https://github.com/foerbsnavi/OBDex) | Close to the SAE wording. A maker's own codes have no public titles: the app says so and does not guess. |
| Causes, checks and "values to watch" | written for this project (`tools/make-guide.py`, version in the file) | General knowledge, no Volvo procedure and no Volvo limits |
| Commands of the adapter | [ELM327 data sheet 2.2](https://www.elmelectronics.com/wp-content/uploads/2017/01/ELM327DS.pdf) | Many cheap adapters are copies that lack some commands. The app checks what they answer. |
| Diagnostics over IP | ISO 13400, by [python-doipclient's description](https://python-doipclient.readthedocs.io/en/latest/automotive_ethernet.html) | Tried against a simulator. [One report](https://github.com/jacobschaer/python-doipclient/issues/2) has it working on an SPA car, from the OBD socket, with the tester address used here. The two forms of the opening request are from the standard and from [polestar-diag's recordings](https://github.com/martti/polestar-diag) of a Polestar 2. |
| The connectivity module (VCM) is wired to the head unit, at 198.18.32.1 | SPAppstore's log from a car (`docs/network-requirements.md` there); [vcm-simulator](https://github.com/sls13n/vcm-simulator) | Seen on a car |
| The VCM answers diagnostics on that wire | nobody has published a try | **Not known.** The app's check finds out |
| Devices in the OBD socket can cause warnings and codes | Volvo's bulletin TJ 36559: [NHTSA MC-10130194](https://static.nhtsa.gov/odi/tsbs/2017/MC-10130194-9999.pdf), [MC-10157856](https://static.nhtsa.gov/odi/tsbs/2018/MC-10157856-9999.pdf) | Volvo |
| The head unit itself | [Homebrew / SPAppstore](https://github.com/aaayd/SPAppstore), [sensus-ihu](https://github.com/sls13n/sensus-ihu) | Homebrew runs on cars |

## Limits the app uses

"Normal", "Look at this" and the like on a live value come from general limits in `qml/Health.js`, for example 12.4 to 15.2 V with the
engine running. They are this project's, not Volvo's, and the page of the value says so. Trends compare the car with its own past.
