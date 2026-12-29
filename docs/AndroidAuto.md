# Wayline Auto 0.78 and Wayline NBT 0.5.3

**Parked development build for the 120 Ah BMW i3.** Both versions work independently. For charger forecasts on Android Auto, leave the native Wayline service running and give Wayline Auto permission to read its battery feed. No Bluetooth OBD adapter is required. Actual readings and simultaneous projection still need a parked test in your car.

## Desktop and rotary test

Use the [parked checklist](ParkedTest.md) for the car. See [controller and data paths](Receiver.md) and [Google Maps and the side-panel bench](Hybrid.md).

The [USB replay guide](DesktopHeadUnit.md) covers the separate Wayline SIM app, controller keys, split views and the [projection gallery](../previews/dhu/index.html). The updated development APKs are in `release/dhu`. The regular and Live i3 0.78 archives contain the same live APK under different filenames. The Pixel gallery records the earlier 0.77 host test. New renders in the walkthrough use 0.78.

During guidance the lightning bolt opens route chargers. The battery icon opens four fixed choices for range, efficiency, pack and tyres, and charging. On a compatible host with an active trip the choices appear beside the map. The menu opens Trip overview and navigation options. The cross requires confirmation. Turn the knob to focus, press to open and use Back to return. In a detail page the crosshair returns to the map.

## Start with the preview

Open **START.html** in the extracted Wayline-Auto-0.78.zip. Try **Low battery → Add stop**, **Site full**, then **iDrive offline**. It works offline without a car. The sample uses a simulated seven-mile stop and a test operator. The handset and iDrive versions use separate install files.

## Choose what to install

| File | Destination | Purpose |
| --- | --- | --- |
| Wayline-EVO-0.5.3.zip | NBT Manager on a supported NBT EVO, bridge 1.26 | Full native app. Optional battery management (SME) and wheel (DSC) reads. Preferred for this setup. |
| Wayline-EVO-0.5.3-Core.zip | NBT Manager with bridge 1.23 | Alternative for an older Manager. Can share standard BMW data. No direct SME or DSC access. |
| Wayline-0.78-Auto-rotary-debug.apk | Android phone, Android 8 or later | Phone UI, head unit pairing, local map storage, Android Auto navigation service and battery widget. |
| Wayline-0.78-SIM-debug.apk | Desktop replay only | Isolated synthetic feed for Google DHU. Cannot read the i3. |
| Wayline-UK-20261227.zip | Import separately on phone and car | Full offline UK vector roads, charging locations and GB postcodes. |

Install one native edition. Full and Core share the same signing identity and use sequences 12 and 11 respectively. A downgrade may be refused. Keep security and compatibility checks enabled. The Android app has its own package name, `dev.wayline.autopreview`, and its own phone pairing. It can coexist with the earlier `dev.wayline` app. Settings, reader permissions, saved routes, keys and favourites are separate.

