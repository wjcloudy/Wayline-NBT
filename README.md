# Wayline · BMW i3 · NBT EVO

**0.5.3 · Parked developer preview.** Native ARMv7 app for NBT Manager, Linux desktop simulator and a separate Android Auto navigation app for the phone. Designed for the dark blue 120 Ah i3, a 1440 × 540 display and the physical iDrive dial. The build also adapts to 960 × 540.

For a parked test with bridge 1.26, use **Wayline-i3-0.5.3-Auto-0.78-Parked.zip** from the [private release](https://github.com/wjcloudy/Wayline-NBT/releases/tag/v0.5.3). Extract and open **START.html**. Full, the public key and the live phone APK are together. Download the UK map separately. Use Core on bridge 1.23.

**The arrow is the default on both maps.** Both offer the same high-angle, dark blue i3 as an alternative. In Journey or Overview press **OPTION → Map marker**, press the controller, turn to **BMW i3** or **Arrow**, then press to save. BACK cancels an edit. An existing saved choice is respected. Without reliable heading the north-up map uses a position dot.

[First real-data test](docs/ParkedTest.md) · [Earlier Android Auto screens from a Pixel](previews/dhu/index.html) · [Controller and data sources](docs/Receiver.md) · [Google Maps and the battery panel](docs/Hybrid.md)

[![Arrow marker in 3D Journey and suggested lane](previews/lanes.png)](previews/index.html#lanes)

[Compare the two markers](previews/index.html#lanes) · [Charging](previews/charging.png) · [Rotary postcode entry](previews/keyboard.png) · [Vehicle](previews/side.png) · [Tests](release/results.txt)

## Use the head unit as the battery source

[Try the offline charger finder](previews/auto/index.html) · Compare a 25% and a 67.3% start, add a stop and test a lost battery feed. The walkthrough uses simulated telemetry and AndroidX template output.

**[Wayline Auto 0.78](docs/AndroidAuto.md)** adds Android Auto navigation alongside the native app. Use Full when Manager and the car allow it. Start **Diagnostics** and **Send car data** in native Wayline while parked. Pair Wayline Auto separately and enable **Read from iDrive**. Leave **Phone battery** off. This setup requires no phone OBD reader. A real i3, the selected wireless receiver and the service permissions still need testing together.

- Android Auto provides search, voice or host input where available, dark vector maps, lane guidance, traffic and charger planning. Use the existing Android Auto receiver and a trusted app install. The SDK desktop demo cannot project Android Auto.
- SME is preferred. If only BMW’s generic CDS percentage appears, compare it with the dashboard at several levels. Confirm **BMW CDS level** separately on NBT and **Verify BMW CDS percentage** on Android only if it matches. Until then Wayline excludes it from forecasts. Directions and charger locations remain available.
- While parked, the projected Battery menu can monitor charging and tyres without starting a trip. It needs a current vehicle feed, precise location and a fresh stopped GPS speed. The head unit shows the time left on the two-hour sharing session.
- Check the [planned charging example](previews/charge-plan.png) against the [same saved route](previews/saved-plan.png). Native Wayline stops crediting the charge and dwell after 15 minutes without an update. A received phone energy profile already contains its temperature adjustment.
- The dedicated phone edition and source archive are separate from the desktop kit. See the [Android Auto setup and test guide](docs/AndroidAuto.md) before trying the signed NBT kit.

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

Open **Settings → How to use** for the six-page controller guide. Turn once backwards from Diagnostics for the shortcut. These controls require no touchscreen. Keep the car parked when using third-party apps.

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

- **Wayline-EVO-0.5.3-Core.zip** for older Manager 0.43.0 with bridge 1.23. Includes standard iDrive signals. Check the meaning of any reported battery percentage on the car.
- **Wayline-EVO-0.5.3.zip** for bridge 1.26 as tested with Manager 0.57.2 and [stable 0.57.4](https://github.com/NBTFoundry/manager/releases/tag/v0.57.4). Adds the option of direct SME battery and DSC tyre requests, subject to permissions and vehicle support.

Choose one. They share the same app identity and signing key. Core uses sequence 11, Full uses 12. Both have the marker setting, map, dial and phone controls. Neither requires changing the Manager version just to use the arrow.

## Installation and reference

1. Open the [installation guide](release/START.html) and read the [rollback and verification notes](release/INSTALL.txt) before trusting a developer key. Use only with a compatible NBT Manager. No BMW firmware ships here.
2. Follow [the phone and controller guide](docs/Setup.md) to pair, change the marker, send a route and check vehicle readings.
3. Import the [offline map files](docs/Maps.md) separately. The desktop kit contains a small example area. New route calculation needs the phone.
4. For [rebuilding and testing](docs/Testing.md), including the actual firmware simulator, use the pinned SDK, Manager and toolchain versions. See [compatibility and remaining checks](docs/Compatibility.md) and [artwork](docs/Artwork.md).

The signed module has passed package verification and an ARM Linux runner check. A real QNX session, the car's signals and GPU, background lifetime and a physical Android link still require testing. This independent project has no BMW endorsement. Use BMW instruments and established navigation for driving.

## Credits

© [OpenStreetMap contributors](https://www.openstreetmap.org/copyright), ODbL. GB postcode data from OS Code-Point Open. See [Maps.md](docs/Maps.md) for all map credits. The i3 illustrations were generated for this project. SDK source and licences are referenced in [Testing.md](docs/Testing.md) and included licence notices. BMW and iDrive are trademarks of BMW AG.
