## Wayline beta for BMW i3 · NBT 0.5.13 and Android 0.86

**Runs on NBT Manager with Bridge 1.26. Install and use at your own risk.** Test while parked. Check available storage and back up your settings first. Use the car’s own instruments, warnings and approved navigation. Readings and routing are experimental.

[Quick start PDF](https://github.com/wjcloudy/Wayline-NBT/releases/download/v0.5.13/Wayline-Start.pdf) · [Install and key checks](https://github.com/wjcloudy/Wayline-NBT/blob/v0.5.13/release/INSTALL.txt) · [Illustrated guide](https://github.com/wjcloudy/Wayline-NBT/blob/v0.5.13/README.md) · [Test record](https://github.com/wjcloudy/Wayline-NBT/blob/v0.5.13/release/results.txt)

### Installation

1. Use the NBT Manager phone app to install **wayline-0.5.13.nbt**. This one package includes the optional background service. For an upgrade from the same publisher, install over the previous version and retain the app data.
2. Install **Wayline-Auto-0.86.apk** for map transfers, phone planning or the Android Auto interface. This is a development APK. Projection in a real car needs an installation the host trusts. **Pair Wayline** separately, even if you already use the NBT Manager app.
3. Use **Offline maps → Download a map instead** or choose a [regional map ZIP and optional WLG](https://github.com/wjcloudy/Wayline-NBT/releases/tag/maps-20261231-r2). Select **Send to iDrive** for the car. **Install on this phone** updates the phone and Android Auto.

The **Parked.zip** kit contains both installers, the publisher’s public key, instructions and notices. Verify SHA-256 against **SHA256SUMS.txt**. No firmware or private keys are included.

### In this build

- Drive and the top bar keep the last fresh reading through brief BMW retries. Old readings still expire. Choose the BMW indicated speed or road speed. The map camera interpolates between fixes.
- Repeat MAP or NAV to cycle through the navigation pages. In Drive, jog Down to switch Road and Panorama. Right swaps instruments and map.
- [Efficiency](https://github.com/wjcloudy/Wayline-NBT/blob/v0.5.13/docs/Efficiency.md) starts with a baseline for all 418 cells. It learns from real pack power, speed changes, outside air and terrain. Training shows actual miles separately.
- For estimated slope, send the **r2 ZIP** to iDrive. A matching r1 road file can stay. Free drive and Training show the angle in degrees and the gradient in percent. Hills also affect offline arrival estimates. The terrain model cannot distinguish road decks, tunnels or buildings.
- [Fast charger data](https://github.com/wjcloudy/Wayline-NBT/blob/v0.5.13/android-auto/NETWORKS.md) covers the UK, USA and France. The lists are built into both apps. The optional [charger files](https://github.com/wjcloudy/Wayline-NBT/releases/download/v0.5.13/Wayline-chargers-20261231.zip) are for manual Manager imports. They do not add offline roads.
- Wayline Auto can scan the Manager Wi-Fi QR code on Android 10 and later. Confirm the matching six digits to pair. Phone OBD input has been removed.
- Shared readings have no session timer. They remain opt-in. **All** Manager phones with Companion access can read them while sharing is enabled. Switch off **Send car data** or stop the service to finish.
- A map transfer can pause the phone widget. Older values disappear and polling resumes after the transfer. A sustained disconnection ends the background widget session.
- Public maps require no credentials. The phone verifies the catalogue signature and file hashes. Charger indexes use public map and French government data. The phone checks operator listings separately. Confirm access, prices and availability before travel.
- [Sources and licences](https://github.com/wjcloudy/Wayline-NBT/blob/v0.5.13/NOTICE.md) and [privacy guide](https://github.com/wjcloudy/Wayline-NBT/blob/v0.5.13/docs/Privacy.md) accompany this independent release. No endorsement by BMW, Google or NBTFoundry is implied.
