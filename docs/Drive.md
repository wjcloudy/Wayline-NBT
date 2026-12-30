# Wayline for a UK BMW i3

**NBT 0.5.6 · Wayline Auto 0.81 · parked test build**

For the car as already set up, install the new .nbt in Manager. No Android app is required to see the battery, tyres, temperatures or live pack power. Install the APK **on the phone** for the updated widget, destination planning or phone link. It has no role in signing or installing the car package.

## Which screen do I want?

| On the BMW display | Where each part runs | How it gets its information |
| --- | --- | --- |
| **Wayline in App Manager** | The car draws the native UI and 2D or perspective map. Its service can keep collecting readings while another app is open. | BMW provides local vehicle signals and available positioning. Imported files supply roads, postcodes and charge points. The phone can send a calculated route and route updates. |
| **Android Auto → Wayline Auto → Live i3** | One phone app supplies navigation, battery and charger screens. The receiver passes the controller to Android Auto, which lays out the templates. | The native service sends readings over the local Manager connection. The phone supplies GPS, search, route and map data. The Android Auto receiver does not need to publish BMW battery fields. |
| **Google Maps with the battery widget** | Maps guides on the phone. The optional widget is a separate Android RemoteViews panel, shown only if the host offers it. | Same BMW feed. To see an arrival estimate, share the stop via Wayline. An unrelated Maps trip supplies no route data to the widget. |

**One car package, one optional phone APK.** App Manager is the installer and provides the local connection. The Manager phone app is used to manage the car. Wayline Auto includes the companion, widget and projected navigation in one APK. An Android Auto receiver is a separate app in Manager. The existing NBT navigation screen and the receiver take turns owning the display.

## Start on the car

