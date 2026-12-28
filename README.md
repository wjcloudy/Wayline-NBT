# Wayline · BMW i3 · NBT EVO

**0.5.0 · Parked developer preview.** Native ARMv7 app for NBT Manager, Linux desktop simulator and a companion link in the separate Wayline Android 0.76 project. Designed for the dark blue 120 Ah i3, a 1440 × 540 display and the physical iDrive dial. The build also adapts to 960 × 540.

**Prefer an arrow?** From Journey or Overview press **OPTION → Map marker**, press the controller, turn to **Arrow**, then press to save. BACK cancels an edit. The setting follows the 3D map, north-up route and lane guidance, including the compact layout. The dark blue i3 is the default. With no reliable heading the north-up map shows a position dot.

[![Arrow marker in 3D Journey and suggested lane](previews/arrow.png)](previews/index.html#arrow)

[Compare the two markers](previews/index.html#lanes) · [Charging](previews/charging.png) · [Rotary postcode entry](previews/keyboard.png) · [Vehicle](previews/side.png) · [Tests](release/results.txt)

## Try it on the desktop

Extract the Desktop-Source ZIP on Windows and open **Launch Wayline.cmd** with WSLg available. From a Linux shell use the following commands in the extracted folder.

```sh
bash run.sh
bash run.sh --lane
bash run.sh --compact --lane
```

The desktop replays a London–Oxford route. **L** jumps to an exit with lane data. Use **O, Enter, →, Enter, Backspace** there to change the marker. Repeat to change it back. The launcher remembers this choice under `$XDG_CONFIG_HOME/wayline-nbt` or `~/.config/wayline-nbt`. Open `previews/index.html` directly for the offline gallery. **M** switches marker in the gallery and **C** switches width.

The car package starts on Vehicle, uses available inputs and leaves missing values blank. The replay and its example observations run only in the desktop build. Captures labelled READ ONLY use test signals in the desktop bridge harness. All timings, temperatures, positions and occupancy examples are for development.

## Use the dial

| iDrive | Desktop app | Action |
| --- | --- | --- |
| Turn / press | ← → / Enter | Browse pages, pick a row, commit a choice |
| Tilt up or down | ↑ ↓ | Change the current view or value |
| Tilt left or right | A / D | Delete or search during text entry. Right from the map opens Places |
| OPTION / BACK | O / Backspace | Settings / cancel or return |
| NAV / MAP / MEDIA | P / J / M | Places / Journey / Music |
| MENU | Escape | Leave Wayline |
| Replay only | Space / Tab / R / L | Pause / next scenario / restart / lane example |

Open **Settings → How to use** for a five-page controller guide. Turn once backwards from Diagnostics for the shortcut. These controls require no touchscreen. Keep the car parked when using third-party apps.

## What works

| Area | Behaviour |
| --- | --- |
| Journey and Overview | Native vector map, north up, perspective following, route progress, timed lane prompts, ETA and altitude or weather-aware energy sections when the phone supplies them |
| Places and Chargers | Circular selector, GB postcode prefix search, result pins, paired Android search, BMW destination when exposed, three stored routes, planned and nearby chargers |
| Vehicle, Tyres and Cabin | Four dark blue illustrations, reported range and charge, per-wheel pressure and temperature, climate readings and moving trip totals |
| Battery and Charging | Power over time, cell voltage spread, temperature extremes and mean, observed energy and estimated time to target |
| Efficiency and Energy plan | Temperature comparisons in four speed bands, energy forecast, reserve and planned stops |
| Music | Optional previous, play/pause and next requests to an Android player. Use the BMW audio source for sound |

## Which package fits?

- **Wayline-EVO-0.5.0-Core.zip** for Manager 0.43.0 with bridge 1.23. Includes standard iDrive signals and optional battery readings from the Android OBD reader.
- **Wayline-EVO-0.5.0.zip** for bridge 1.26 as in Manager 0.57.2 prerelease. Adds the option of direct SME battery and DSC tyre requests, subject to permissions and vehicle support.

Choose one. They share the same app identity and signing key. Core uses sequence 5, Full uses 6. Both have the marker setting, map, dial and phone controls. Neither requires changing the Manager version just to use the arrow.

## Installation and reference

1. Open the [installation guide](release/START.html) and read the [rollback and verification notes](release/INSTALL.txt) before trusting a developer key. Use only with a compatible NBT Manager. No BMW firmware ships here.
2. Follow [the phone and controller guide](docs/Setup.md) to pair, change the marker, send a route and check vehicle readings.
3. Import the [offline map files](docs/Maps.md) separately. The desktop kit contains a small example area. New route calculation needs the phone.
4. For [rebuilding and testing](docs/Testing.md), including the actual firmware simulator, use the pinned SDK, Manager and toolchain versions. See [compatibility and remaining checks](docs/Compatibility.md) and [artwork](docs/Artwork.md).

The signed module has passed package verification and an ARM Linux runner check. A real QNX session, the car's signals and GPU, background lifetime and a physical Android link still require testing. This independent project has no BMW endorsement. Use BMW instruments and established navigation for driving.

## Credits

© [OpenStreetMap contributors](https://www.openstreetmap.org/copyright), ODbL. GB postcode data from OS Code-Point Open. See [Maps.md](docs/Maps.md) for all map credits. The i3 illustrations were generated for this project. SDK source and licences are referenced in [Testing.md](docs/Testing.md) and included licence notices. BMW and iDrive are trademarks of BMW AG.
