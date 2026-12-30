# Wayline for BMW i3 · NBT EVO

**NBT 0.5.6 · Android 0.81 · UK i3 120 Ah · parked developer test**

[Install both from one ZIP](https://github.com/wjcloudy/Wayline-NBT/releases/download/v0.5.6/Wayline-i3-0.5.6-Auto-0.81-Parked.zip) · [Car only](https://github.com/wjcloudy/Wayline-NBT/releases/download/v0.5.6/wayline-0.5.6.nbt) · [Phone APK](https://github.com/wjcloudy/Wayline-NBT/releases/download/v0.5.6/Wayline-Auto-0.81.apk) · [All release files](https://github.com/wjcloudy/Wayline-NBT/releases/tag/v0.5.6)

[27 native screens](https://github.com/wjcloudy/Wayline-NBT/releases/download/v0.5.6/Wayline-NBT.png) · [Widget gauges](https://github.com/wjcloudy/Wayline-NBT/releases/download/v0.5.6/Widget-gauges.png) · [Motion preview](https://github.com/wjcloudy/Wayline-NBT/releases/download/v0.5.6/wayline-motion.mp4)

## Already have Foundry?

Install **wayline-0.5.6.nbt** in NBT Manager. Bridge 1.26 is required. Read [setup, data flow and controls](docs/Drive.md) before the first parked check.

- **Car readings are on by default.** Grant Car data and Diagnostics. Local BMW polling starts after a fresh stationary signal. A saved Off survives app restarts and upgrades. Check **OPTION → Car readings** and **OPTION → Data status**. Leave Phone battery off. No dongle is needed.
- **Background collection** uses the service included in the same car package. Grant Service and enable **Start with the car** in Manager for automatic startup. If a speed signal goes stale, collection waits for a fresh stop.
- **Phone sharing stays off** until you choose **OPTION → Send car data**. It stops after two hours at most. The local collector has no two-hour session limit. Other paired Manager phones with Companion access can read the feed during sharing.
- **One APK** includes phone readings, destination search, route transfer, map updates, Android Auto navigation and a battery widget. In the phone's **Settings → BMW iDrive** pair the link and select **Read from iDrive**. Use **Send current route** or automatic trip transfer. The car still works without the phone.

## Choose the display

| Display | What is available |
| --- | --- |
| Native Wayline | Rotary menu, Drive with power and recovery peaks, vehicle and cabin cutaway, tyres, battery, charging, temperature learning, fault reads, map, UK postcodes, music and phone link |
| Android Auto | Live i3, energy details, charger search, stop planning and navigation. A compatible receiver and [trusted installation](https://developer.android.com/training/cars/testing) are required for projection in a vehicle |
| Maps plus the widget | Charge, BMW range, temperatures and power, with state-dependent charging or trip values. The host chooses which widgets to offer and where. A shared stop gives an independent Wayline estimate. There is no access to an arbitrary active Maps route |

Use MENU for all pages. Turn and press to open a page, tilt for groups or shortcuts and press BACK to return. MENU again minimises the app. Hold OPTION for the context-sensitive Control guide. Choose **Map marker** for the arrow or high-angle i3. The phone's **Widget gauge** offers Horizontal bar, Open arc and Vertical bar.

Download the [UK pack](https://github.com/wjcloudy/Wayline-NBT/releases/download/v0.5.3/Wayline-UK-20261227.zip) separately. [Map coverage](docs/Maps.md) explains how to load the 37,030 vector tiles, 8,013 charging sites and GB postcode index. New routes need the phone. Traffic and live charger reports depend on the configured provider.

## Verification and development

Read [the test record](release/results.txt), [parked checklist](docs/ParkedTest.md), [compatibility](docs/Compatibility.md), [developer build instructions](docs/Testing.md) and [Android project](android-auto/README.md). The [plan](docs/CockpitPlan.md) describes the wider goals. [Artwork](docs/Artwork.md) and the [studio build](tools/studio/README.md) cover the offline vehicle renders.

After setting up the Linux SDK, try the desktop simulator with `bash run.sh`, `bash run.sh --lane` or `bash run.sh --compact --lane`. The simulated trip contains example values. Real readings in the car expire independently. The Linux tests do not establish BMW firmware compatibility, Android Auto dashboard placement or road readiness. Use the vehicle instruments and approved navigation for driving.

## Credits

© [OpenStreetMap contributors](https://www.openstreetmap.org/copyright), ODbL. OS Code-Point Open supplies GB postcodes. See [map credits](docs/Maps.md), [vehicle geometry credit](assets/i3-NOTICE.txt), [Lato](assets/Lato.txt) and [NBTFoundry](assets/NBTFoundry-NOTICE.txt). BMW and iDrive are trademarks of BMW AG. This is an independent private project.
