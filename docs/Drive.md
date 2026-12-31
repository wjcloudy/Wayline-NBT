# Wayline for a UK BMW i3

**NBT 0.5.14 · Wayline Auto 0.87 · parked test build**

Update **wayline-0.5.14.nbt** in Manager. This one package covers the screen, BMW readings, learning, and the route engine. For a phone-free test, add **uk.wlg** under Manager Files and keep an existing UK map pack. For internet routing from the knob, update the optional **Wayline-Auto-0.87.apk** on the phone. No phone is needed for battery, tyres, temperatures or power.

## Which screen do I want?

| On the BMW display | Where each part runs | How it gets its information |
| --- | --- | --- |
| **Wayline in App Manager** | The car draws the native UI and 2D or perspective map. Its service can keep collecting readings while another app is open. | BMW provides local vehicle signals and available positioning. Imported files supply roads, postcodes and charge points. The paired phone handles online routes. A UK road file lets the car calculate directions if the phone is unavailable. |
| **Android Auto → Wayline Auto → Live i3** | One phone app supplies navigation, battery and charger screens. The receiver passes the controller to Android Auto, which lays out the templates. | The native service sends readings over the local Manager connection. The phone supplies GPS, search, route and map data. The Android Auto receiver does not need to publish BMW battery fields. |
| **Google Maps with the battery widget** | Maps guides on the phone. The optional widget is a separate Android RemoteViews panel, shown only if the host offers it. | Same BMW feed. To see an arrival estimate, share the stop via Wayline. An unrelated Maps trip supplies no route data to the widget. |

**One car package, one optional phone APK.** App Manager is the installer and provides the local connection. The Manager phone app is used to manage the car. Wayline Auto includes the companion, widget and projected navigation in one APK. An Android Auto receiver is a separate app in Manager. The existing NBT navigation screen and the receiver take turns owning the display.

## Start on the car

