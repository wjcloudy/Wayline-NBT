# Wayline 0.4.0 for BMW i3 · NBT EVO

A 1440 × 540 native NBTFoundry developer app and Linux simulator build. The interface uses a dark glass finish, blue focus highlights and a horizontal tab bar. It is an independent interpretation of iDrive styling. Use only while parked.

![Vehicle display using test readings](previews/vehicle.png)

The values above were supplied by the desktop test fixture. No vehicle was connected.

## Selected layouts

Every page uses the Panoramic top bar and panel finish. The Vehicle profile keeps the original aspect ratio, with both wheels on one baseline. Select a page to open its native desktop capture.

| Page | Main view | Readings |
| --- | --- | --- |
| [Vehicle](previews/vehicle.png) | Panoramic | Hybrid |
| [Overview](previews/overview.png) | Hybrid | QuickSelect |
| [Journey](previews/journey.png) | Hybrid | Hybrid |
| [Battery](previews/battery.png) | Hybrid | Hybrid |
| [Charging](previews/charging.png) | QuickSelect | Hybrid |
| [Energy plan](previews/plan.png) | Hybrid | Hybrid |
| [Settings](previews/options.png) | Hybrid | Hybrid |

## On the car

See [INSTALL.txt](release/INSTALL.txt) in the install kit for the key fingerprint and installation steps. A paired, compatible NBT Manager is required. The signed ARMv7 module targets nbt_6.5_armv7 and requests bridge 1.10 with show, controller and runner. Status, files and car-data are optional. No QNX firmware image or head unit was used in testing.

**Vehicle information** opens first on the head unit. It asks iDrive for electric range, odometer, reported charge and inside and outside temperatures. Distances assume kilometres at the source and display miles. Availability, units and the meaning of sensors.SOCBatteryHybrid require confirmation on your i3. Compare with the cluster before trusting any value. Data that is invalid, missing or unchanged in sequence for 60 seconds shows as unavailable. An infrequently updated field can time out even while parked. There are no vehicle commands, diagnostic writes or external network requests.

**Overview, Journey, Battery and Energy plan** share a simulation. The demo clock starts at 09:36 and advances with playback. **Charging** opens an independent DC session during Motorway or Winter and holds the driving simulation until you return. Choose DC charging under Settings to share the charging session across the demo pages. These screens use no live telemetry. The offline map shows Wayline's existing London to Oxford sample. Place labels are approximate. The app does not provide route search, live traffic, UK-wide maps, Android Auto or turn-by-turn navigation.

![Journey preview](previews/journey.png)

## Try a phone update while parked

![Demo with an imported M40 map and a manually entered delay](previews/traffic.png)

