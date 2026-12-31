# Wayline on Google’s Desktop Head Unit

Use [Drive.md](Drive.md) for the current 0.84 phone and 0.5.11 car build. The bench replay below is a separate developer tool. The earlier captures and filenames refer to past USB tests. No SIM application is included in the parked kit. The current native fixture waits for automatic local readings before separately enabling sharing with the simulated receiver.

This is the USB replay for the BMW i3 layout. The Pixel runs a separate Android Auto navigation app. It uses Wayline’s map, vehicle marker and charge planner. Android Auto supplies the turn card, ETA, controls, menus and multi-app layout. The phone overlay used with Google Maps stays on the phone. Native NBT remains a separate app.

[Browse the earlier 0.77 host captures](../previews/dhu/index.html) or open `release/dhu/Wayline-i3-screens.html` offline. The gallery supports the left and right arrow keys. Each split-screen image is a crop of the Wayline pane. The final gallery page is from the Linux native build.

## Run on this PC

1. Plug the test phone into USB. Leave USB debugging authorised for this PC and enable Android Auto’s developer head unit server. Google's [Desktop Head Unit instructions](https://developer.android.com/training/cars/testing/dhu) cover the initial setup. No car or OBD adapter is involved.
2. Double-click **Start Wayline SIM.cmd** from the checkout. It starts the native WSL replay, a local USB bridge and the Desktop Head Unit. It opens the installed **Wayline SIM** app. If missing, it installs the separate SIM debug APK. To deliberately update that APK from this checkout run `./tools/dhu/replay.ps1 -Install` in PowerShell.
3. In the Desktop Head Unit, select **Wayline SIM**. If Android Auto shows two apps, select Wayline’s blue W in the dock to expand it. The dock and notifications are controlled by the phone. Check the highlight before pressing, as an incoming notification can take focus.
4. When finished, double-click **Stop Wayline SIM.cmd**. This asks the local workers to stop and ends only the test app on the USB phone. Stop the Android Auto head unit server on the handset when done. The local workers also expire independently after just under two hours. Restart the launcher to renew the session.

If the head unit waits for the phone, check that `adb devices -l` lists a single authorised USB device and restart the head unit server from Android Auto developer settings. Relaunch the Windows shortcut. If Wayline alone reports no battery link, choose **25%** on the test controller and inspect `python tools/dhu/bridge.py status` and the latest WSL logs in `build/dhu/live`. The PC and phone clocks must be within 15 seconds.

## Rotary controls

