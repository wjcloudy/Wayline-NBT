<!-- wayline:hero:start -->

<a href="docs/screens/header.png"><img alt="Wayline beta for BMW i3 on NBT Manager, with the Android phone companion" src="docs/screens/header.png" width="1200"></a><br><a href="docs/screens/features.png"><img alt="Charging curve, efficiency by road speed and outside temperature, charger finder and Drive performance instruments" src="docs/screens/features.png" width="1200"></a>

*Simulated i3 data. Map © [OpenStreetMap contributors](https://www.openstreetmap.org/copyright).*

<!-- wayline:hero:end -->

# Wayline for BMW i3 · NBT EVO beta

> [!WARNING]
> **Beta software. Install and use at your own risk.** The car app runs inside [NBT Manager](https://github.com/NBTFoundry/manager) on a compatible NBT EVO head unit. It needs Bridge 1.26. Test while parked and keep a backup of your files.
>
> Readings may be missing or delayed. Range estimates, charger access and directions can be wrong. Use the vehicle’s own instruments, road signs and approved navigation. Do not run other diagnostic tools at the same time.

**Native 0.5.12 · Android 0.85**

Use the iDrive controller for vehicle data, charge monitoring, efficiency charts and offline maps. Wayline was built for the UK i3 120 Ah and supports both the full-width display and BMW split screen. The optional Android companion handles map transfers and online routing.

[Download the NBT app](https://github.com/wjcloudy/Wayline-NBT/releases/download/v0.5.12/wayline-0.5.12.nbt) · [Android APK](https://github.com/wjcloudy/Wayline-NBT/releases/download/v0.5.12/Wayline-Auto-0.85.apk) · [Both with instructions](https://github.com/wjcloudy/Wayline-NBT/releases/download/v0.5.12/Wayline-i3-0.5.12-Auto-0.85-Parked.zip) · [Map packs](https://github.com/wjcloudy/Wayline-NBT/releases/tag/maps-20261231) · [Checksums and previews](https://github.com/wjcloudy/Wayline-NBT/releases/tag/v0.5.12)

[Quick start PDF](https://github.com/wjcloudy/Wayline-NBT/releases/download/v0.5.12/Wayline-Start.pdf) · [Illustrated user guide](#illustrated-user-guide) · [All settings](docs/Settings.md) · [Build and test status](https://github.com/wjcloudy/Wayline-NBT/actions/workflows/build.yml)

## Which files do I need?

| Goal | Install | What supplies the data |
|---|---|---|
| Battery, tyres, cabin, Drive and learning | One `.nbt` in Manager | Read-only Manager car data and diagnostics. No dongle or phone needed |
| Offline map and nearby chargers | Add one regional ZIP to Wayline Files | Dated map and charge-site snapshots. The UK pack also includes GB postcode centres |
| Directions without a phone | Add the matching routing file as `uk.wlg` | BMW position and the local experimental route engine |
| Destination search, route transfer and map updates | The same Android APK used for Android Auto | Pair Wayline separately on car Wi-Fi. The phone supplies internet access |
| Android Auto navigation or an EV widget | Android APK plus a compatible receiver | Phone location and optionally shared BMW readings. Projection in the car needs a [trusted install](https://developer.android.com/training/cars/testing). Widget placement is up to the host |

## First parked check

1. In NBT Manager, check **Bridge 1.26** support. Verify the publisher key and file digest against [INSTALL.txt](release/INSTALL.txt). Install `wayline-0.5.12.nbt` in NBT Manager. For upgrades, install over a matching earlier build. Keep the same publisher and app data to retain preferences and learned values.
2. Grant **Car data** and **Diagnostics**. Open Wayline, then **OPTION → Car readings**. A fresh BMW speed signal starts local readings automatically, including on first launch. A saved Off is respected. Leave **Phone OBD** off. Stale or unavailable readings show dashes.
3. For collection with another app in front, grant **Service**, enable **Start with the car** and keep **Background car readings** on. Training needs fresh speed, power and outside temperature. The service depends on Manager and the awake vehicle. Sleep and stale data interrupt collection.
4. Grant **Files** to use maps. On the phone, tap **Offline maps → Choose map files**. Select a regional ZIP and optionally the matching WLG. Use **Pair Wayline** on the phone, even if you already paired NBT Manager. Select **Send to iDrive**. Choose **Install on this phone** separately for Android and Android Auto. For a direct download, choose **Download a map instead**. No GitHub account is needed. [Map sizes, downloads and USB](docs/Maps.md).
5. Optional sharing uses **Companion** and **OPTION → Send car data**. It is off by default. Check all paired phones with Companion access first. There’s no session timer. Turn off **Send car data** or stop the service to end sharing. Old readings disappear when the link goes quiet. Read [data sources and privacy](docs/Drive.md#background-collection-and-sharing).

Check [compatibility](docs/Compatibility.md), [parked checks](docs/ParkedTest.md) and [the test record](release/results.txt) before relying on a feature. The phone can be left unchanged for native vehicle data. A normal sideload supports the companion. A sideload alone cannot guarantee Android Auto projection.

<!-- wayline:guide:start -->

## Illustrated user guide

Open any screenshot to see it at full size. The examples use test data from the phone and iDrive simulators.

### 1. Pair Wayline while parked

**Already paired the NBT Manager app? Keep it paired. Wayline needs its own pairing as well.** It uses a separate key and one of [Manager’s four phone slots](https://github.com/NBTFoundry/manager/blob/main/PROTOCOL.md#L896-L904). You only need this for the phone link. Native BMW readings work without a phone.

On iDrive, open **NBT Manager → Settings → Pair a phone**. Join the car’s Wi-Fi on Android and choose **Pair Wayline** in the phone app. Check the suggested network. Tap **Request code**. Compare all six digits, confirm on iDrive, then tap **Check confirmation** on the phone. Pairing leaves readings and automatic trip transfers off.

<a href="docs/screens/phone-start.png"><img alt="First launch on a phone without a paired car" src="docs/screens/phone-start.png" width="248"></a> <a href="docs/screens/phone-pair.png"><img alt="Match the pairing codes while parked" src="docs/screens/phone-pair.png" width="248"></a> <a href="docs/screens/phone-link.png"><img alt="Paired phone with sharing switched off" src="docs/screens/phone-link.png" width="248"></a>

### 2. See the car on your phone

On iDrive, choose **Wayline → Settings → Send car data**. On the phone, choose **Car link → Car readings → Read from iDrive**. Look for **Live** and compare the percentage with the car. All paired Manager phones with Companion access can read shared data. There’s no session timer. Stop sharing on iDrive or stop the service. Use **Keep widget live** for readings alongside another Android Auto app. Stale readings disappear. After a sustained disconnection, restart the widget link while parked. **Phone OBD** is for a separate adapter app. Leave it off.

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

Jog right in Drive to swap between instruments and map. Turn on the map to zoom. The Drive map always shows 60 seconds of power history. Journey adds a lane view where route data supports it.

<a href="docs/screens/instruments.png"><img alt="Drive instruments with power and recovery peaks" src="docs/screens/instruments.png" width="400"></a> <a href="docs/screens/journey.png"><img alt="Journey with an upcoming exit and suggested lanes" src="docs/screens/journey.png" width="400"></a>

### 8. Monitor a charge

Battery tracks recent power. Charging plots charge speed over time with battery temperatures and cell voltage spread. The charge target only affects estimates.

<a href="docs/screens/battery.png"><img alt="Battery power and cell temperature history" src="docs/screens/battery.png" width="400"></a> <a href="docs/screens/charging.png"><img alt="Charging curve, voltage spread and cell temperatures" src="docs/screens/charging.png" width="400"></a>

### 9. Review efficiency and split screen

On Efficiency, press to change chart. The mint marker follows the car. Choose Training to check coverage. In Settings, Screen layout can reserve the right third for a BMW widget.

<a href="docs/screens/efficiency.png"><img alt="Learned efficiency by road speed and outside temperature" src="docs/screens/efficiency.png" width="400"></a> <a href="docs/screens/split.png"><img alt="Journey on the narrower BMW split screen" src="docs/screens/split.png" width="400"></a>

### Android Auto

Projection uses the same APK. Open Wayline Auto from a compatible Android Auto launcher. The host controls the available area. The image shows the app surface with simulated data. See [Android Auto setup](docs/AndroidAuto.md).

<a href="docs/screens/navigation-1440.png"><img alt="Wayline navigation surface for Android Auto" src="docs/screens/navigation-1440.png" width="800"></a>

*Map data © [OpenStreetMap contributors](https://www.openstreetmap.org/copyright). [Full credits](NOTICE.md) · [All settings](docs/Settings.md) · [Troubleshooting](docs/ParkedTest.md).*

<!-- wayline:guide:end -->

## Using the controller

Jog **Up** for the top menu. Turn to choose, press to open, or jog Down to return. Turn left beyond Car or use **MENU** for All pages. **Left** and **BACK** go up one level. Hold **OPTION** for the Control guide. **MENU** in All pages minimises to Manager.

- **Drive** opens Road instruments. Jog Right for Map. Turn left to zoom out, right to zoom in. Map keeps a fixed 60-second trace. On instruments, turn for 30, 60 or 120 seconds. Power and recovery peaks always cover the previous minute. Jog Down to choose Road or Panorama.
- **Settings** offers Ice and Ember, Frost and Clear ring controller symbols, plus the arrow or i3 map marker. **Power updates → Live** requests faster samples when available. See [refresh limits](docs/Compatibility.md#refresh-and-speed-sources).
- **Cabin** uses a single overhead view per trim. Press for doors and boot. The heated driver’s seat shows the reported level. **Vehicle** and the battery cutaway still rotate in three-degree steps on both i3 and i3s.

[Controller and pairing guide](docs/Drive.md) · [Android Auto](docs/AndroidAuto.md) · [Google Maps and the widget](docs/Hybrid.md) · [Signal sources](docs/Compatibility.md) · [Screen gallery](https://github.com/wjcloudy/Wayline-NBT/releases/download/v0.5.12/Wayline-NBT.png)

## Development and distribution

For bug reports, follow the [privacy checklist](docs/Privacy.md). Keep VINs, saved routes, personal locations, device logs and pairing codes out of public issues.

Run the [local pipeline](docs/Testing.md#local-pipeline) to build both apps, test a disposable NBT package, capture the screens and regenerate both [banners](tools/ci/header.cjs) and guide. It uses the checked-in [artwork](tools/ci/Artwork.md). No image service or hosted minutes are required.

The [GitHub workflow](.github/workflows/build.yml) checks pushes and pull requests. Hosted jobs run only while the repository is public. A passing build on `main` refreshes the illustrated guide if the branch allows the bot to push. Install the release files above to retain the publisher identity.

Follow the [build and test guide](docs/Testing.md) on Linux or WSL. Try `bash run.sh --lane` or `bash run.sh --compact --lane --ember`. The [Android build](android-auto/README.md) uses the command line. The packaged [studio artwork](docs/Artwork.md) is ready for compilation. Blender and the private model archive are only needed to change the renders.

This is an independent project. BMW, i3 and iDrive belong to their respective owners. The owner has granted NBTFoundry limited rights to build and distribute Wayline NBT and its icon. Other rights are reserved subject to applicable third-party terms. See [terms](LICENSE.md), [attributions](NOTICE.md), [icon](release/ICON-LICENSE.md) and [community submission checklist](docs/Community.md). There is no official community listing yet.
