## Wayline beta for BMW i3 · NBT 0.5.12 and Android 0.85

**Runs on NBT Manager with Bridge 1.26. Install and use at your own risk.** Test while parked. Check available storage and back up your settings first. Use the car’s own instruments, warnings and approved navigation. Readings and routing are experimental.

[Quick start PDF](https://github.com/wjcloudy/Wayline-NBT/releases/download/v0.5.12/Wayline-Start.pdf) · [Install and key checks](https://github.com/wjcloudy/Wayline-NBT/blob/v0.5.12/release/INSTALL.txt) · [Illustrated guide](https://github.com/wjcloudy/Wayline-NBT/blob/v0.5.12/README.md) · [Test record](https://github.com/wjcloudy/Wayline-NBT/blob/v0.5.12/release/results.txt)

### What to install

1. Use the NBT Manager phone app to install **wayline-0.5.12.nbt**. This one package includes the optional background service. For an upgrade from the same publisher, install over the previous version and retain the app data.
2. Install **Wayline-Auto-0.85.apk** for map transfers, phone planning or the Android Auto interface. This is a development APK. Projection in a real car needs an installation the host trusts. **Pair Wayline** separately, even if you already use the NBT Manager app.
3. Use **Offline maps → Download a map instead** or choose a [regional map ZIP and optional WLG](https://github.com/wjcloudy/Wayline-NBT/releases/tag/maps-20261231). Select **Send to iDrive** for the car. **Install on this phone** updates the phone and Android Auto.

The **Parked.zip** kit contains both installers, the publisher’s public key, instructions and notices. Verify SHA-256 against **SHA256SUMS.txt**. No firmware or private keys are included.

### In this build

- Shared readings have no session timer. They remain opt-in. **All** Manager phones with Companion access can read them while sharing is enabled. Switch off **Send car data** or stop the service to finish.
- A map transfer can pause the phone widget. Older values disappear and polling resumes after the transfer. A sustained disconnection ends the background widget session.
- Public maps require no credentials. The phone verifies the catalogue signature and file hashes. Charger indexes use public map and French government data. The phone checks operator listings separately. Confirm access, prices and availability before travel.
- [Sources and licences](https://github.com/wjcloudy/Wayline-NBT/blob/v0.5.12/NOTICE.md) and [privacy guide](https://github.com/wjcloudy/Wayline-NBT/blob/v0.5.12/docs/Privacy.md) accompany this independent release. No endorsement by BMW, Google or NBTFoundry is implied.
