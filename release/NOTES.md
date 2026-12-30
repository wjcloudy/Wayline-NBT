## BMW i3 · Wayline NBT 0.5.7 and Android 0.82

**Private parked test.** [Install kit](https://github.com/wjcloudy/Wayline-NBT/releases/download/v0.5.7/Wayline-i3-0.5.7-Auto-0.82-Parked.zip) · [Controller guide](https://github.com/wjcloudy/Wayline-NBT/releases/download/v0.5.7/iDrive-controls.png) · [42 screens](https://github.com/wjcloudy/Wayline-NBT/releases/download/v0.5.7/Wayline-NBT.png) · [Controller video](https://github.com/wjcloudy/Wayline-NBT/releases/download/v0.5.7/wayline-motion.mp4) · [Install guide](https://github.com/wjcloudy/Wayline-NBT/blob/v0.5.7/docs/Drive.md)

### Update the car

Install [wayline-0.5.7.nbt](https://github.com/wjcloudy/Wayline-NBT/releases/download/v0.5.7/wayline-0.5.7.nbt) in Manager. One application, sequence 18, bridge 1.26, same key. Check Car data, Diagnostics, Service and Files. Allow Companion for the phone link and live settings for Manager preferences. Choose **Start with the car** and **Background car readings** to keep the collector available behind Android Auto. A saved Off persists. Explicit car sharing is visible to paired Manager phones until stopped or the service exits.

Jog **Up** from any page and turn across the tabs. Turn left past Car for All pages or press MENU. Left and BACK go up one level. MENU from All pages minimises. Hold OPTION for help. Choose the start page, resume behaviour, background readings, automatic Drive and Charging, Music visibility and route source in Manager.

### Choose a route

- **Phone first.** Pair [Wayline Auto 0.82](https://github.com/wjcloudy/Wayline-NBT/releases/download/v0.5.7/Wayline-Auto-0.82.apk). Open **Settings → BMW iDrive → Start iDrive navigation**. Leave Wayline phone guidance stopped. The car supplies GPS and the phone requests an online route from public OSRM. **With traffic** uses a saved TomTom key and rounded progress for incident delays.
- **Offline fallback.** Set Manager **Route source → auto**. Use Files to import [uk.wlg](https://github.com/wjcloudy/Wayline-NBT/releases/download/v0.5.7/uk.wlg) separately alongside the original [UK map ZIP](https://github.com/wjcloudy/Wayline-NBT/releases/download/v0.5.7/Wayline-UK-20261227.zip). If that ZIP is already installed, add just the network. Check **OPTION → Map files → Offline roads**. [Coverage, limitations and OpenStreetMap data licence](https://github.com/wjcloudy/Wayline-NBT/blob/v0.5.7/docs/Maps.md).
- **NAV → Nearby chargers** starts a route with one press on Navigate. Other places get previews. Wayline calculates its own directions from a BMW destination pin if available. **NAV → End guidance** returns to the 3D free map.

### Offline limits

The Nearby list shows straight-line distance. With the 27 December UK data, 987 of 992 CCS pins had an eligible road within 120 m. Wayline calculated **852 of 992** test routes starting at the nearest other CCS pin at least 2 km away. 134 test pairs had no connecting path in the stored network. Check the site entrance, use the phone or retry when parked on a mapped public road. Wayline uses the closest eligible start with a heading preference and does not retry from a different road. [Reproduce the test and read the breakdown](https://github.com/wjcloudy/Wayline-NBT/blob/v0.5.7/docs/Testing.md#uk-charger-coverage).

### Driving data

The service now recovers on fresh moving speed, backs off on transient errors and records power gaps. **Efficiency → OPTION** opens learning. Bars use 5 mph columns. Turn for outside air and check the live marker or Training view. The previous aggregate measurements still inform estimates.

[Verification record](https://github.com/wjcloudy/Wayline-NBT/blob/v0.5.7/release/results.txt). Linux, ARM emulation and Android fixtures passed. No matching QNX or real i3 test. Routing remains experimental. Offline routes lack live traffic, charger availability, lane instructions and automatic charge stops. The debug APK supports the phone companion and desktop tests. Real Android Auto projection needs a trusted install. Keep the vehicle's approved navigation available.
