<!-- wayline:hero:start -->

<a href="docs/screens/header.png"><img alt="Wayline beta for BMW i3 on NBT Manager, with the Android phone companion" src="docs/screens/header.png" width="1200"></a><br><a href="docs/screens/features.png"><img alt="Charging curve, efficiency by road speed and outside temperature, charger finder and Drive performance instruments" src="docs/screens/features.png" width="1200"></a>

*Simulated i3 data. Map © [OpenStreetMap contributors](https://www.openstreetmap.org/copyright).*

<!-- wayline:hero:end -->

# Wayline for BMW i3 · NBT EVO beta

> [!WARNING]
> **Beta software. Install and use at your own risk.** The car app runs inside [NBT Manager](https://github.com/NBTFoundry/manager) on a compatible NBT EVO head unit. It needs Bridge 1.26. Test while parked and keep a backup of your files.
>
> Readings may be missing or delayed. Range estimates, charger access and directions can be wrong. Use the vehicle’s own instruments, road signs and approved navigation. Do not run other diagnostic tools at the same time.

## Install Wayline on iDrive

1. **Download [wayline-0.5.14.nbt](https://github.com/wjcloudy/Wayline-NBT/releases/download/v0.5.14/wayline-0.5.14.nbt)** on the phone you use for NBT Manager. In Manager open **More → Downloads → Add file**, choose the file and check its version and permissions. For this developer build, verify the [public key](release/wayline-public.pem) against the [installation record](release/INSTALL.txt). The short fingerprint is `aac9 9184 8083 eb97`.
2. **Install in NBT Manager.** Update an existing installation from the same publisher in place to keep settings and learning. Allow **Car data** and **Diagnostics** for battery, tyre and speed readings. Allow **Service** to keep collecting when another app takes the screen. The service is included in the NBT file. Local readings need neither a phone connection nor an OBD adapter.
3. **Set up Wayline in the car.** In NBT Manager, highlight Wayline and briefly press **OPTION** to open its settings. Use the recommendations below. Then open Wayline itself to check the readings.

### Recommended NBT Manager settings

| Setting | Choose | What to expect |
| --- | --- | --- |
| Start with the car | **On** | Manager starts the service after boot. With Service allowed, your usual iDrive or Android Auto screen stays in front. |
| Background car readings | **On** | Keep monitoring and learning while Wayline is minimised. Switching this off limits collection to the open screen. |
| Start page | **Drive** | Show the instruments the first time you open Wayline. |
| When reopened | **resume** | Return to your last page while the same service is running. |
| Drive or Charging | **On** | Switch between driving and charging when the car changes state. |
| Music tab | **Off** | Use BMW radio or Android Auto music. Turn this on for Wayline’s optional phone player controls. |
| Route source | **auto** | Try the paired phone first. Install the matching offline map and routing file for directions without it. |

**Check the readings inside Wayline**

1. Open **OPTION → Car readings**. Leave it **On**. Wayline remembers if you turn it off. Readings start on a fresh BMW speed signal, including zero while parked. Check **OPTION → Data status** for the age of each reading and compare the battery and tyres with the car.
2. Open **Efficiency → OPTION → Learn and save**. Leave it **On**. If the prompt says **Press to pause learning**, it’s already on. Check for **Also records when minimised** in the right panel. Learning needs speed, battery power and outside temperature.
3. Leave **Send car data** **Off** for local use. Only switch it on to share readings with the phone.

**To switch apps**, press **MENU** for All pages and choose **Minimise**, or press **MENU** again. Manager can close a paused window after two minutes. The [separate service](https://github.com/NBTFoundry/manager/blob/v0.60.6/docs/service-bridge.md) keeps collecting while the head unit is awake and fresh readings arrive. Stopping the app in Manager stops the service too. Compare the sampled miles in **Efficiency → Training** before and after a trip.

[Quick start PDF](https://github.com/wjcloudy/Wayline-NBT/releases/download/v0.5.14/Wayline-Start.pdf) · [Compatibility](docs/Compatibility.md) · [Parked checks](docs/ParkedTest.md) · [Test record](release/results.txt)

### Optional phone link and offline maps

- Install [Wayline Auto 0.87](https://github.com/wjcloudy/Wayline-NBT/releases/download/v0.5.14/Wayline-Auto-0.87.apk) on Android. **Pair Wayline separately**, even if the Manager app is paired. [Scan the car QR code and confirm six digits](#1-pair-wayline-while-parked).
- Grant **Files** for [maps and directions](docs/Maps.md). Choose **Offline maps → Download a map instead**, select an area and tap **Send to iDrive**. To use a download from Drive, choose **Choose map files**. The [r2 packs](https://github.com/wjcloudy/Wayline-NBT/releases/tag/maps-20261231-r2) include terrain. Add the matching WLG for offline routing. **Install on this phone** updates Android separately.
- For **live readings on Android**, grant **Companion**, turn on **Send car data** in Wayline on iDrive, then select **Car link → Car readings → Read from iDrive** on the phone. All paired phones with Companion access can read the feed until you turn sharing off or end the service. To keep the phone widget updating when Android Auto closes Wayline’s session, enable **Keep widget live** on the phone. [Read the privacy guide](docs/Privacy.md).
- **Android Auto in the car** needs a [trusted install](docs/AndroidAuto.md#google-play-and-in-car-testing). The APK above is for the phone and desktop simulator. You can use the native dashboard, share readings and transfer maps without Android Auto.

[Both installers with instructions](https://github.com/wjcloudy/Wayline-NBT/releases/download/v0.5.14/Wayline-i3-0.5.14-Auto-0.87-Parked.zip) · [Release and checksums](https://github.com/wjcloudy/Wayline-NBT/releases/tag/v0.5.14) · [All settings](docs/Settings.md) · [Build and test status](https://github.com/wjcloudy/Wayline-NBT/actions/workflows/build.yml)

### Where each feature runs

| Goal | Install | What supplies the data |
|---|---|---|
| Battery, tyres, cabin, Drive and learning | One `.nbt` in Manager | Read-only Manager car data and diagnostics. No dongle or phone needed |
| Offline map and nearby chargers | Built-in UK, US and French CCS directories. Add the ZIP for local roads | Dated map and charge-site snapshots. The UK pack also includes GB postcode centres |
| Directions without a phone | Add the matching routing file as `uk.wlg` | BMW position and the local experimental route engine |
| Destination search, route transfer and map updates | The same Android APK used for Android Auto | Pair Wayline separately on car Wi-Fi. The phone supplies internet access |
| Android Auto navigation or an EV widget | Android APK plus a compatible receiver | Phone location and optionally shared BMW readings. Projection in the car needs a [trusted install](https://developer.android.com/training/cars/testing). Widget placement is up to the host |

<!-- wayline:guide:start -->

## Illustrated user guide

Open any screenshot to see it at full size. The examples use test data from the phone and iDrive simulators.

### 1. Pair Wayline while parked

**Already paired the NBT Manager app? Keep it paired. Wayline needs its own pairing as well.** It uses a separate key and one of [Manager’s four phone slots](https://github.com/NBTFoundry/manager/blob/main/PROTOCOL.md#L896-L904). You only need this for the phone link. Native BMW readings work without a phone.

On iDrive, open **NBT Manager → Settings → Pair a phone**. On Android, tap **Pair Wayline**. Use **Scan car QR code** on Android 10 or later to join the Wi-Fi, or connect manually. If wireless Android Auto already uses the car hotspot, keep that connection. Check the suggested network. Tap **Request code**. Compare all six digits, confirm on iDrive, then tap **Check confirmation** on the phone. Pairing leaves readings and automatic trip transfers off.

<a href="docs/screens/phone-start.png"><img alt="First launch on a phone without a paired car" src="docs/screens/phone-start.png" width="248"></a> <a href="docs/screens/phone-pair.png"><img alt="Match the pairing codes while parked" src="docs/screens/phone-pair.png" width="248"></a> <a href="docs/screens/phone-link.png"><img alt="Paired phone with sharing switched off" src="docs/screens/phone-link.png" width="248"></a>

### 2. See the car on your phone

On iDrive, choose **Wayline → Settings → Send car data**. On the phone, choose **Car link → Car readings → Read from iDrive**. Look for **Live** and compare the percentage with the car. All paired Manager phones with Companion access can read shared data. There’s no session timer. Stop sharing on iDrive or stop the service. Use **Keep widget live** for readings alongside another Android Auto app. Stale readings disappear. After a sustained disconnection, restart the widget link while parked.

<a href="docs/screens/phone-readings.png"><img alt="Phone controls for BMW readings" src="docs/screens/phone-readings.png" width="248"></a> <a href="docs/screens/phone-live.png"><img alt="Live battery power, battery temperatures, tyre pressures and temperatures" src="docs/screens/phone-live.png" width="248"></a> <a href="docs/screens/phone.png"><img alt="Live car readings on the phone planner" src="docs/screens/phone.png" width="248"></a>

### 3. Put a map on iDrive

On the phone, open **Offline maps → Choose map files**. In Drive or Files, pick the original regional ZIP and optionally its matching WLG for offline routing. Select both at once or pick the ZIP first and then **Choose different map files** for the WLG. The phone checks the files against the signed map list. You can do this at home. To download the area directly, choose **Download a map instead**. Neither method needs a GitHub account.

In the parked car, connect to its Wi-Fi and tap **Send to iDrive**. Review the area and space needed before confirming. Keep iDrive awake and the transfer page open. After about 15 seconds, check **Settings → Map files** on iDrive. **Install on this phone** updates Wayline on Android and Android Auto separately. See [downloads, storage and USB](docs/Maps.md).

<a href="docs/screens/offline-phone.png"><img alt="Prepare a map at home using Drive" src="docs/screens/offline-phone.png" width="245"></a> <a href="docs/screens/phone-upload.png"><img alt="UK map ready to send or install" src="docs/screens/phone-upload.png" width="245"></a>

### 4. Choose where to start a trip

**Settings → Phone navigation** sets the default app for new trips on your phone. You can also tap **Change** in the trip planner. Wayline gives spoken directions, or you can choose Google Maps and keep the charging plan in Wayline. This setting leaves the current trip and iDrive navigation alone.

You can try **Demo** on the phone without a car. The example route and charger counts are simulated.

<a href="docs/screens/phone-options.png"><img alt="Phone settings and car link" src="docs/screens/phone-options.png" width="195"></a> <a href="docs/screens/phone-navigation.png"><img alt="Default navigation app on this phone" src="docs/screens/phone-navigation.png" width="195"></a> <a href="docs/screens/phone-journey.png"><img alt="Simulated navigation on the phone with an upcoming turn" src="docs/screens/phone-journey.png" width="195"></a> <a href="docs/screens/phone-chargers.png"><img alt="Charger list for the demo route" src="docs/screens/phone-chargers.png" width="195"></a>

- **Phone first** — pick a destination and review the route. Once guidance starts and phone GPS is ready, open **Trip → Send to iDrive**. Automatic sending is optional.
- **iDrive first** — end phone guidance, then tap **Car link → Navigate from iDrive → Start iDrive navigation**. Use **NAV** on the car. The car supplies GPS and the phone handles the online request. A matching WLG provides the offline fallback in automatic mode.
- **Music** — choose Bluetooth audio in BMW iDrive. The optional **Car link → YouTube Music** session shares track details and playback controls.

<a href="docs/screens/phone-plan.png"><img alt="Review a destination before calculating a phone route" src="docs/screens/phone-plan.png" width="195"></a> <a href="docs/screens/phone-send.png"><img alt="Send an active phone trip" src="docs/screens/phone-send.png" width="195"></a> <a href="docs/screens/phone-dial.png"><img alt="Route from the iDrive controller" src="docs/screens/phone-dial.png" width="195"></a> <a href="docs/screens/phone-music.png"><img alt="Optional YouTube Music controls" src="docs/screens/phone-music.png" width="195"></a>

### 5. Find a page

Jog up to the menu, then turn and press. Turn left past Car for All pages. Hold OPTION for the current controls. Left or BACK returns one level.

<a href="docs/screens/pages.png"><img alt="All pages, arranged in four groups" src="docs/screens/pages.png" width="400"></a> <a href="docs/screens/controls.png"><img alt="What the controller does on the Drive map" src="docs/screens/controls.png" width="400"></a>

### 6. Check the car

Press on Vehicle for tyre pressures and temperatures. Open Cabin for seat heat, then press for doors and boot. Dashes indicate missing or stale data.

<a href="docs/screens/car.png"><img alt="BMW i3 with battery charge and estimated range" src="docs/screens/car.png" width="400"></a> <a href="docs/screens/cabin.png"><img alt="Overhead cabin with the right-hand driver's seat heater on" src="docs/screens/cabin.png" width="400"></a>

### Drive in Ice and Ember

Change the colours in Settings. The same theme applies to road labels, instruments and the controller prompts.

<a href="docs/screens/drive-ice.png"><img alt="Drive with the Ice map and live instruments" src="docs/screens/drive-ice.png" width="400"></a> <a href="docs/screens/drive.png"><img alt="Drive in Ember with the map, tyre temperatures and a power trace" src="docs/screens/drive.png" width="400"></a>

### 7. Use Drive or Journey

Jog right in Drive to swap between instruments and map. Turn on the map to zoom. The Drive map shows 60 seconds of power history. Jog Down to change instrument layout. Press MAP or NAV repeatedly to step through navigation pages. Journey adds a lane view where route data supports it.

<a href="docs/screens/instruments.png"><img alt="Drive instruments with power and recovery peaks" src="docs/screens/instruments.png" width="400"></a> <a href="docs/screens/journey.png"><img alt="Journey with an upcoming exit and suggested lanes" src="docs/screens/journey.png" width="400"></a>

### 8. Monitor a charge

Battery tracks recent power. Charging plots charge speed over time with battery temperatures and cell voltage spread. The charge target only affects estimates.

<a href="docs/screens/battery.png"><img alt="Battery power and cell temperature history" src="docs/screens/battery.png" width="400"></a> <a href="docs/screens/charging.png"><img alt="Charging curve, voltage spread and cell temperatures" src="docs/screens/charging.png" width="400"></a>

### 9. Review efficiency and split screen

On Efficiency, press to change chart. The mint marker follows the car. Choose Training to see which cells you have driven in. [Read how speed, temperature and hills affect the estimate](docs/Efficiency.md). In Settings, Screen layout can reserve the right third for a BMW widget.

<a href="docs/screens/efficiency.png"><img alt="Learned efficiency by road speed and outside temperature" src="docs/screens/efficiency.png" width="400"></a> <a href="docs/screens/split.png"><img alt="Journey on the narrower BMW split screen" src="docs/screens/split.png" width="400"></a>

### Android Auto

Open **Wayline Auto** for navigation or **Live i3**. The Android Auto host chooses the space each app gets. The images below use simulated readings. [Which screens can I use?](docs/AndroidAuto.md#what-appears-on-the-car-display)

#### Live i3 instruments

Drive shows the last 60 seconds of battery power. Charging shows a session curve. The other two pictures are available under **Battery details** when stopped. Android Auto lays out the surrounding text and controls.

<a href="docs/screens/drive-art.png"><img alt="Power and range illustration with two peak marks and the last minute of power" src="docs/screens/drive-art.png" width="194"></a> <a href="docs/screens/charge-art.png"><img alt="Live i3 charge curve showing 41.1 kW and 18 minutes charging" src="docs/screens/charge-art.png" width="194"></a> <a href="docs/screens/tyre-art.png"><img alt="Individual tyre pressures and temperatures while stopped" src="docs/screens/tyre-art.png" width="194"></a> <a href="docs/screens/pack-art.png"><img alt="Battery temperature spread with minimum, maximum and average" src="docs/screens/pack-art.png" width="194"></a>

#### Wayline navigation

Wayline draws this map and its battery panel. Android Auto adds directions, arrival time and controls. The green **MAX** estimates the speed that would keep your planned reserve at the next stop. Follow signs and conditions. [Traffic example](docs/screens/navigation-1440.png) · [Compare map widths](docs/AndroidAuto.md#map-and-battery-widget)

<a href="docs/screens/map-drive.png"><img alt="Wayline map with arrival charge, live power, efficiency and green MAX speed estimate" src="docs/screens/map-drive.png" width="800"></a>

#### Battery widget

The same phone app includes **Wayline i3 battery**. On a shared trip the widget estimates charge on arrival. Without a route it shows pack voltage and cell temperatures. When charging it plots the charge curve and estimates time to target.

<a href="docs/screens/widget-trip.png"><img alt="Battery widget on a shared trip, 33 miles to go and about 41% on arrival" src="docs/screens/widget-trip.png" width="262"></a> <a href="docs/screens/widget-car.png"><img alt="Battery widget without a route, showing power, pack voltage and cell temperatures" src="docs/screens/widget-car.png" width="262"></a> <a href="docs/screens/widget-charge.png"><img alt="Charging widget at 41.1 kW with about 13 minutes to 80%" src="docs/screens/widget-charge.png" width="262"></a>

For background updates, choose **Car link → Car readings → Keep widget live** on the paired phone. You can add the widget to your Android home screen. A slot beside Google Maps on the i3 remains unverified. Wayline cannot draw on top of Google Maps in Android Auto. For an arrival estimate, [send the stop from Wayline](docs/Hybrid.md#hand-over-a-stop-from-wayline).

**Compact layouts** show the trip or charging figures when there’s less room. [View the green MAX widget](docs/screens/widget-max.png).

<a href="docs/screens/widget-trip-wide.png"><img alt="Compact battery widget with arrival charge and miles to reserve" src="docs/screens/widget-trip-wide.png" width="396"></a> <a href="docs/screens/widget-charge-wide.png"><img alt="Compact charging widget with time to target, cell temperature and voltage spread" src="docs/screens/widget-charge-wide.png" width="396"></a>

*Map data © [OpenStreetMap contributors](https://www.openstreetmap.org/copyright). [Full credits](NOTICE.md) · [All settings](docs/Settings.md) · [Troubleshooting](docs/ParkedTest.md).*

<!-- wayline:guide:end -->

## Using the controller

Jog **Up** for the top menu. Turn to choose, press to open, or jog Down to return. Turn left beyond Car or use **MENU** for All pages. **Left** and **BACK** go up one level. Hold **OPTION** for the Control guide. **MENU** in All pages minimises to Manager.

- **Drive** opens Road instruments. Jog Right for Map. Turn left to zoom out, right to zoom in. Map keeps a fixed 60-second trace. On instruments, turn for 30, 60 or 120 seconds. Power and recovery peaks always cover the previous minute. Jog Down to swap Road and Panorama directly.
- **MAP** opens Journey and **NAV** opens Places. Press the same key again to cycle through Journey, Overview, Places and Chargers.
- **Free drive** and **Efficiency → Training** can show the estimated road angle and gradient in your direction of travel with the new terrain layer. See [how elevation and learning work](docs/Efficiency.md).
- **Settings** offers Ice and Ember, Frost and Clear ring controller symbols, plus the arrow or i3 map marker. **Power updates → Live** requests faster samples when available. See [refresh limits](docs/Compatibility.md#refresh-and-speed-sources).
- **Cabin** uses a single overhead view per trim. Press for doors and boot. The heated driver’s seat shows the reported level. **Vehicle** and the battery cutaway still rotate in three-degree steps on both i3 and i3s.

[Controller and pairing guide](docs/Drive.md) · [Android Auto](docs/AndroidAuto.md) · [Google Maps and the widget](docs/Hybrid.md) · [Signal sources](docs/Compatibility.md) · [Screen gallery](https://github.com/wjcloudy/Wayline-NBT/releases/download/v0.5.14/Wayline-NBT.png)

## Development and distribution

For bug reports, follow the [privacy checklist](docs/Privacy.md). Keep VINs, saved routes, personal locations, device logs and pairing codes out of public issues.

Run the [local pipeline](docs/Testing.md#local-pipeline) to build both apps, test a disposable NBT package, capture the screens and regenerate both [banners](tools/ci/header.cjs) and guide. It uses the checked-in [artwork](tools/ci/Artwork.md). No image service or hosted minutes are required.

The [GitHub workflow](.github/workflows/build.yml) checks pushes and pull requests. Hosted jobs run only while the repository is public. A passing build on `main` refreshes the illustrated guide if the branch allows the bot to push. Install the release files above to retain the publisher identity.

To rebuild the UK, US and French charger lists, use [Rebuild charger directories](.github/workflows/chargers.yml). [Directory instructions](android-auto/NETWORKS.md) cover local builds and updates through Manager.

Follow the [build and test guide](docs/Testing.md) on Linux or WSL. Try `bash run.sh --lane` or `bash run.sh --compact --lane --ember`. The [Android build](android-auto/README.md) uses the command line. The packaged [studio artwork](docs/Artwork.md) is ready for compilation. Blender and the private model archive are only needed to change the renders.

This is an independent project. BMW, i3 and iDrive belong to their respective owners. The owner has granted NBTFoundry limited rights to build and distribute Wayline NBT and its icon. Other rights are reserved subject to applicable third-party terms. See [terms](LICENSE.md), [attributions](NOTICE.md), [icon](release/ICON-LICENSE.md) and [community submission checklist](docs/Community.md). There is no official community listing yet.
