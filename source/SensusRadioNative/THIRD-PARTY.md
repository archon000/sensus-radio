# Whose work this is

Sensus Radio is licensed under the GNU General Public License 3.0
(`licenses/GPL-3.0.txt`). The code below keeps its own notices and licenses.

`LICENSE.md` covers this project's own code. These parts keep their own licences.

| Part | By | Licence |
|---|---|---|
| The forecasts, air quality and the search on the internet (fetched while running, not in the package) | [Open-Meteo](https://open-meteo.com/), from the national weather services | [CC BY 4.0](https://creativecommons.org/licenses/by/4.0/); its free service is for non-commercial use |
| `qml/wx/`, `assets/` | [Meteocons](https://github.com/basmilius/meteocons) by Bas Milius, cropped and with lighter rain by `tools/make-icons.py` | MIT, `licenses/meteocons.txt` |
| `content/places.tsv` | [GeoNames](https://www.geonames.org/), a selection put into another form by `tools/make-places.py` | [CC BY 4.0](https://creativecommons.org/licenses/by/4.0/) |
| `qml/icons/` | Google's [Material Icons](https://github.com/google/material-design-icons) | Apache 2.0, `licenses/material-icons.txt` |
| `third_party/bearssl/` | [BearSSL](https://www.bearssl.org/) by Thomas Pornin | MIT, `licenses/bearssl.txt` |
| `content/cacert.pem` | Mozilla's list of certificate roots, as [certifi](https://github.com/certifi/python-certifi) has it | [MPL 2.0](https://www.mozilla.org/MPL/2.0/) |
| `ihu/openihu/` | [OpenIHU](https://github.com/x119/OpenIHU) (X119) | MIT, `licenses/openihu.txt` |
| `core/media/aac.c`, `aac.h`, `ts.c` and `ts.h` | Player for Plex 0.1.3-beta, from [SPAppstore-DevRepo](https://github.com/aaayd/SPAppstore-DevRepo); sound and media code from Android Auto+ | GPL 3.0 |
| `core/media/aac_tables.h` | [FFmpeg](https://ffmpeg.org)'s AAC decoder tables | LGPL 2.1 or later, `licenses/ffmpeg-lgpl-2.1.txt` |
| start-up, HMI, network and toolchain code in `view/`, `core/` and `ihu/` | [Homebrew / SPAppstore](https://github.com/aaayd/SPAppstore), relicensed by its author; the HMI sequence follows sls13n's [sensus-sdk](https://github.com/sls13n/sensus-sdk) | GPL 3.0 |
