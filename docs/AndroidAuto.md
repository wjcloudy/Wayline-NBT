# Wayline Auto 0.87 with Wayline NBT 0.5.14

The phone companion, projected navigation, Live i3 screen and widget are a single app. The current beta is **Wayline-Auto-0.87.apk** (Android 8 or later). It reads from the head unit through Manager. No plug-in reader is needed. Follow [the setup guide](Drive.md) for permissions and installation.

## On the phone

1. Choose **Pair Wayline** on the phone. Open **NBT Manager → Settings → Pair a phone** on iDrive and request the code in Wayline. Match all six digits. Keep NBT Manager paired too. The native service starts collecting locally on a fresh BMW speed signal unless previously switched off. Allow **Send car data** on the head unit for this session. Enable **Car link → Car readings → Read from iDrive** on the phone. Verify the values with the vehicle while parked.
2. Look up a destination or share a place to the phone. Select the trip and choose **Trip → Send to iDrive** or automatic transfer. See [phone controls](Setup.md). The native map can show that route even without a projection session. Alternatively, choose **Start iDrive navigation** for requests from the car when the phone is locked. The two guidance modes run separately. Do not run phone guidance while starting this link.
3. Select **Car link → Car readings → Widget gauge** for a horizontal bar, open arc or vertical bar. Range appears outside the progress track. Taller layouts include cell and outside temperatures, a power trace and a contextual trip or charging footer. Shorter layouts prioritise current charge, BMW range, power and the most useful readings for the current state. The smallest legacy layout retains a horizontal bar.
4. If using Maps, **Keep widget live** can maintain the reader until stopped, revoked or disconnected. A persistent Stop notification is required. This is a separate opt-in from local car monitoring. See [Maps handoff and widget limits](Hybrid.md).

## On the projected display

