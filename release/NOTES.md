# Wayline for BMW i3

**Private parked test · NBT EVO 0.5.3 · Wayline Auto 0.78**

With Foundry already installed, check the bridge version in Manager. For bridge **1.26**, download [the combined parked kit](https://github.com/wjcloudy/Wayline-NBT/releases/download/v0.5.3/Wayline-i3-0.5.3-Auto-0.78-Parked.zip), extract it and open **START.html**. The signed Full app includes the service. The public-key fingerprint begins `aac9 9184 8083 eb97`. Check it on iDrive before trusting the key. For bridge **1.23**, use [Core](https://github.com/wjcloudy/Wayline-NBT/releases/download/v0.5.3/Wayline-EVO-0.5.3-Core.zip) instead. The two editions share an identity. Only Full can request direct pack and tyre data.

## What changed

- Both maps start with the arrow and remember your selection. The optional blue i3 uses the same high-angle artwork. The native dashboard has softer transitions, smoother lane and chart edges, and clearer waiting, low-reserve and saved-plan states.
- Guidance rejects stale and reordered positions. Matching now limits implausible advances between parallel roads. Android needs confirmed movement to count a charger as passed.
- The generic BMW CDS percentage stays outside forecasts until separately confirmed in each app. Direct SME readings take priority. Parked actions need fresh speed data. You can always stop sharing.
- Dial previews use the phone’s vehicle profile. NBT consumes the phone’s complete energy estimate without applying a second temperature correction. After 15 minutes without an updated plan, NBT keeps the stop but excludes its energy and dwell.
- Android Auto can show charging, cell and tyre details while parked without a trip. It needs a fresh vehicle feed and reliable stopped GPS speed. Charging also needs sustained pack input.

## First connection

Leave the OBD port empty and **Phone battery** off. In native Wayline use **OPTION → Diagnostics** when granted, then **Send car data** on trusted car Wi-Fi. All approved Manager phones with Companion access can see the readings for up to two hours. Pair Wayline Auto separately and select **Read from iDrive**. Check that SME and the timestamp remain current after MENU and during projection. Stop sharing and diagnostics when finished.

The direct APK is for phone or Desktop Head Unit tests. For in-car projection, use a compatible receiver and a [trusted navigation-app install](https://developer.android.com/training/cars/testing#test-real-vehicles), such as Google Play Internal App Sharing with tester access. Choose the installation channel before pairing. The separate **SIM** app uses synthetic data. No APK belongs on the BMW head unit.

Import the [UK map ZIP](https://github.com/wjcloudy/Wayline-NBT/releases/download/v0.5.3/Wayline-UK-20261227.zip) separately on phone and car. New routes and current traffic or occupancy require online services.

## Verification

68 Android tests, SIM, lint, Linux desktop, ARM runner, Manager bridge and transfer checks passed. The tests included stationary charging with no route, a closed native viewer and a foreground receiver stand-in. The car’s firmware, real signals, wireless projection and live road services still need verification. Use BMW instruments and keep testing parked.

[Parked checklist](https://github.com/wjcloudy/Wayline-NBT/blob/v0.5.3/docs/ParkedTest.md) · [Test record](https://github.com/wjcloudy/Wayline-NBT/blob/v0.5.3/release/results.txt) · [Checksums](https://github.com/wjcloudy/Wayline-NBT/releases/download/v0.5.3/SHA256SUMS.txt)