**Android Auto is a separate requirement.** The car needs a working, compatible Android Auto receiver. Neither Wayline package installs one. The [Foundry receiver](https://github.com/NBTFoundry/nf-android-auto) and [its underlying project](https://github.com/NBTFoundry/Supra-iDrive6-Android-Auto) have their own installation and support requirements.

For a phone and desktop test, install the debug APK and use Google's [Desktop Head Unit](https://developer.android.com/training/cars/testing/dhu). For a real Android Auto receiver, [Google requires a trusted install](https://developer.android.com/training/cars/testing#test-real-vehicles) for navigation apps built with the Car App Library. Use Play Internal App Sharing or an internal test track with the appropriate signed artifact and tester access. The unknown-sources developer option does not enable a sideloaded navigation template app. Choose the distribution route before pairing. Android can refuse a change of signing certificate.

## First parked connection

1. Install Wayline NBT using the native kit's START.html and INSTALL.txt. A stock EVO needs the [Foundry installation](https://nbtfoundry.github.io/install.html) first. This changes head unit software and normally involves a one-time ENET connection. Confirm Manager compatibility on this specific car. Stop on a compatibility or signature failure.
2. In iDrive, open **Media/Radio → App Manager → Wayline**. Check the ordinary Vehicle readings. Leave **Phone battery** off. It receives data in the opposite direction for the earlier phone edition.
3. For Full, stop other diagnostic readers. In Wayline **OPTION → Diagnostics**, start monitoring only if Manager grants it. Compare the charge value with BMW and check units before relying on it. Service restarts require consent again. Core has no diagnostic grant.
4. In Wayline **OPTION → Send car data**, wait for fresh zero-speed data, then press the controller. Check for **SHARING**. The remaining minutes appear in Settings and the header warns in the last ten minutes. This allows every authorised Manager phone with access to the app's Companion page to read the available EV and tyre values for up to two hours. Press again to stop. The setting is temporary and local to the head unit.
5. On the phone open **Wayline Auto → Settings → BMW iDrive**. Allow precise location and enable location services. Join the car's Wi-Fi. For wireless Android Auto, start projection and use the same Wi-Fi connection. Choose **Wi-Fi Direct** or **Car hotspot** to match the car. Keep mobile data available for online routing.
6. On the car open the Manager phone-pairing prompt. In Wayline Auto choose **Pair with iDrive** and request a code. Compare the six digits and approve on the car only if both match. Choose **Check confirmation** on the phone. This takes its own Manager phone slot. Check Files access if you plan to send route or map files.
7. On the phone choose **Read from iDrive**. Watch for **Live iDrive · SME**. BMW's generic battery channel is labelled **CDS**. Compare it with the dashboard at several charge levels before selecting **Verify BMW CDS percentage**. NBT has its own **OPTION → BMW CDS level** check. The two approvals are separate. An unverified CDS percentage is excluded from planning. If the battery never appears, directions and charger browsing remain available.
8. Leave native Wayline with MENU, keep the car awake and check that the timestamp and fresh values continue on the phone. This requires the Manager service and the local Companion connection to stay available. Return to Wayline to stop sharing. To reset both ends, stop reading on the phone, forget the car, then remove the Wayline Auto pairing in Manager.

The [Manager Companion API](https://github.com/NBTFoundry/manager/blob/main/docs/companion-bridge.md) supports an app or a running service. The [Manager Wi-Fi notes](https://github.com/NBTFoundry/manager/blob/main/docs/android-auto-wifi.md) describe sharing an existing wireless Android Auto network. Support depends on the Manager build, receiver, phone and network. If the phone cannot see the current car network, Wayline leaves the Android Auto connection alone. Check the selected network, pairing, clock, location and service state while parked. A change of network identity may need fresh pairing.

## Find a charger

- **Without a route**, choose **Find a charger**. Wayline lists up to 50 eligible sites within 100 miles, ordered by straight-line distance from a recent phone fix. Selecting a site proposes a new destination. Confirm before replacing a trip. Direct distance is not a driving distance or proof of reachability.
- **During guidance**, use the charging icon. The list combines proposed or active stops, route matches and verified detour candidates. Filter for all CCS, within reserve, reported free, at least 50 kW or favourites. Choose **Next chargers** to advance beside the map. A full-width list uses its header action. Refresh or widen the search in filters.
- Select a site to inspect arrival charge, target, availability age, extra driving and charging time when known. **Add stop**, **Remove**, **Replace next** and **Use full plan** appear when applicable. The planner rechecks the route, current battery, location and reserves before accepting an edit. Keep the current route if a check fails.
- **No charge needed** means the predicted level on arrival already covers the onward target. A manually added stop can stay in the trip. When a top-up is required the plan shows a departure target and estimated time. A provisional suggestion can change when Wayline calculates the actual route through a charger.
- **Availability unknown** means no usable current report. Positive counts can change and partial counts are lower bounds. A reported zero blocks a new charging recommendation. A static location never proves access, compatible plugs, price or availability. Check the operator. Network power is a site rating. The i3 estimate also applies the car's charge limit.
- **While plugged in with no route**, open **Journey and battery → Battery** on the projected display. A current shared page and a fresh, accurate stationary GPS speed unlock parked details. Positive pack power must persist for a charging session. Check the reason on the Charging screen if the graph is missing. Movement, stale speed or an expired feed stops the live session display. No destination is required.
- During a trip, open **Battery** to see the current energy estimate, the next stop and stationary pack readings where supplied. During a confirmed charge, Wayline can estimate minutes to the target from net pack power. The phone's charging card plots kW and temperature and reports cell voltage spread. **BMW iDrive** also plots net pack power without a trip. The trace lives in memory for the current connection. Positive readings can also represent regeneration. No action writes to the car or starts or stops charging.

## Directions, maps and music

**Where to?** accepts the host's search input, recent destinations, GB postcodes and latitude/longitude. Voice and keyboard entry depend on the host and parked restrictions. A shared location or navigation intent opens a proposal. The phone also supports search and route review. In the native app, NAV opens the circular dial for a postcode, address or BMW destination. There is no touchscreen requirement.

New installs use a directional arrow. **Journey and battery → Navigation → Map display → Map marker** toggles the same high-angle blue i3 used in native Wayline. The icon follows heading in 2D and 3D. Each app remembers its own choice. Stale positions cannot show an active car marker. Use the host's pan and zoom controls. The renderer requests a hardware canvas and falls back to software when necessary. Android Auto controls the visible area and the instruction panels. The screen captures in the kit show the map surface and phone components. They do not establish a working projection on an i3.

The phone includes an overview of the UK, detailed coverage around the example M40 corridor, a charger directory and GB postcodes. For full detail choose **BMW iDrive → Update Android Auto offline files** and pick the UK ZIP. For the car use **Send maps, chargers or postcodes** or import it in Manager Files. Map updates are explicit. Install them while parked. Large transfers can interrupt readings. A new route or reroute needs a network connection. Route incidents need a TomTom Traffic Incidents key on the phone. Android Auto uses the saved key only when enabled. Route highlights expire after 330 seconds. Live availability requires supported operator or provider access.

**Automatic trip transfer** is optional and separate from **Read from iDrive**. It can send a real trip, destination, route geometry, energy settings, traffic, charger reports and progress to native Wayline. The car retains up to three routes. Native estimates show **After planned charge** when they include energy from a stop. At 15 minutes without a fresh plan the saved stop remains visible, with its charging energy and dwell excluded. Android uses measurement timestamps for progress. Position expires at eight seconds and speed at four. Old and out-of-order fixes cannot advance the route. Keep it off if you only want the battery feed.

Choosing **Google Maps + Wayline** offers the next stop or destination to Maps. Wayline releases guidance when the host switches navigators. Its charge estimate continues to refer to the Wayline route, which can differ from Maps. The optional phone overlay is confined to Android on the phone. A supported widget host can display the separate time-stamped battery card. Wayline cannot force a panel over Google Maps in Android Auto. Music remains with the phone's media app and receiver.

## Data boundaries and failure checks

Wayline Auto reads the local Manager Companion page at the paired address, 172.16.222.1:8080 or 172.16.224.1:8080. The car and phone clocks must agree within a few seconds. Requests use the Android Keystore pairing key. Local HTTP is unencrypted and these responses do not carry a separate signature. Use a trusted car network. No internet vehicle service is required.

The EV feed contains charge source, percentage, range, outside temperature and available pack voltage, current, cell temperature, voltage spread and wheel data. The feed omits VIN, tyre IDs, route and GPS. Phone location, routing, traffic, search and optional route transfer have separate data use. An app or Android Auto session or an active trip keeps the reader eligible. A widget alone never starts polling.

| Parked check | Expected result |
| --- | --- |
| Stop **Send car data** during a trip | The next successful page without readings clears them. A lost link expires within seven seconds of the last car timestamp. Estimates and reserve claims disappear. |
| Leave the battery channel missing or unverified | Charger locations and directions still work. No invented percentage or graph samples. |
| Lose a good location fix | Android Auto suppresses stale guidance and route charger claims. |
| Switch navigators | Wayline stops voice guidance and turn notifications. Use Resume Wayline guidance to return. |
| Stop and restart the native service | Re-enable diagnostics and sharing in the car. |
| Try a damaged replacement map | The last checked phone pack stays available. |

**Limit of validation.** The earlier 0.77 USB SIM was projected from a Pixel 7 Pro into Google's Desktop Head Unit with a simulated NBT data source. Controller input, multiple map sizes, charge planning and stationary readouts were exercised. The current 0.78 checks use AndroidX host tests, JVM rendering, the SIM test and a Linux Manager worker. A fresh phone projection, a physical i3, QNX, a wireless receiver and a Play installation still need testing. Use BMW instruments and established navigation. Keep testing parked.