For desktop work, follow [the DHU guide](DesktopHeadUnit.md). The [Android test requirements](https://developer.android.com/training/cars/testing) for a real receiver require a trusted source. The debug APK distributed here is for the phone and desktop tests. A privately signed APK alone cannot make a Car App Library app eligible for real projection.

## Google Play and in-car testing

The NBT Manager catalogue and Google Play review different apps. The catalogue builds the native car module. Google Play distributes the Android companion, which includes the projected navigation service and the phone widget. Installing one leaves the other unchanged.

**For testers.** An invited tester can use [Play internal testing or Internal App Sharing](https://developer.android.com/training/cars/testing#test-real-vehicles) for a trusted install before public release. Android Auto’s unknown-sources switch does not cover Wayline’s Car App Library service. A trusted install still needs a compatible receiver. It cannot reserve a dashboard slot beside Google Maps.

**Before a public Android release**

1. Choose the permanent Android application ID and test migration from the preview. Version 0.87 uses `dev.wayline.autopreview` and a development certificate. A changed ID installs separately. A different signing identity can prevent an in-place update. Preserve settings and plan to pair again. Build a release Android App Bundle and use [Play App Signing](https://developer.android.com/studio/publish/app-signing).
2. Check the [target API requirement](https://developer.android.com/google/play/requirements/target-sdk) before uploading. The preview targets API 35. The published requirement for new phone apps and updates from 31 August 2026 is API 36 or higher. Wayline projects from a phone. The Android Automotive OS exception applies to apps installed on the vehicle.
3. Review the projected interface against [Google’s car quality rules](https://developer.android.com/docs/quality-guidelines/car-app-quality), especially PC-1, VC-1 and NF-1 through NF-7. Test voice destinations, simulated guidance, turn notifications, cluster updates, rotary input and handover to another navigator. Keep charge stops and arrival estimates relevant to the route. Standalone instruments on the projected display need a category review. Detailed graphs can stay on the phone and native NBT display.
4. Give reviewers a trip they can try without an i3. Check permissions, foreground service use, location, the optional phone overlay, media access and every network provider against the [data flow guide](Privacy.md). Publish a privacy policy and complete the [Data safety form](https://support.google.com/googleplay/android-developer/answer/10787469).
5. Test through Play before public rollout. [Open testing and production require passing car review](https://developer.android.com/training/cars/distribute). For [personal developer accounts created after 13 November 2023](https://support.google.com/googleplay/android-developer/answer/14151465), at least 12 testers must stay opted in to a closed test for 14 continuous days before applying for production access.

## What appears on the car display

| What you open | What Wayline controls | What the host decides |
| --- | --- | --- |
| Wayline in NBT Manager | Native menus, motion, vehicle models, gauges and the map | The car gives the app a display area. A BMW split-screen widget is separate from Android Auto. |
| Wayline Auto → Live i3 | The readings, icons, illustration and available actions | Android Auto lays out the [pane](https://developer.android.com/design/ui/cars/guides/templates/pane-template) and [grid](https://developer.android.com/design/ui/cars/guides/templates/grid-template), including rotary focus. It can hide pictures or shorten rows. |
| Wayline Auto guiding | Wayline renders its own map, marker, road notices and battery panel | Android Auto supplies the [turn card, ETA, controls and available area](https://developer.android.com/design/ui/cars/guides/templates/navigation-template). |
| Google Maps guiding | Wayline can keep reading BMW data. The optional phone overlay stays on the phone. | Google Maps draws its own map. Android Auto chooses any adjacent cards or widgets. |

**Live i3** can open directly when the paired BMW feed is enabled. Choose **Battery details** or **Find charger** with the controller. Choose **Navigate** on Live i3 for destinations. Opening the vehicle page leaves the current navigator in charge.

<img src="screens/drive-art.png" width="194" alt="15.1 kW leaving the pack with one minute of history"> <img src="screens/charge-art.png" width="194" alt="Charge session with a peak of 48.1 kW"> <img src="screens/tyre-art.png" width="194" alt="Tyre pressures and temperatures"> <img src="screens/pack-art.png" width="194" alt="Battery cell temperatures">

These are the actual pane illustrations with simulated data. The first shows the last minute of power, with blue for energy used and mint for energy returned. The tiny outer markers hold the two peaks. The second shows session time, charge curve and peak after charging is confirmed. Metering is sampled and subject to host refresh limits. Gaps in the feed remain gaps on the chart. Open **Battery details → Pack and tyres** while stopped for individual tyre readings when available.

## Map and battery widget

These captures compare the same simulated Wayline map at 960 and 480 pixels wide. The narrow test keeps current charge and the forecast at the next stop. These are independent size tests. No fixed split or particular dashboard slot is guaranteed.

<a href="screens/map-shared.png"><img alt="Wide map with arrival, power and efficiency" src="screens/map-shared.png" width="528"></a> <a href="screens/map-narrow.png"><img alt="Narrow map with current charge, arrival forecast and MAX" src="screens/map-narrow.png" width="264"></a>

*Map © [OpenStreetMap contributors](https://www.openstreetmap.org/copyright). [Full width](screens/map-drive.png) · [Roadworks](screens/navigation-960.png) · [First charging stop](screens/map-stop.png) · [Regeneration](screens/map-regen.png)*

During Wayline guidance, open **More → Navigation → Map display → Battery panel** (some hosts call Navigation **Navigation options**). Choose **Arrival and reserve**, **Power and efficiency**, **Compact** or **Arrival and power**. On short menus use the battery icon in Map display. A charging stop or a low arrival estimate takes priority over power. The white line marks the target reserve. The mint dot estimates how much charge will be left.

**Green MAX** estimates a steady speed to reach the next confirmed charging stop or destination with the planned reserve. The red ring is a mapped road limit. MAX can equal that limit. Road signs and conditions take priority. The green value needs a fresh, matched position, a live battery reading, a feasible plan and a recent limit from **Mapped speed limits**. Enabling limits sends short road sections to Valhalla. Missing data or an uncertain handoff can hide the estimate.

The separate **Wayline i3 battery** widget below has no map. The host picks a layout for its available space. A tall or wide widget can show MAX instead of miles to reserve. The smallest card can show it on the range line. [Compare widget layouts](../README.md#battery-widget) and [read the Android Auto availability notes](Hybrid.md).

<a href="screens/widget-max.png"><img alt="Wayline battery widget with range MAX, 33 miles left and an estimated 41 percent at the stop" src="screens/widget-max.png" width="252"></a> <a href="screens/widget-trip-wide.png"><img alt="The compact Android widget" src="screens/widget-trip-wide.png" width="396"></a>

For readings while another app is open, first check that **Read from iDrive** shows live data. Select **Car link → Car readings → Keep widget live** on the paired phone. You can stop updates from the phone notification. Adding the widget alone leaves the reader off.

Wayline keeps its map active while the pane is visible, even when the controller is in another pane. When the host hides Wayline, the map releases its own GPS requests and pauses drawing. An active trip can still give directions. The paired reader keeps its history while the Android Auto session exists. If the host closes the session, a trip, the phone screen or **Keep widget live** must still be active to continue reading. The native iDrive service can keep learning without the phone.

For an arrival estimate alongside Google Maps, [send the stop from Wayline](Hybrid.md#hand-over-a-stop-from-wayline). The widget uses Wayline’s estimate for that stop. Google Maps can take a different route.

## Find a charger

- **Without a route**, choose **Find a charger**. Wayline lists up to 50 eligible sites within 100 miles, ordered by straight-line distance from a recent phone fix. Selecting a site proposes a new destination. Confirm before replacing a trip. Direct distance is not a driving distance or proof of reachability.
- **During guidance**, use the charging icon. The list combines proposed or active stops, route matches and verified detour candidates. Filter for all CCS, within reserve, reported free, at least 50 kW or favourites. Choose **Next chargers** to advance beside the map. A full-width list uses its header action. Refresh or widen the search in filters.
- Select a site to inspect arrival charge, target, availability age, extra driving and charging time when known. **Add stop**, **Remove**, **Replace next** and **Use full plan** appear when applicable. The planner rechecks the route, current battery, location and reserves before accepting an edit. Keep the current route if a check fails.
- **No charge needed** means the predicted level on arrival already covers the onward target. A manually added stop can stay in the trip. When a top-up is required the plan shows a departure target and estimated time. A provisional suggestion can change when Wayline calculates the actual route through a charger.
- **Availability unknown** means no usable current report. Positive counts can change and partial counts are lower bounds. A reported zero blocks a new charging recommendation. A static location never proves access, compatible plugs, price or availability. Check the operator. Network power is a site rating. The i3 estimate also applies the car's charge limit.
- **While plugged in with no route**, open **Journey and battery → Battery** on the projected display. A current shared page and a fresh, accurate stationary GPS speed unlock parked details. Positive pack power must persist for a charging session. Check the reason on the Charging screen if the graph is missing. Movement, stale speed or an expired feed stops the live session display. No destination is required.
- During a trip, open **Battery** to see the current energy estimate, the next stop and stationary pack readings where supplied. During a confirmed charge, Wayline can estimate minutes to the target from net pack power. The phone's charging card plots kW and temperature and reports cell voltage spread. **Car link → Car readings** also plots net pack power without a trip. The trace lives in memory for the current connection. Positive readings can also represent regeneration. No action writes to the car or starts or stops charging.

## Directions, maps and music

**Where to?** accepts the host's search input, recent destinations, GB postcodes and latitude/longitude. Voice and keyboard entry depend on the host and parked restrictions. A shared location or navigation intent opens a proposal. The phone also supports search and route review. In the native app, NAV opens the circular dial for a postcode, address or BMW destination. There is no touchscreen requirement.

New installs use a directional arrow. **Journey and battery → Navigation → Map display → Map marker** toggles the same high-angle blue i3 used in native Wayline. The icon follows heading in 2D and 3D. Each app remembers its own choice. Stale positions cannot show an active car marker. Use the host's pan and zoom controls. The renderer requests a hardware canvas and falls back to software when necessary. Android Auto controls the visible area and the instruction panels. The screen captures in the kit show the map surface and phone components. They do not establish a working projection on an i3.

On Android 10 or later, **Pair Wayline → Scan car QR code** joins the car Wi-Fi through Android’s connection dialog. Confirm all six digits separately. You can join manually or use the existing Android Auto hotspot instead. [Privacy and permissions](Privacy.md) explain what is shared.

The phone includes an overview of the UK, detailed coverage around the example M40 corridor, UK, US and French charger lists and GB postcodes. Open **Offline maps** to update one [region](Maps.md) on the phone and optionally transfer to iDrive. The phone verifies a signed catalogue and the full files, checks Manager storage and can export a ZIP for USB. For Drive files tap **Choose map files** and select the ZIP and optional matching WLG. Use **Install on this phone** or **Send to iDrive**. Map updates are explicit. Install them while parked. Large transfers can interrupt readings. Android Auto needs internet to calculate a new route. The car can use uk.wlg independently for offline native directions. Route incidents need a TomTom Traffic Incidents key on the phone. Android Auto uses the saved key only when enabled. Route highlights expire after 330 seconds. Live availability requires supported operator or provider access.

**Car link → Send trip → Send trips automatically** is optional and separate from **Read from iDrive**. It can send a real trip, destination, route geometry, energy settings, traffic, charger reports and progress to native Wayline. The car retains up to three routes. Native estimates show **After planned charge** when they include energy from a stop. At 15 minutes without a fresh plan the saved stop remains visible, with its charging energy and dwell excluded. Android uses measurement timestamps for progress. Position expires at eight seconds and speed at four. Old and out-of-order fixes cannot advance the route. Keep it off if you only want the battery feed.

Sending a stop to Google Maps hands over navigation. Wayline yields voice guidance and follows that stop on its own route. A different Maps destination must be shared again. The optional phone overlay is confined to the handset. A compatible dashboard may show the battery widget. For native iDrive music, keep the BMW source on radio or phone Bluetooth and use the optional YouTube Music link. See [Drive.md](Drive.md).

## Data boundaries and failure checks

Wayline Auto reads the local Manager Companion page at the paired address, 172.16.222.1:8080 or 172.16.224.1:8080. The car and phone clocks must agree within a few seconds. Requests use the Android Keystore pairing key. Local HTTP is unencrypted and these responses do not carry a separate signature. Use a trusted car network. No internet vehicle service is required.

The EV feed contains charge source, percentage, range, outside temperature and available pack voltage, current, cell temperature, voltage spread and wheel data. The feed omits VIN, tyre IDs, route and GPS. Phone location, routing, traffic, search and optional route transfer have separate data use. An app session, Android Auto session, active trip or explicit background widget session can keep the reader active. Adding a widget alone never starts polling.

The optional iDrive navigation link runs in a foreground service with a Stop notification. The phone must identify the trusted car Wi-Fi and be paired. Android location permission is used for network identification. The car supplies the route origin. Public OSRM receives endpoints and the Android geocoder may process text queries. A saved TomTom key enables an optional incident check. Only a matching phone route accepts rounded progress from iDrive. These local messages are separate from EV1 and can be seen by paired Manager clients. The navigation link stops after about 90 seconds without Manager contact. The widget link has its own shorter disconnect timeout. Neither requires projection.

| Parked check | Expected result |
| --- | --- |
| Stop **Send car data** during a trip | The next successful page without readings clears them. A lost link expires within seven seconds of the last car timestamp. Estimates and reserve claims disappear. |
| Leave the battery channel missing or unverified | Charger locations and directions still work. No invented percentage or graph samples. |
| Lose a good location fix | Android Auto suppresses stale guidance and route charger claims. |
| Switch navigators | Wayline stops voice guidance and turn notifications. Use Resume Wayline guidance to return. |
| Stop and restart the native service | Local readings resume at the next fresh speed signal if On. Start sharing again explicitly. |
| Try a damaged replacement map | The last checked phone pack stays available. |

**Evidence.** AndroidX and Robolectric covered the root, transitions, selections, widget reapplication and data expiry. The earlier USB projection used a replay build. Verify the current trusted install, live receiver and actual widget placement on the intended devices before drawing conclusions.
