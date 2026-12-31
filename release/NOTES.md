## Wayline 0.5.14 and Android 0.87 for the BMW i3

**Beta for NBT Manager on NBT EVO.** Install and test while parked. Use at your own risk. Follow the car's instruments, warnings, road signs and approved navigation. The checks for this release used simulators and test data.

[Download both apps and instructions](https://github.com/wjcloudy/Wayline-NBT/releases/download/v0.5.14/Wayline-i3-0.5.14-Auto-0.87-Parked.zip) · [Quick start PDF](https://github.com/wjcloudy/Wayline-NBT/releases/download/v0.5.14/Wayline-Start.pdf) · [Illustrated guide](https://github.com/wjcloudy/Wayline-NBT/blob/v0.5.14/README.md) · [Checksums](https://github.com/wjcloudy/Wayline-NBT/releases/download/v0.5.14/SHA256SUMS.txt)

### Install or update

1. In the NBT Manager phone app, open **More → Downloads → Add file**. Select [wayline-0.5.14.nbt](https://github.com/wjcloudy/Wayline-NBT/releases/download/v0.5.14/wayline-0.5.14.nbt). Back up settings and check the [publisher key and permissions](https://github.com/wjcloudy/Wayline-NBT/blob/v0.5.14/release/INSTALL.txt). Update in place when the publisher matches. The optional background service is included.
2. For map transfers, trip planning and live readings on Android, install [Wayline-Auto-0.87.apk](https://github.com/wjcloudy/Wayline-NBT/releases/download/v0.5.14/Wayline-Auto-0.87.apk). Existing Wayline pairings can stay. For first use choose **Pair Wayline** even if NBT Manager is paired. On Android 10 or later you can scan the Wi-Fi QR code, then match the six digits on both screens.
3. Keep your [r2 map and matching routing file](https://github.com/wjcloudy/Wayline-NBT/releases/tag/maps-20261231-r2). For a new map choose **Offline maps → Download a map instead**. Use **Send to iDrive** for the car or **Install on this phone** for Android and Android Auto.

### What's changed

- **Smoother guidance.** The camera follows approaching bends and eases through changes in compass heading. The animation is separate from confirmed progress and turn timing. Watch the simulated [NBT drive](https://github.com/wjcloudy/Wayline-NBT/releases/download/v0.5.14/Wayline-NBT-corners.mp4) and [Android Auto drive](https://github.com/wjcloudy/Wayline-NBT/releases/download/v0.5.14/Wayline-Auto-corners.mp4).
- **Live i3.** See signed battery power, a minute of history and peaks for both directions. During charging, the panel switches to the session curve. There are detail views for tyres and battery temperatures. Android Auto controls which graphics fit.
- **Wayline navigation.** Choose the battery panel in **More → Navigation → Map display**. Green MAX estimates a steady speed to arrive with the planned reserve when the route, position, battery and road limit are current. Always follow road signs and conditions.
- **Reliability.** The selected charger stays selected when results reorder. Updated map files reload even when dates and sizes match. Improved interrupted charge handling, reconnects, route timing and controller navigation.
- **Switching apps.** When iDrive takes the display, Wayline drops screen-only requests and ignores old knob movements on return. The separate service can keep learning with **Background car readings** on. A hidden Android Auto map releases its GPS listener while existing guidance continues.
- **Compatibility.** Built with [NBT App SDK 0.29.2](https://github.com/NBTFoundry/sdk/releases/tag/v0.29.2). The package still requires Bridge 1.26. The Manager 0.60.6 and 0.57.4 verifiers accepted it. Manager 0.43.0 correctly refused it. See the [test record](https://github.com/wjcloudy/Wayline-NBT/blob/v0.5.14/release/results.txt).

### Phone sharing and Android Auto

Car data sharing is optional. **All** paired phones with Companion access can read the feed while it is on, including when Wayline is minimised. Turn off **Send car data** or stop the service to end sharing. Use a trusted local network.

This is a development APK for the phone and desktop tests. In-car projection requires an installation trusted by the Android Auto host. The map battery panel is on **Wayline's own map**. The floating Google Maps card stays on the phone. Android Auto controls whether it can display a separate battery widget beside Maps. See [display examples and limits](https://github.com/wjcloudy/Wayline-NBT/blob/v0.5.14/docs/AndroidAuto.md).

[Sources and licences](https://github.com/wjcloudy/Wayline-NBT/blob/v0.5.14/NOTICE.md) · [Privacy](https://github.com/wjcloudy/Wayline-NBT/blob/v0.5.14/docs/Privacy.md) · [Optional charger imports](https://github.com/wjcloudy/Wayline-NBT/releases/download/v0.5.14/Wayline-chargers-20261231.zip). Map data © [OpenStreetMap contributors](https://www.openstreetmap.org/copyright). Independent project with no endorsement by BMW, Google or NBTFoundry.
