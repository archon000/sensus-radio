# How it works

Two programs, as in Homebrew (SPAppstore), whose shell this is:

| | |
|---|---|
| `SensusWeather.exe` (`view/`) | shows `qml/main.qml` with the unit's own Qt 5.1 and talks to the unit: where on the screen the app may draw, the network permit, the car's units and position, the tile |
| `SensusWeatherService.exe` (`core/`) | plain C without a C library: places, settings, forecasts, HTTPS with BearSSL. Its address for the screen is `127.0.0.1:47130` (`core/api.c` lists the requests) |

They share two small blocks of memory: `core/net/permit.h` (the network) and `core/link.h` (position, units, tile).

## The two sizes

`main.qml` gets the place from the unit. Layout state 3 is the place on the home screen, 748×576, of which the unit's banner covers the top 179 pixels: `Half.qml` fills the 748×397 that are left and never scrolls. State 4 is full screen, 748×856: `Full.qml`. Full screen is only asked for by the button. Every page works in both.

## The forecast

* Everything comes from Open-Meteo in one request of about 17 kB (`FORECAST` in `core/weather.c`), always metric and in Unix time; the screens convert. Air quality is a second request, at most once an hour, and nobody is told when it fails.
* Fetched every 15 minutes while the app is seen, every hour while only the tile shows it, never before the user has said yes. After a failure again after 5, 15, 30, 60 and then every 180 seconds.
* Kept on the disk as it came. Without a connection the last one is shown with its age, and "now" is then taken from what it foretold for this hour.
* `qml/Wx.js` turns it into what the screens show, and picks the one line under the weather (ice, fog, gusts, when rain starts or stops).

## Getting out of the unit

As Homebrew does it, which works in a car (its `docs/network-requirements.md`), with its code: `core/net/`, `core/platform/{sockets,firewall_ihu,route_ihu}.c`, `view/network.cpp` and `view/permit_view.h` differ from it only in names and texts, the User-Agent, and one function that asks if the screen is there.

1. Once the user has said yes, the service adds the hard permits for TCP 443 and UDP 53, and again at every start.
2. For every job (forecast, air quality, overview, search) the service asks the screen, which registers the host with `QVICIFStreamCore`.
3. The service looks the host up, tries each address with an unbound socket, and does TLS 1.2 itself.
4. After the job the host is given back. 0.1.0 kept it, and would not have asked again if the unit had taken it away.

Different from Homebrew: nothing is tried while the screen is not running, as nobody could register the host. The hosts are `api.`, `air-quality-api.` and `geocoding-api.open-meteo.com`; a car has only been seen to let out `raw.githubusercontent.com`.

`tests/test_service.py permit` runs the service against the stand-in for the unit's framework that Homebrew is tested with.

## Places

`content/places.tsv` has the 64,800 places with 5,000 people or more, searched without a connection. The search on the internet is for smaller ones and only runs when it is pressed.

## What was read out of the unit's files and not tried in a car

All of it in `view/unit.cpp`, from the 3.2's `QtVictoriaIF.dll`, `QtArbiter.exe`, `Telematics.exe` and `Browser.exe`:

* **Position:** `QVICIFLocation`: `Initialize`, `SetOnEventCallback`, `RequestGNSSData(true)`. The callback gets 24 bytes by value: longitude, latitude (thousandths of an arcsecond), then altitude, date and time. `Telematics.exe` makes the two from a 32-bit angle with the factor 360·3600·1000/2³², which gives the unit; which of them is the latitude follows from the names `Browser.exe` hands them on under. If the car shows a wrong place, look here first.
* **Units:** `QVICIFLocale`: temperature 0 °C, 1 °F; clock 0 24 h, 1 12 h; speed 0 km/h, 1 mph.
* **The tile** is described to the unit again whenever its text changes. Homebrew does the same call, but only when its place changes.

If any of it is missing on a unit, the app has places to search for and settings of its own.

## Logs

`view.log` and `weather.log` in `\HDD3\Qt\0x000000D3\data`. A USB stick with a folder `Weather-logs` gets a copy when the app starts and half a minute later. The position of the car is in neither.
