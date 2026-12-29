# Wayline Auto 0.78

Private parked developer build for a UK BMW i3 120 Ah. Includes the phone planner, Android Auto navigation, charger search, a battery widget and an optional NBT Manager Companion link. Package `dev.wayline.autopreview` installs separately from the earlier Wayline phone app. Map storage, paired key and favourites are separate too.

The native Wayline 0.5.3 app runs on the head unit. Select **Send car data** there. In the phone app, pair in **Settings → BMW iDrive** and enable **Read from iDrive**. The Android build contains no Bluetooth diagnostic reader. See docs/AndroidAuto.md in the kit or the complete checkout for permissions, clocks and receiver setup.

## Build locally

Use JDK 21, Android SDK 35 and the Gradle 8.9 wrapper. The Java source level is 17. The app targets API 35 with a minimum of API 26. It uses AndroidX Car App 1.4.0. Set ANDROID_HOME or configure the local SDK in Android Studio. From this directory run the following. On Windows use gradlew.bat.

```sh
bash gradlew :app:testDebugUnitTest :app:assembleDebug :app:bundleDebug :app:lintDebug
```

The optional national-pack test needs the intact UK ZIP and enough free space for a temporary unpacked copy.

```sh
bash gradlew :app:testDebugUnitTest -PwaylineUk=/absolute/path/to/Wayline-UK-20261227.zip
```

Run `node tests/nbt.cjs` and `node tests/auto.cjs` with Playwright and Chromium installed. Set PW to the Playwright module and CHROME to the browser executable if needed. These exercise the phone's HTML components at different widths. The JVM tests run AndroidX templates, a trip with captured data from a simulated i3, route edits, position and energy expiry, offline file replacement and rendering. Look in app/build/auto-checks for the Android captures and the charger template text in finder.json.

## Run and verify

The debug APK is under app/build/outputs/apk/debug. Use the phone and Google's [Desktop Head Unit](https://developer.android.com/training/cars/testing/dhu) for a first projection test. Debug builds use a local development key. Gradle may produce an unsigned bundle in app/build/outputs/bundle/debug. Check signing before using any bundle. Keep keys private.

Run `python3 tools/verify_debug.py --sign-bundle` with the SDK build tools and JDK on PATH. Set `ANDROID_USER_HOME` to the same directory used for Gradle if it differs from `~/.android`. This only signs an unsigned debug bundle with the standard local development key. It checks that both development artifacts verify with the same certificate. Omit `--sign-bundle` for a read-only check.

A real receiver needs [a trusted install for this app category](https://developer.android.com/training/cars/testing#test-real-vehicles). Play Internal App Sharing is one testing option. The development artifacts have no public release approval. No receiver or firmware is bundled. The Car App service must be exported for the host. Its HostValidator checks the caller. Keep that validation enabled.

## How data flows

- NbtLink pairs over the selected vehicle Wi-Fi connection. NbtProtocol signs Manager requests with the per-pairing key. HTTP is limited to the two configured local Manager addresses. Use a trusted network.
- HeadUnitFeed shares the poller between the phone, navigation service and projected session. HuReading checks provenance tags, format, units, field ages and page timestamps. A generic CDS percentage requires manual verification. Losing the feed removes battery forecasts.
- Drive handles navigation, energy use and charging decisions. AutoStops exposes CCS lists, reserve checks and explicit edits. Destination changes, traffic and operator reports depend on the phone network. Unknown availability remains distinct from a reported zero.
- AutoPack and AutoTiles read the bundled UK overview, sample corridor detail and GB postcodes. A verified national update can replace these locally. Keep wlv, wlc and wlx files uncompressed inside APKs. Map credits are in app/src/main/assets/offline/credits.txt. The companion native source kit contains the processing tools.
- The optional Android widget is a separate time-stamped view. It needs a compatible widget host. Opening Google Maps hands off a destination. There is no projected overlay or injection of vehicle data into Maps.

Keep tests parked. Neither the car's data channels nor simultaneous wireless projection and local phone access have been proven on this i3.