The [Files bridge](https://github.com/NBTFoundry/manager/blob/main/docs/files-bridge.md) lets the phone or a USB import store files on the head unit. Wayline requests read access only. The app already contains a fallback map. Use the optional files from the install ZIP to test updates.

1. Send **m40.wlmap** using Wayline's Files page in NBT Manager. Keep the exact lower-case filename. Reopen Wayline and turn to Journey. Look for **M40 pack**. This pack demonstrates replacement of the fixed map, with the same map as the fallback.
2. Open **traffic.html** in a browser on the phone or computer. Enter one test delay and save **m40.wltraf**. Send it through the same Files page, replacing the previous file. The HTML helper stays on the phone or PC.
3. Journey checks for a new delay every three seconds. Look for an amber section with the delay and observation time in UTC. This overlay leaves the demo trip time unchanged. A snapshot disappears once passed or after 15 minutes. Misaligned clocks can cause immediate rejection.
4. Remove the map from the Files page and restart to return to the built-in layer. Only import map packs from a trusted source. The app checks format and length, not the truth of a report or the contents of an image.

In WSL after building, copy build/m40.wlmap into a new temporary directory. Run `python3 tools/traffic.py 12 24 17` to create a sample report in the current folder and move it beside the map. Launch with `NBT_FILES_DIR=/path/to/that/directory bash run.sh`.

### Scope of this prototype

The head unit keeps a 920 × 540 rendered M40 layer with the fixed Wayline route. It does not contain a routable UK map. Only that extent and projection are supported. The map begins with WLM40V02 followed by 993,600 bytes of little-endian RGB565 pixels. Wayline draws attribution separately. It also accepts the older 672 × 363 WLM40V01 format with 975,744 bytes of BGRX pixels. The report starts with WLT40V01 followed by four little-endian unsigned 32-bit integers representing observation time in Unix seconds, start and end in hundredths of a mile along the route and extra minutes. See tools/traffic.py. This build limits each import to 1 MiB and total storage to 4 MiB.

An automated version would need a phone-side service to retrieve licensed traffic, match it to the active route and transfer fresh observations via an authenticated integration. NBT Manager's [companion bridge](https://github.com/NBTFoundry/manager/blob/main/docs/companion-bridge.md) supplies phone controls. It does not run arbitrary Wayline phone code. For nationwide offline use, split licensed vector maps into regional packs with an index, stream visible tiles and keep the routing graph separate. Check actual free storage on the car before choosing a quota. These are future features.

## Controls

| iDrive | Desktop | Action |
| --- | --- | --- |
| Rotate | Left / Right | Switch views, move through settings or adjust a value |
| Press | Enter / Space | Open settings from Vehicle, select or finish editing a setting, pause or resume the demo |
| OPTION | O | Open or close settings |
| BACK | Backspace | Leave editing, return from settings, go to Vehicle or exit from Vehicle |
| Tilt up / down | Up / Down | Change the demo reserve or move through settings |

Rotate through Vehicle, Overview, Journey, Battery, Charging and Energy plan. The tab bar shows three at a time. In Settings, select Route to return to the fixed London to Oxford demo. Restart demo restarts the active simulation and closes Settings.

Desktop shortcuts include Tab to cycle demo scenarios, R to restart a demo and Esc to quit. In Settings, choose Motorway, Winter, DC charging or Signal lost. Set the reserve from 5 to 40 percent and playback to 1×, 10× or 30×.

The simulated trip covers 54.24 miles at 54 mph. The model assumes 37.9 kWh when new, 90% health, 3.7 mi/kWh and 12% reserve by default. Winter starts at 61% with 3.0 mi/kWh. DC charging uses a constant 43 kW from 24% to 80%. Regeneration and charging use positive power. Estimates are illustrative and ignore real charging taper.

## Run on WSL or Linux

Extract `Wayline-0.4.0-Desktop-Source.zip` and double-click **Launch Wayline.cmd** on the configured WSLg machine. Alternatively, run `bash run.sh` from the extracted directory. To review all seven screens without launching WSL, open `previews/index.html` in the extracted folder or local checkout. The bundled x86-64 executable uses X11 and software OpenGL ES. It starts on Journey with no car attached. If an extractor drops execute permissions, run `chmod +x build/wayline`.

## Build and test

Use a directory without spaces. The tested system was Ubuntu 26.04 on WSL2. The desktop needs git, ca-certificates, make, g++, libx11-dev, libegl-dev, libgles-dev, libgl1-mesa-dri, python3, python3-pil, python3-numpy, fonts-lato, xvfb, xauth and xdotool. For the EVO module and packaging also install openssl, libssl-dev, zstd, libzstd-dev and python3-zstandard.

```sh
bash tools/sdk.sh
make test
bash run.sh
```

The fixed visual layers are included under assets/. To regenerate them after changing the i3 artwork or map, use Node.js with Playwright and Edge and run `node tools/render.cjs` from the repository root. Set PW to an alternate Playwright module path or BROWSER_CHANNEL to another installed Chromium channel if needed. Then run `make test` to rebuild the resources and desktop previews.

The setup scripts fetch pinned public dependencies on first use. To build the EVO module and check the original package, place the .nbt from the install kit under release/ and run the following.

```sh
bash tools/evo.sh
make verify
```

For updates, increment VER and SEQ in the Makefile, then run `make package` with the original private signing key available at `~/.nbt/wayline-key.pem` in WSL or specify `KEY=/secure/path/to/key.pem`. The matching public key is in release/. Keep a secure backup of the original private key. Never ship it. If changing keys, export a matching public key and recheck the fingerprint before trusting it on the car. Refresh the installation notes and package digest before running `python3 tools/package.py`.

The [test record](release/results.txt) includes 4,004 simulation samples, invalid inputs, expiry and reconnection, headless startup, controller datagrams, keyboard events, heartbeat, Xvfb screenshots, bridge fixtures, the module checker and signed package verification. For the optional 300-case Android comparison, set WAYLINE to the original Android checkout and use a JDK after make test.

```sh
javac -d build "$WAYLINE/app/src/main/java/dev/wayline/Energy.java" tests/Parity.java
java -cp build dev.wayline.Parity
```

## Credits and sources

- Wayline Android energy calculations and offline example data. The Android checkout is unchanged. The dark blue i3 illustration was generated for this preview.
- Map data © [OpenStreetMap contributors](https://www.openstreetmap.org/copyright), ODbL.
- [Unmodified SDK](https://github.com/NBTFoundry/sdk/tree/cc79fbdf0afd2ec16b7bcc3ea38d1556feef0e24), [Manager packaging tools](https://github.com/NBTFoundry/manager/tree/107cb9595957fd72d36453b900face69227aedc1) and [toolchain](https://github.com/NBTFoundry/toolchains/releases/tag/v1.6.0).
- See assets/NBTFoundry-NOTICE.txt, assets/MPL-2.0.txt, assets/Lato.txt and the enclosed toolchain licences. BMW and iDrive are trademarks of BMW AG. This project is independent of BMW and NBTFoundry.
