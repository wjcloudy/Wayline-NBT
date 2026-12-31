# Wayline Auto 0.86

**Beta software. Install and use at your own risk.** Parked developer build for a UK BMW i3 120 Ah. Includes the phone planner, Android Auto navigation, charger search, a battery widget and an optional NBT Manager Companion link. Package `dev.wayline.autopreview` installs separately from the earlier Wayline phone app. Map storage, paired key and favourites are separate too.

This is also the companion for native Wayline 0.5.13. On the head unit check **OPTION → Car readings** (automatic unless switched off), then choose **Send car data**. In the phone app, use **Pair Wayline** even if NBT Manager is already paired. Enable **Car link → Car readings → Read from iDrive**. The APK can show car readings and send destinations or updates without projection. See [the guide](https://github.com/wjcloudy/Wayline-NBT/blob/main/docs/Drive.md) and [charger sources and network labels](NETWORKS.md).

Start a Wayline trip on the phone and tap **Trip → Send to iDrive** to send your route. **Settings → Phone navigation** selects the app for new phone trips. To use the iDrive controller for destinations, choose **Car link → Navigate from iDrive → Start iDrive navigation**. Leave phone guidance stopped. This foreground service handles paired Android searches, route requests from BMW GPS and optional incident checks. It needs precise permission for local Wi-Fi identification, an ongoing notification and a trusted link. Route endpoints are shared with public OSRM. A saved TomTom key and explicit incident mode enable checks for a matching accepted route. See [data boundaries](https://github.com/wjcloudy/Wayline-NBT/blob/main/docs/AndroidAuto.md). Open **Offline maps** for [signed regional downloads, transfer limits, offline resend and USB export](https://github.com/wjcloudy/Wayline-NBT/blob/main/docs/Maps.md). **Choose map files** checks one regional ZIP and an optional matching WLG from Drive. Select **Send to iDrive** or **Install on this phone**. Only the native head unit can calculate routes with that network.

## Build locally

Use JDK 21, Android SDK 35 and the Gradle 8.9 wrapper. The Java source level is 17. The app targets API 35 with a minimum of API 26. It uses AndroidX Car App 1.4.0. Set ANDROID_HOME or configure the local SDK in Android Studio. From this directory run the following. On Windows use gradlew.bat.

```sh
bash gradlew :app:testDebugUnitTest :app:assembleDebug :app:bundleDebug :app:lintDebug
```

The optional national-pack test needs the intact UK ZIP and enough free space for a temporary unpacked copy.

```sh
bash gradlew :app:testDebugUnitTest -PwaylineUk=/absolute/path/to/Wayline-UK-20261227-r2.zip
```

Run `node tests/nbt.cjs` and `node tests/auto.cjs` with Playwright and Chromium installed. Set PW to the Playwright module and CHROME to the browser executable if needed. These exercise the phone's HTML components at different widths. The JVM tests run AndroidX templates, a trip with captured data from a simulated i3, route edits, position and energy expiry, offline file replacement and rendering. Look in app/build/auto-checks for the Android captures and the charger template text in finder.json.

## Run and verify

The debug APK is under app/build/outputs/apk/debug. Use the phone and Google's [Desktop Head Unit](https://developer.android.com/training/cars/testing/dhu) for a first projection test. Debug builds use a local development key. Gradle may produce an unsigned bundle in app/build/outputs/bundle/debug. Check signing before using any bundle. Keep keys private.

Run `python3 tools/verify_debug.py --sign-bundle` with the SDK build tools and JDK on PATH. Set `ANDROID_USER_HOME` to the same directory used for Gradle if it differs from `~/.android`. This only signs an unsigned debug bundle with the standard local development key. It checks that both development artifacts verify with the same certificate. Omit `--sign-bundle` for a read-only check.

A real receiver needs [a trusted install for this app category](https://developer.android.com/training/cars/testing#test-real-vehicles). Play Internal App Sharing is one testing option. This developer build has no Google Play approval. No receiver or firmware is bundled. The Car App service must be exported for the host. Its HostValidator checks the caller. Keep that validation enabled.

## How data flows

- NbtLink pairs over the selected vehicle Wi-Fi connection. NbtProtocol signs Manager requests with the per-pairing key. HTTP is limited to the two configured local Manager addresses. Use a trusted network.
- HeadUnitFeed shares the poller between the phone, navigation service and projected session. HuReading checks provenance tags, format, units, field ages and page timestamps. A generic CDS percentage requires manual verification. Losing the feed removes battery forecasts.
- Drive handles navigation, energy use and charging decisions. AutoStops exposes CCS lists, reserve checks and explicit edits. Destination changes, traffic and operator reports depend on the phone network. Unknown availability remains distinct from a reported zero.
- AutoPack and AutoTiles read the bundled UK overview, sample corridor detail and GB postcodes. A verified regional update can replace these locally. The phone retains at most the selected successful download plus temporary work files. The signed catalogue’s verification key is public. The separate signing key belongs outside the repository. Keep wlv, wlc and wlx files uncompressed inside APKs. Map credits are in app/src/main/assets/offline/credits.txt. The companion native source kit contains the processing tools.
- The Android widget shares the same read-only feed. The phone controls its gauge style. The host chooses placement. A user-started foreground service can maintain the link when Maps is visible. Google Maps does not return an active route. Arrival predictions use a matched, deliberately shared stop and Wayline's route. A stale or unmatched leg clears the estimate.
- On a real Android Auto host this navigation app needs a [trusted install](https://developer.android.com/training/cars/testing). For local tests use the normal debug APK with a desktop head unit. The privately signed NBT package uses a separate key.

Keep tests parked. Neither the car's data channels nor simultaneous wireless projection and local phone access have been proven on this i3.