1. Park with the car awake and a stable power supply. Open **Media/Radio → App Manager**. Check that Manager accepts bridge 1.26. The release was checked with [Manager 0.57.4](https://github.com/NBTFoundry/manager/releases/tag/v0.57.4). If Foundry is absent, read its [compatibility](https://nbtfoundry.github.io/compatibility.html) and [installation](https://nbtfoundry.github.io/install.html) information first.
2. On the paired Manager phone open **More → Downloads → Add file**. Select **wayline-0.5.6.nbt** and check the developer, version and permissions. Install it over the earlier Wayline if the identity matches. It has sequence 17. There is no second Core or background package.
3. If prompted about the developer, compare **aac9 9184 8083 eb97** with the key already approved. Only the public file **wayline-public.pem** belongs in **Car → Developer keys**. Stop if the fingerprint differs or Manager refuses compatibility, signature or version. Keep the private key off the phone and the car.
4. Allow Files for map and route storage, Car data and Diagnostics for vehicle readings, Service for background operation, Companion for phone exchange and MOST receive for available read-only media data. Only enable optional features you intend to use.
5. Start Wayline with no other diagnostic tools active. **OPTION → Car readings** is on by default for this build. Wait for a new stationary speed reading. Leave **Phone battery** off. Compare the battery percentage and range with BMW. Check **Battery** for cell temperatures and press on **Vehicle** for tyres. Cold or resting tyre transmitters may have no fresh sample.
6. Use **Diagnostics** only for a parked, read-only fault check. It does not switch on the battery feed or clear codes. Avoid concurrent diagnostic tools. Dashes mean missing, expired or unverified data.

### Background collection and sharing

**Car readings starts on by default.** This includes first launch if Manager grants both Diagnostics and Car data. The last explicit Off from 0.5.5 is honoured. Check **OPTION → Car readings** after an upgrade. Press only to change the saved setting. Turning it off stops local polling and stays off across restarts. Invalid settings fail closed. Standard broadcast values such as outside temperature can still appear.

- Enable **Start with the car** for Wayline in Manager if you want it to start before you open the screen. With its Service permission the collector can stay active when Wayline is minimised or another app is visible. Without Service it can collect only while the native app runs.
- A fresh stationary signal is required before the first poll. The service pauses if speed data stops and resumes after a fresh stop. **On** means automatic collection is selected. **Reading**, **Waiting for stop** and **Gateway busy** describe the current connection. **OPTION → Data status** shows the ages of the pack readings and a count of tyres reporting. Press there to return to Car readings.
- There is no two-hour limit on local readings. The car can sleep and Manager can stop a service. **Car readings** replaces the separate Auto learning setting. The switch never approves phone sharing or a fault scan.
- To send the values to the phone, explicitly enable **OPTION → Send car data**. This is a separate session of up to **two hours**. It does not renew on boot. Approved Manager phones with Companion access can read the feed. Use a trusted local network, check which phones have access and stop sharing at the end.
- In **NBT Manager → Car → Wayline → Phone page** check that the EV1 update advances. S denotes direct pack charge and X means unavailable. C is a legacy generic source and is only usable after verification. The current car profile prioritises the direct source.
- Select **MENU → Minimise** to return to Manager and choose its Android Auto receiver, or use BACK in Manager to return to iDrive. There is no supported direct launch of the receiver from this build. Check that fresh values continue on the phone after switching apps. Stale readings must disappear.

## Controller

| Action | Result |
| --- | --- |
| MENU | All pages. Turn and press to choose. Press MENU again to minimise. |
| Tilt left or right in All pages | Change column. From the first row tilt up for the six top shortcuts. From the final row tilt down for Minimise. |
| BACK | Leave the current detail or cancel an edit. The selected control shows its press action. |
| OPTION | Settings. In All pages it opens the Control guide. Hold OPTION on a page for the same guide. |
| MAP, NAV, MEDIA, COM | Journey, Places, Music and Phone link when those events reach the app. BMW and Manager can reserve keys. |
| OPTION → Map marker | Arrow by default. Select the high-angle i3 under this setting. Vehicle model changes i3 and i3s artwork. |

The control guide reflects the page underneath it. Directional tilts, turn and press work without a touchscreen. Use the rotary selector for text entry. Raw touchpad gestures cannot be assumed from a controller event count.

## Pair one Android phone

1. Install **Wayline-Auto-0.81.apk** on the phone for the companion or Google's desktop head unit. The package is **dev.wayline.autopreview**. This build has the same local signing certificate as the 0.78 test APK. Keep older apps with different package names separate.
2. In the app open **Settings → BMW iDrive**. Select **Wi-Fi Direct** or **Car hotspot** for the connection actually in use. Wireless projection may require the hotspot mode. Allow the requested network permissions. Precise location is used to check the Wi-Fi identity. Route guidance also needs GPS.
3. Open **Pair a phone** on the car's Manager, then **Pair with iDrive → Request code** in Wayline Auto. Check the six digits on both devices before accepting in the car. Choose **Check confirmation** and **Check Files access**. This app needs its own Manager pairing.
4. After enabling **Send car data** in the car, choose **Read from iDrive** on the phone. Confirm the car and phone agree. No OBD dongle and no separate bridge APK are needed. Signed local requests do not encrypt the car Wi-Fi traffic.
5. For Maps or another app in the foreground, select **Keep battery widget live**. Allow the persistent stop notification. This foreground service maintains the phone connection for up to two hours. It stops on loss of consent or a sustained disconnect. Use **Stop** in the notification to end it earlier. Android and the host can delay widget refresh or retain a last snapshot, so check the live screen when freshness matters.

### Destinations from the phone

With **Read from iDrive** active you can use the same APK to view current BMW values and plan a trip on the phone. Search for an address, use the microphone or share a place to the planner. Confirm the destination and calculate the route. In **Settings → BMW iDrive** choose **Send current route** for a single transfer, or enable automatic trip transfer for updates while guidance runs. The Files permission is needed to send routes. The EV feed is optional for destination entry. Open **Journey** in native Wayline to check the destination. No Android Auto projection is needed.

## Maps and stops

For a first load, keep [Wayline-UK-20261227.zip](https://github.com/wjcloudy/Wayline-NBT/releases/download/v0.5.3/Wayline-UK-20261227.zip) zipped. Import it via **Wayline → Files → Import from a USB stick** in Manager or **BMW iDrive → Send maps, chargers or postcodes** on the paired phone. **OPTION → Map files** reloads the car data. Expect 37,030 tiles, 8,013 charger locations and 1,748,497 GB postcodes. Northern Ireland is in the map but the postcode index covers Great Britain. [Map data and licences](Maps.md) describes phone storage, updates and coverage.

An offline map is a drawing and lookup resource. New route calculations need the configured phone routing service. Offline charger pins cannot confirm bay availability. Traffic and operator updates require a working provider, fresh results and a matched route. The demo's traffic and charger states are examples.

For an arrival prediction with Google Maps, select a destination in Wayline Auto, then send the chosen stop to **Google Maps**. A place can also be shared from Maps into the phone planner. If the destination changes, share the new stop. The estimate comes from Wayline's own matched route, phone location, reserve and car readings. It cannot follow arbitrary Maps reroutes, silently read an active destination or draw a custom overlay on Maps. **End Wayline trip** stops the separate estimate without cancelling Maps.

Choose **Settings → BMW iDrive → Widget gauge** on the phone. The default horizontal bar keeps charge above the line and BMW range below. The other options are Open arc and Vertical bar. The amber mark represents your reserve and the white charging mark represents the target. The smallest tile always uses a horizontal bar. The choice stays on the phone.

The larger Live i3 page retains the car illustration. The compact widget has no car, logo, app name or clock. With an active shared leg it shows arrival and reserve. Without a route it switches to pack information. During a confirmed charge it shows charge power and target time when available. Taller slots add the power trace. Phone installation and the presence of a widget do not guarantee an Android Auto dashboard slot.

## Android Auto installation

Use the [Desktop Head Unit](https://developer.android.com/training/cars/testing/dhu) for local projection tests. For real projection of this Android for Cars App Library navigation app, Google requires a [trusted installation](https://developer.android.com/training/cars/testing). The developer switch for unknown sources does not cover this type of app. Building, signing and using the phone companion locally require no Play account.

A private option is [Play Internal App Sharing](https://support.google.com/googleplay/android-developer/answer/9844679?hl=en) through an active authorised developer account. Restrict access to the intended testers. The account must have the app configured and the tester must be eligible. Google accepts a debug APK and re-signs it for sharing. Enable Internal App Sharing in Play Store settings and install from the private link. An internal test track is another supported route. A signing change can require uninstalling the local build, which removes local pairing, maps and preferences. Keep the original data files before switching. No app was submitted to Play as part of this build.

A developer account [closed for inactivity](https://support.google.com/googleplay/android-developer/answer/9899234?hl=en) cannot be reopened. Use a new verified developer account or an invitation from an authorised active developer. This affects trusted distribution, not native Wayline.

## Music and driving data

Select radio or Bluetooth audio in BMW. Available radio metadata depends on the vehicle and read permissions. On the phone, **BMW iDrive → Set up track details** requests Android notification access. It is a broad permission. Only grant it if you want the YouTube Music link, then choose **Link YouTube Music** and check the stop notification. The phone remains the audio player. The app cannot change the factory source or guarantee station metadata.

**Drive** shows independent short peak holds for power and recovery, and only shows actual brake or pedal information when received. **Charging** and **Battery** distinguish signed pack power, cell voltage spread and thermal readings. The efficiency views learn net energy against speed and outside temperature. Cell temperature is a separate condition. Sparse regions stay untrained. A reading is not proof of how much power the battery heater or chiller used. Use the training view to check support before trusting a comparison.

## End the parked test

Stop phone sharing, widget and music sessions. If you want local collection to stop, turn off **Car readings** and disable Manager startup. Otherwise leave Car readings on for the next trip. If there is a problem, disable Wayline in Manager and use BMW functions. Keep personal data files before uninstalling. Do not force a lower package sequence.

Tests cover the Linux desktop simulator, a Linux ARM runner and Android test hosts. They do not verify a particular BMW firmware, GPU, phone, receiver, split-screen assignment or real-world driving. [Foundry Android Auto](https://github.com/NBTFoundry/nf-android-auto) is experimental. Use this build only for parked evaluation.