The test uses right-hand-drive mode with rotary input. Touch and touchpad input are off. These are [Google’s DHU key bindings](https://developer.android.com/training/cars/testing/dhu). The mapping from a physical iDrive wheel to Android Auto depends on the receiver.

| iDrive action | DHU key | Effect |
| --- | --- | --- |
| Turn anticlockwise or clockwise | **1** or **2** | Wake the strip and move the highlight |
| Push the knob | **Enter** | Select the outlined action or row |
| Nudge | **Arrow keys** | Shift focus between the dock, map, heading and list |
| Back | **Backspace** | Return one level when the Wayline pane has focus |

When the dock has focus on the right, nudge left into the app. The first rotation may simply wake the controls. Use the outline instead of counting detents. In the test, pressing the highlighted battery icon opened the four-row menu. Rotation selected **Energy and efficiency**. Its highlight stayed in place through a 67.3% to 25% feed change. Back returned to guidance. A crosshair in a detail heading returns directly to follow mode.

| Guidance control | Navigation |
| --- | --- |
| Lightning bolt | Browse route chargers, check a site, then choose Add stop. Next chargers advances by three entries in map panels. Older full-screen hosts use up to four. The filter menu includes reachable sites, reported free connectors, power and favourites. |
| Battery | Driving range, Energy and efficiency, Battery pack and tyres, Charging. The stationary pack page has a Tyres button. The charge graph needs a confirmed stationary charge. |
| Three lines | Trip overview, Battery, Find chargers nearby and Navigation options. Use the top icons for search and sound. Choose Navigation → Map display → Map marker to switch between the illustrated i3 and arrow. |
| Cross | Confirm ending guidance, or cancel. |

## What to test

**Wayline SIM** on the phone is a replay controller. Its shortcuts are optional for app navigation. They change the test position, sensor input or selected page without opening other phone apps. Use **Restart trip** to reset an edited route.

- **25% → A40 → Map** gives a 54-mile London to Oxford trip. In the charger list, Denham is the proposed first stop. The replay predicted 17% at the site and 20 minutes to 55%. Adding the stop changed the displayed trip from 1 h 3 min to 1 h 21 min with 15% predicted at Oxford. The replay includes 11 synthetic route sites. **Full site** and **No status** exercise different operator reports. Nearby search uses the bundled directory and a simulated origin.
- **67.3% → Exit → Arrow** shows lane arrows, the next turn, current road, position and remaining range. The arrow is the default. **Blue i3** selects the high-angle illustrated car in 2D or perspective. **Drive** advances along the recorded route. **Hold** pauses the simulated position. Only **Charging** asserts a stationary vehicle.
- **Charging** starts a synthetic session from 67.3% with a ramp, plateau and taper. Wait about 15–25 seconds for stationary charge confirmation and multiple power samples. Choose **Battery → Charging** or **Session**. The graph plots measured pack power from the replay, including gaps. Thermal and voltage data appear only when present. The fixture stops delivering power at 80%. Switch to another battery profile to reset the fixture.
- **No link** removes the vehicle readings. Navigation continues and stale range, arrival charge and charger forecasts disappear. Return to **25%** or **67.3%** and allow the next few sensor polls.

The synthetic i3 profile uses 37.9 kWh nominal, 90% assumed health, 34.11 kWh usable, 3.7 mi/kWh and a 12% reserve. These are test settings. BMW range is a separate simulated sensor value. The Wayline range calculation multiplies the profile’s usable energy by efficiency and subtracts the reserve for the distance-to-reserve figure. The route estimate uses the trip model and selected stops. A displayed GPS speed is separate from a posted limit. The replay has no live speed limit data, traffic or operator service.

## Two apps and the map

The DHU profile uses a 1920 × 1080 stream with 480 × 540 total margins. The active area is 1440 × 540. Wayline received a hardware-accelerated 1336 × 516 map surface on the Pixel 7 Pro. Android Auto reported the following unobstructed areas in this run.

| Host layout | Visible map area | Result |
| --- | --- | --- |
| Expanded guidance | 888 × 492 | Full guidance, current road, battery, range and reserve or next charger |
| Map alongside another app | 506 × 492 | Same guidance with a narrower map. The available area shrank to 430 × 416 when controls appeared. |
| Small map alongside launcher | 438 × 300 | The host omitted the extra ETA line. A compact strip retained battery, range and predicted arrival or a charge warning. |

The renderer consumes the host's [visible and stable map rectangles](https://developer.android.com/training/cars/apps/library/draw-maps). It reserves space for host UI and adapts to changes. The layout does not depend on a hard-coded fraction. Android Auto owns which apps appear side by side. A media app can share the dashboard with Wayline. A switch to another navigator hands over active guidance. Wayline cannot place this panel over Google Maps in Android Auto. BMW’s own iDrive split screen is separate.

## Historical USB build boundaries

| Local file in release/dhu | Intended use |
| --- | --- |
| Wayline-0.78-SIM-debug.apk | Installed bench controller and replay service, package `dev.wayline.dhu`. Fixed route, no phone location, no Bluetooth, no Google Maps handoff. |
| Wayline-0.78-Auto-rotary-debug.apk | Separate regular development build, package `dev.wayline.autopreview`. Contains the phone screens and the same projected UI. Requires normal permissions, destination selection and a paired head-unit feed for real readings. |
| Wayline-i3-screens.html | Standalone local gallery. No active phone connection. |

The USB setup uses WSL, Xvfb, xdotool and the compiled Linux `build/wayline` service. Synthetic SME and DSC responses and BMW sensor updates enter that service. The worker exports its EV1 and TY1 Companion records after the native viewer closes. A loopback endpoint on port 42751 carries the test records to the Pixel over ADB reverse. Android Auto uses a separate ephemeral forward to the phone on port 5277. The launcher installs no firmware and changes no car settings.

To rebuild the SIM, run `python tools/dhu/prepare.py` and build `:app:assembleDebug` in `build/dhu/sim` with Android SDK 35, Gradle 8.9 and JDK 21. The script copies the regular project into an isolated build directory and checks each simulation substitution. The Windows launcher looks for Google's SDK tool under `build/dhu/google-2.1/desktop-head-unit.exe`. Use [Google's DHU installation instructions](https://developer.android.com/training/cars/testing/dhu) for the tool and its adjacent files. Run `node tools/dhu/gallery.cjs` to refresh the standalone gallery from the selected captures.

The regular project passed 56 Android tests with the UK map fixture, including AndroidX action delegates, feed loss, charge planning, split layout bounds and graph samples. The separate SIM layout test passed at two widths. Lint in the regular app recorded one warning about the exported CarAppService. The app validates Android Auto hosts using the AndroidX HostValidator and its certificate allowlist. Both APKs are development builds. [Testing on real vehicles](https://developer.android.com/training/cars/testing#test-real-vehicles) has separate distribution requirements.

This bench uses a local transport in place of the signed Manager connection. It demonstrates the Linux data path and Android Auto projection on a phone. Actual vehicle data, physical controller mapping, simultaneous receiver and Manager operation, QNX behaviour and public-road use remain unverified. The full Android app still provides the phone-only trip setup, comparison, history and overlay. The native iDrive preview and marker details are described in [Navigation marker](NavigationMarker.md).