1. Park with the car awake and a stable power supply. Open **Media/Radio → App Manager**. Check that Manager accepts bridge 1.26. The release was checked with [Manager 0.57.4](https://github.com/NBTFoundry/manager/releases/tag/v0.57.4). If Foundry is absent, read its [compatibility](https://nbtfoundry.github.io/compatibility.html) and [installation](https://nbtfoundry.github.io/install.html) information first.
2. On the paired Manager phone open **More → Downloads → Add file**. Select **wayline-0.5.14.nbt** and check the developer, version and permissions. Install it over the earlier Wayline if the identity matches. It has sequence 25. There is no second Core or background package.
3. If prompted about the developer, compare **aac9 9184 8083 eb97** with the key already approved. Only the public file **wayline-public.pem** belongs in **Car → Developer keys**. Stop if the fingerprint differs or Manager refuses compatibility, signature or version. Keep the private key off the phone and the car.
4. Grant Car data and Diagnostics for BMW readings, Files for maps and routes, and Service for background collection. Allow Companion if using the phone link and live settings for Manager overrides where offered. The optional extra speed and range readings use Diagnostics. Check grants again after an update.
5. Start Wayline with other diagnostic tools disconnected. Wait for a fresh BMW speed signal. Check **OPTION → Car readings** and compare Vehicle with the car's instruments. Press on Vehicle for tyres. A resting transmitter can lack a recent sample.
6. Use **Diagnostics** only for a parked, manual read of faults. It does not enable battery readings or clear codes. Dashes indicate missing, expired or unverified readings.

### Choose defaults in Manager

In **App Manager → Wayline → Settings** choose the following. An **app** value follows the preference saved in Wayline. A Manager override takes priority until returned to **app**. These controls cannot enable a car permission or phone sharing.

| Manager option | Suggested for this i3 | Effect |
| --- | --- | --- |
| Start page | **drive**, or **menu** | The other choices are app, car, map and charge |
| When reopened | **resume** | Restore the last eligible view on this service run. Choose start-page for a fixed landing screen |
| Background car readings | **on** | Preserve the basic sampling loop with the viewer closed. Off limits readings to the active viewer |
| Drive or Charging | **on** | Change between those two pages after sustained stationary charging or departure. Other pages keep focus |
| Music tab | **off** unless using the phone music link | Hides the page, tab and MEDIA action. BMW audio continues independently |
| Route source | **auto** | Prefer a ready phone and try UK roads locally if it cannot calculate. Phone and offline force a single source |

Enable **Start with the car** in Manager as well. That starts the collector. Opening the display is a separate action.

### Background collection and sharing

**Car readings** defaults to On. A saved Off survives an upgrade, including an earlier version. A damaged preference prevents automatic diagnostic reads. BMW broadcasts such as outside air can still appear when diagnostics are disabled.

- With Service granted and background readings enabled, the collector can keep running while the native view is minimised or Android Auto owns the screen. Without Service only the viewer polls. Manager can stop a service, the car can sleep and the diagnostic gateway can disappear.
- One reader looks after trip totals and charging detection. Learning, active charging, opt-in sharing and the visible page add the readings they need. Extra page requests expire after you leave. The stationary car still needs a fresh BMW speed heartbeat. If this disappears the diagnostic loop pauses until speed returns. Check **OPTION → Data status** for ages and reporting tyres.
- **Drive → OPTION → Power updates** shows two actual update rates, power sample age and interruptions over 5.5 seconds. Press, turn to **Live** and press to save. Normal requests a power pair every two seconds, Faster every second. Live tries 4 pairs per second in one request per pair or 3 pairs per second with two separate reads. Slow replies and busy gateways reduce the rate. Drive, Battery, the pack inspector and this setting can request the higher rate. The collector returns to Normal in the background.
- On the [rate screen](https://github.com/wjcloudy/Wayline-NBT/releases/download/v0.5.14/Power-rate.png), **Paired** means both pack readings came in one reply. **Separate** means two. **CDS** is the normal BMW speed signal. **CDS + cluster** indicates recent additional speed updates from the instrument cluster. The extra reads only use idle gaps during Live when moving on Drive or checking this setting. They stop when the normal feed is fast, the car stops or power needs the time. A parked check should show CDS alone. The display counts new timestamps, including fresh reports of an unchanged value.
- **Efficiency → OPTION → Learn and save** is independent of phone sharing and works while moving. A complete fresh pair starts the saved profile. It checkpoints about each minute and on orderly closure. A shutdown can discard recent unsaved samples. Idle periods, stale input and speed below 5 mph earn no distance. No artificial two-hour limit applies to local readings or training.
- Enable **OPTION → Send car data** only if you want a session shared with **all** paired Manager phones that have Companion access. There is no session timer. Turn off **Send car data** or end the service to stop it. A large map upload can pause polling. The widget hides stale data and resumes automatically afterwards. A sustained disconnect ends the background widget link after 45 seconds. Older senders that explicitly set an expiry keep that limit. Verify a changing EV1 record under **Car → Wayline → Phone page**. S denotes the pack, X unavailable and C a legacy generic percentage that needs verification. Position and route sharing are separate.
- Use **MENU → Minimise**, then select Android Auto in Manager or use BACK in Manager to return to iDrive. Wayline cannot launch the receiver directly. Check fresh phone values after changing apps. Stale readings must disappear.

### If iDrive takes the screen

BMW can interrupt the display without warning. [Manager 0.60.6](https://github.com/NBTFoundry/manager/blob/v0.60.6/PROTOCOL.md) can pause the viewer, then close it after two minutes. Wayline drops screen-specific requests within about four seconds of a pause. When the display returns, Wayline ignores old controller input and reads fresh values. Set **When reopened → resume** in Manager to restore your last page on the same running service.

For continuous learning, grant **Service**, enable **Start with the car** and keep **Background car readings**, **Car readings** and **Learn and save** on. The [service](https://github.com/NBTFoundry/manager/blob/v0.60.6/docs/service-bridge.md) runs separately while the car supplies fresh signals. If the car sleeps, Manager stops the service or a signal goes stale, Wayline cannot record that gap. Switching off **Background car readings** stops collection and ends phone sharing when the viewer goes away.

## Controller

| Action | Result |
| --- | --- |
| Jog up | Focus the top menu from a page. Turn to browse. Press to open. Down, Left or BACK returns to the original page |
| Turn left beyond Car, or press MENU | Open All pages. The list stops at each end. Turn to choose and press to open. Right jumps groups, Down steps towards Minimise |
| Left or BACK | Cancel the current operation, leave one level or return to the previous page. From any detailed efficiency chart this returns to Contours |
| Turn | Move the highlighted item, zoom the map or adjust the labelled graph axis. On an information page turn to reveal its actions |
| Press | Run the highlighted action. In text entry add the selected character |
| Right and Down | Take the labelled shortcut or change a view. In text entry Right submits and Down changes between ABC and 123. Turn to the mark immediately before A or 0 and press to erase |
| OPTION | Open contextual settings. Hold it for the Control guide. In All pages a short press opens the guide |
| MENU from All pages | Minimise to Manager. The service can continue |
| MAP, NAV, MEDIA, COM | MAP starts at Journey and NAV at Places. Repeating either key cycles Journey, Overview, Places and Chargers. MEDIA opens Music if enabled. COM opens Phone link, then the sharing setting. Manager has to forward these events |

The arrow is the default map marker. **OPTION → Map marker** offers the high-angle i3. Vehicle model selects the i3 or i3s. The controls work without touch. Controller activity counts do not establish raw touchpad gesture support.

### Choosing a Drive layout

Unplug the car and open **Drive**. Jog **Right** to switch between **Instruments** and **Map**. Wayline remembers that choice. **Left** and **BACK** return from the map to your instrument layout. Charging can take over after a session is confirmed.

| View | What you see |
| --- | --- |
| **A1 Road** · default instruments | Power dial, 60-second peaks, tyres and history on the left. Speed, range, torque, temperatures, trip efficiency and recovered energy on the right. |
| **M1 Map** | A map beside speed, two peak readings, current power, a compact scrolling trace, four tyre temperatures and pressures, torque and motor, inverter and cell temperatures. BMW split screen adds range, trip efficiency and recovered energy below. |
| **A4 Panorama** · optional instruments | Speed in the centre, a wide power trace and a row of motor, inverter, cell, efficiency and recovery readings. The map is still M1. |

Jog **Down** in Drive to switch between **Road** and **Panorama**. The cue names the layout you will get. From the shared map, this returns to the selected instruments. To preview and choose in Settings, open **OPTION → Instruments**. Press to edit, turn to compare layouts and press to save. **Left** or **BACK** cancels the edit.

- **On Road and Panorama**, turn to select 30, 60 or 120 seconds of graph history. **On Map**, the trace stays at 60 seconds. Turn left to zoom out and right to zoom in. **Press** opens Trip. Jog **Up** for Menu, then turn past Car to open All pages.
- **Settings → Control icons** offers Frost (C3) and Clear ring (C1). **Button finish** changes named keys such as MENU and NAV. **Colour theme** selects Ice or Ember, including the map. **Highlight style** changes the selected row. Back cancels an edit. Press to save. The native app retains these choices over same-publisher in-place upgrades that keep its data. Manager overrides take precedence for the separate options they cover. Clearing Manager data can remove settings and learned history.
- The battery icon and percentage are white above 30%, orange at 30% or below and red at 10% or below. Dashes mean no fresh reading. The pack temperature on Drive is labelled **Battery**.
- Under **Speed display**, BMW display uses the indicated speed if available. Wayline falls back to Road speed. Trip and training always use road speed.
- **Cabin** uses a single overhead cutaway for each model. It can show three levels of driver seat heating. Press for doors and boot. Turn for Actions. Right opens Drive. Other vehicle and battery views retain their full rotations.
- The instrument views request torque and the motor, inverter, cell and tyre temperatures while visible. Unavailable values show dashes. The 3D vehicle view still uses the brake signal.
- The two peak markers hold the highest measured draw and recovery from the last **60 seconds**. Graphs and instrument tracks ease between received values. Live history follows by up to 0.45 seconds to absorb uneven delivery. Missing intervals remain gaps. No animation supplies the trip computer, peaks or training.

For raw signal sources and refresh targets see [Vehicle data](https://github.com/wjcloudy/Wayline-NBT/blob/v0.5.14/docs/Compatibility.md#refresh-and-speed-sources).

## Pair Wayline on Android

**Keep the NBT Manager app paired. Wayline needs a second pairing of its own.** The apps use separate Android keys. Wayline can suggest the car network when connected, but cannot read the other app's key or confirm its pairing. Each pairing uses one of [four Manager slots](https://github.com/NBTFoundry/manager/blob/main/PROTOCOL.md#L896-L904). Updating the same Wayline installation preserves its own key.

1. Install **Wayline-Auto-0.87.apk** on Android for the companion or Google's desktop head unit. This build uses **dev.wayline.autopreview** and the same local signing certificate as the 0.86 test APK.
2. Park. On iDrive open **NBT Manager → Settings → Pair a phone**. On Android open **Pair Wayline**. Tap **Scan car QR code** on Android 10 or later, scan the Wi-Fi code on iDrive and allow Android to connect. If you already use the hotspot for Android Auto, keep that connection. You can also join manually. Pick **Wi-Fi Direct** or **Car hotspot** to match it. The hotspot is the usual choice during [wireless projection](https://github.com/NBTFoundry/manager/blob/main/docs/android-auto-wifi.md). Allow precise location to identify the Wi-Fi network.
3. Tap **Request code**. Compare all six digits before confirming on iDrive. Tap **Check confirmation** on the phone. In **Car link → Car connection**, choose **Check file access** if sending maps or routes.
4. To see car readings, choose **Settings → Send car data** on iDrive. Choose **Car link → Car readings → Read from iDrive** on Android. Check for Live and compare the percentage with the dashboard. Use trusted car Wi-Fi. The connection is authenticated and unencrypted.
5. To keep readings current under Maps, select **Keep widget live** in Car readings and allow notifications. Stop from the notification. Access ends on revocation or a sustained disconnect. Android may delay widget updates. Check the timestamp and live screen.

### Navigate using the controller

1. On the paired phone open **Car link → Navigate from iDrive → Start iDrive navigation**. Allow the ongoing notification while parked. Pick **Route only** or **Start link**. With a saved TomTom key, **With traffic** also checks for incidents. Leave phone guidance stopped for this mode. You can then lock the phone. **Allow phone review** alone cannot calculate a route.
2. On iDrive open **NAV → Nearby chargers**. Choose a site. Press **Navigate** once to calculate and start. BACK cancels a pending request. Other destinations, including **BMW destination**, get a preview. Press to accept or BACK to decline. BMW must provide a fresh GPS fix. A stale fix, missing file or inactive link is shown explicitly.
3. With Manager set to **auto**, a capable phone is tried first. A missing route session, failure or timeout can use the installed regional road file. A poor road match may still fail. If you leave a calculated route, press to request a new one when offered. Use **NAV → End guidance** to return to 3D free driving. The map uses a neutral marker until movement establishes direction.
4. The car reads BMW position and an available final pin. Turn prompts come from Wayline's route. It cannot mirror BMW's manoeuvre list. The phone uses Android search and public OSRM routing, sending your search or endpoints to those providers. Paired Manager devices can see requests. The optional incident mode sends a route ID and progress in 100 m steps to the phone for TomTom checks about every four minutes. It adds reported delay, with no automatic traffic diversion. Offline routes have no live incidents. End the phone link from its notification.

### Spoken turns

**Settings → Spoken turns** enables English cues for accepted native Wayline guidance. It starts off. Try the short audio example while parked. Keep Wayline in front. Use **Navigate** or accept **Use this route** from a phone calculation or the offline road network. Turn, roundabout and arrival prompts use the route steps. The cues omit street names and suppress repeats, unaccepted previews, expired routes, missing GPS, off-route travel and mirrored phone progress. A second app may also give directions. Check the head unit's actual audio mix before relying on it.

### Destinations from the phone

Set **Settings → Phone navigation** to Wayline or Google Maps. This is the default for future phone trips. Changing it leaves the current trip and iDrive alone.

Start a trip on Android by searching, using the microphone or sharing a place. To send it to native Wayline, start Wayline guidance and wait for a phone GPS fix. Select **Trip → Send to iDrive** and confirm, or open **Car link → Send trip**. Enable **Send trips automatically** there for ongoing progress updates. File access is required. Battery sharing and Android Auto projection are optional. Check the destination on **Journey** in the car.

## Maps and stops

For Drive files, open **Offline maps → Choose map files**. Select one regional ZIP and, if needed, its matching WLG. Keep the ZIP closed. After checking the files on the phone, choose **Send to iDrive** in the parked car. **Install on this phone** updates the phone and Android Auto separately. **Download a map instead** can check for updates without a GitHub account. See [downloads, storage and USB](Maps.md).

The region ZIP and optional road file are separate from the app. The UK map needs about 452 MiB or 1.29 GiB with offline roads. The r2 map ZIP adds elevation. Reuse the matching 27 December road network. Existing r1 maps still work without the new slope display. The quota is not a free-space guarantee. Use **OPTION → Map files** to confirm the region and dates. The UK data includes 8,013 sites and 1,748,497 GB postcode centres. Use phone search for BT addresses. Outside the UK the GB index is ignored.

The routing file is experimental. No guarantee of access, safe turns, current restrictions or accurate arrival times. Check the actual entrance and current signs. Only configured live sources can provide incident or availability reports. The offline charger points are approximate. The demo uses simulated data.

For an arrival prediction with Google Maps, select a destination in Wayline Auto, then send the chosen stop to **Google Maps**. A place can also be shared from Maps into the phone planner. If the destination changes, share the new stop. The estimate comes from Wayline's own matched route, phone location, reserve and car readings. It cannot follow arbitrary Maps reroutes, silently read an active destination or draw a custom overlay on Maps. **End Wayline trip** stops the separate estimate without cancelling Maps.

Choose **Car link → Car readings → Widget gauge** on the phone. The default horizontal bar keeps charge above the line and BMW range below. The other options are Open arc and Vertical bar. The amber mark represents your reserve and the white charging mark represents the target. The smallest tile always uses a horizontal bar. The choice stays on the phone.

Live i3 shows a 60-second power graph and separate peaks for energy going into and out of the pack. While charging it shows the charge curve and session peak. The compact widget has no car, logo, app name or clock. With an active shared leg it shows arrival and reserve. Without a route it switches to pack information. During a confirmed charge it shows charge power and target time when available. Taller slots add the power trace. Phone installation and the presence of a widget do not guarantee an Android Auto dashboard slot.

## Android Auto installation

Use the [Desktop Head Unit](https://developer.android.com/training/cars/testing/dhu) for local projection tests. For real projection of this Android for Cars App Library navigation app, Google requires a [trusted installation](https://developer.android.com/training/cars/testing). The developer switch for unknown sources does not cover this type of app. Building, signing and using the phone companion locally require no Play account.

A private option is [Play Internal App Sharing](https://support.google.com/googleplay/android-developer/answer/9844679?hl=en) through an active authorised developer account. Restrict access to the intended testers. The account must have the app configured and the tester must be eligible. Google accepts a debug APK and re-signs it for sharing. Enable Internal App Sharing in Play Store settings and install from the private link. An internal test track is another supported route. A signing change can require uninstalling the local build, which removes local pairing, maps and preferences. Keep the original data files before switching. No app was submitted to Play as part of this build.

For an inactive developer account, check [your Play Console status](https://play.google.com/console/help/) and [Google’s account policy](https://support.google.com/googleplay/android-developer/answer/11605267). Trusted distribution requires an active developer account. The local companion and native app run independently.

## Music and driving data

Select radio or Bluetooth audio in BMW. The current ARM runner cannot pass raw tuner text to this package. Radio still plays through BMW. The optional Music page supports the phone link. On the phone, **Car link → YouTube Music → Set up track details** requests Android notification access. It is a broad permission. Only grant it if you want the YouTube Music link, then choose **Link YouTube Music** and check the stop notification. The phone remains the audio player. The app cannot change the factory source or guarantee station metadata.

**Charging** and **Battery** distinguish signed pack power, cell voltage spread and thermal readings. The efficiency views learn net energy against speed and outside temperature. Cell temperature is a separate condition. The model fills all 418 cells with estimates. Training shows real distance and how much each estimate uses observations from that cell or its neighbours. A reading is not proof of how much power the battery heater or chiller used. Use the training view to check support before trusting a comparison.

On **Efficiency**, Contours opens first. Turn for outside temperature and jog Down to inspect speed in 5 mph steps. Press or jog Right to cycle through 3D surface, curves, training and cell temperature. A separate live mark follows the current speed and air while you inspect another bin. Training shows sample distance. Previous wide-band history is retained for estimates. [Learn how the model works](Efficiency.md). The free map and Training show estimated slope when moving with a fresh heading and a matching terrain pack.

## End the parked test

Stop phone sharing, widget and music sessions. If you want local collection to stop, turn off **Car readings** and disable Manager startup. Otherwise leave Car readings on for the next trip. If there is a problem, disable Wayline in Manager and use BMW functions. Keep personal data files before uninstalling. Do not force a lower package sequence.

Tests cover the Linux desktop simulator, a Linux ARM runner and Android test hosts. They do not verify a particular BMW firmware, GPU, phone, receiver, split-screen assignment or real-world driving. [Foundry Android Auto](https://github.com/NBTFoundry/nf-android-auto) is experimental. Use this build only for parked evaluation.
