# Wayline for BMW i3 · NBT EVO

**NBT 0.5.9 · Android 0.82 · UK i3 120 Ah · parked developer test**

[Install both from one ZIP](https://github.com/wjcloudy/Wayline-NBT/releases/download/v0.5.9/Wayline-i3-0.5.9-Auto-0.82-Parked.zip) · [Car only](https://github.com/wjcloudy/Wayline-NBT/releases/download/v0.5.9/wayline-0.5.9.nbt) · [Phone APK](https://github.com/wjcloudy/Wayline-NBT/releases/download/v0.5.9/Wayline-Auto-0.82.apk) · [All release files](https://github.com/wjcloudy/Wayline-NBT/releases/tag/v0.5.9)

[Controls](https://github.com/wjcloudy/Wayline-NBT/releases/download/v0.5.9/iDrive-controls.png) · [48 native screens](https://github.com/wjcloudy/Wayline-NBT/releases/download/v0.5.9/Wayline-NBT.png) · [Widget gauges](https://github.com/wjcloudy/Wayline-NBT/releases/download/v0.5.9/Widget-gauges.png) · [Motion preview](https://github.com/wjcloudy/Wayline-NBT/releases/download/v0.5.9/wayline-motion.mp4)

[Compare all Drive layouts](https://github.com/wjcloudy/Wayline-NBT/releases/download/v0.5.9/Wayline-Drive.html) · [Full width](https://github.com/wjcloudy/Wayline-NBT/releases/download/v0.5.9/Drive-wide.png) · [BMW split screen](https://github.com/wjcloudy/Wayline-NBT/releases/download/v0.5.9/Drive-split.png) · [Simulated instruments in motion](https://github.com/wjcloudy/Wayline-NBT/releases/download/v0.5.9/Simulated-Drive.mp4)

## Already have Foundry?

Install **wayline-0.5.9.nbt** in NBT Manager. Bridge 1.26 is required. Read [setup, data flow and controls](docs/Drive.md) before the first parked check.

Open **Drive**. Jog **Down**, turn through the 16 instrument layouts and press to save. **Right** switches the map on or off. Try Orbit with tyres and motor output or Vector with G-force. The separate power and regeneration peaks cover 60 seconds. **Efficiency** opens at Contours. The bar chart has been retired.

For faster readings choose **Drive → OPTION → Power graph → Live**. Check the [measured power and speed rates](https://github.com/wjcloudy/Wayline-NBT/releases/download/v0.5.9/Power-rate.png). **Paired** means the car returned pack voltage and current together. **Separate** means Wayline reads them individually. **CDS + cluster** means the speed dial recently used a read-only instrument-cluster speed as well as BMW’s standard feed. Diagnostics also provides BMW range. See [signal sources and limits](docs/Compatibility.md#refresh-and-speed-sources). The rates shown are from simulation. No extra MOST grant is needed.

**Settings → Spoken turns** adds optional English cues for accepted native routes, including offline routing, while the screen is open. Check audio while parked. The 0.82 APK and UK map files are unchanged.

- **Car readings are on by default.** Grant Car data and Diagnostics. Local BMW polling starts after a fresh speed signal. A saved Off survives app restarts and upgrades. Check **OPTION → Car readings** and **OPTION → Data status**. Leave Phone battery off. No dongle is needed.
- **Background collection** uses the same package. Grant Service, enable **Start with the car** and leave **Background car readings** on. Fresh speed, pack power and outside temperature can train the saved profile while another app owns the screen. A stale heartbeat pauses readings until speed is fresh again.
- **Phone sharing stays off** until you choose **OPTION → Send car data**. It lasts until stopped or the service exits. Check all paired Manager phones with Companion access and use trusted car Wi-Fi. No two-hour cutoff applies to local collection or the new EV feed.
- **One APK** includes phone readings, destination search, route transfer, map updates, Android Auto navigation and a battery widget. In the phone's **Settings → BMW iDrive** pair the link and select **Read from iDrive**. Use **Send current route** or automatic trip transfer. The car still works without the phone.
- **For knob-controlled phone routes**, pair the APK and choose **Settings → BMW iDrive → Start iDrive navigation**. Select a charger to navigate, or preview another destination. With a saved TomTom key, optional incident checks can update the delay during guidance. Android Auto projection is independent.

## Choose the display

| Display | What is available |
| --- | --- |
| Native Wayline | Rotary menu, Drive with power and recovery peaks, vehicle and cabin cutaway, tyres, battery, charging, temperature learning, fault reads, map, UK postcodes, music and phone link |
| Android Auto | Live i3, energy details, charger search, stop planning and navigation. A compatible receiver and [trusted installation](https://developer.android.com/training/cars/testing) are required for projection in a vehicle |
| Maps plus the widget | Charge, BMW range, temperatures and power, with state-dependent charging or trip values. The host chooses which widgets to offer and where. A shared stop gives an independent Wayline estimate. There is no access to an arbitrary active Maps route |

Jog up for the tabs. Turn the controller to choose, press to open and jog down to return. Turn left past Car or use MENU for All pages. Left and BACK go up one level. MENU from All pages minimises to Manager. Hold OPTION to see the current actions. The arrow is the default map marker. In Manager, choose a start page, resume behaviour, background collection, automatic Drive and Charging, the Music tab and route source.

For the car, pair the [UK map and search ZIP](https://github.com/wjcloudy/Wayline-NBT/releases/download/v0.5.7/Wayline-UK-20261227.zip) with the separate [offline road file](https://github.com/wjcloudy/Wayline-NBT/releases/download/v0.5.7/uk.wlg). The original ZIP remains valid. Use Manager Files or **Send UK files to iDrive**. See [coverage, storage and data licences](docs/Maps.md). The **auto** setting prefers the phone and can fall back to an experimental local road search. BMW supplies position and, when exposed, the destination pin. Wayline supplies the directions. Offline estimates exclude traffic, live availability, automatic charging stops and current restrictions. See [UK charger coverage](docs/Testing.md#uk-charger-coverage) for measured limitations. Use official guidance and signs for driving.

## Verification and development

Read [the test record](release/results.txt), [parked checklist](docs/ParkedTest.md), [compatibility](docs/Compatibility.md), [developer build instructions](docs/Testing.md) and [Android project](android-auto/README.md). The [plan](docs/CockpitPlan.md) describes the wider goals. [Artwork](docs/Artwork.md) and the [studio build](tools/studio/README.md) cover the offline vehicle renders.

After setting up the Linux SDK, try the desktop simulator with `bash run.sh`, `bash run.sh --lane` or `bash run.sh --compact --lane`. The simulated trip contains example values. Real readings in the car expire independently. The Linux tests do not establish BMW firmware compatibility, Android Auto dashboard placement or road readiness. Use the vehicle instruments and approved navigation for driving.

## Credits

© [OpenStreetMap contributors](https://www.openstreetmap.org/copyright), ODbL. OS Code-Point Open supplies GB postcodes. See [map credits](docs/Maps.md), [vehicle geometry credit](assets/i3-NOTICE.txt), [Tabler icons](assets/Tabler-LICENSE.txt), [OBDb signal credits](assets/Readings-NOTICE.txt), [Lato](assets/Lato.txt) and [NBTFoundry](assets/NBTFoundry-NOTICE.txt). BMW and iDrive are trademarks of BMW AG. This is an independent private project.
