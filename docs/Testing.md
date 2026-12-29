# Wayline NBT build and test guide

Version 0.5.3 was built on Linux x86-64 under WSL2 with Ubuntu 26.04. The [test record](../release/results.txt) distinguishes desktop rendering, the ARM Linux runner, local Manager checks and the outstanding vehicle tests. See [Setup](Setup.md) for the controller and [Maps](Maps.md) for the separate UK data.

## Run the desktop kit

Extract **Wayline-0.5.3-Desktop-Source.zip** with its subdirectories intact. In Windows, use **Launch Wayline.cmd** with WSLg. A Linux X11 desktop also works. From Wayline-i3 run these individually, closing the window with Escape between runs.

```sh
bash run.sh --lane
bash run.sh --lane --compact
WAYLINE_CPU_MAP=1 bash run.sh --lane
```

The first two use the available EGL and OpenGL ES path. The third forces software map projection. WSLg and Xvfb may use Mesa software rendering. The prebuilt executable needs compatible Linux libraries. If necessary, check `ldd build/wayline` and rebuild it locally. If unpacking on Linux dropped permissions, run `chmod +x build/wayline`.

On the lane example try **O → Enter → Right → Enter → Backspace**. With a fresh profile the arrow is already visible. This sequence selects the high-angle i3 on both the lane graphic and the map. Quit and restart. The i3 should remain selected. Repeat the sequence to restore the arrow. In an edit press Backspace in place of the second Enter to cancel. Use `WAYLINE_DESKTOP_PREFS=/your/test/folder` for a separate profile. The gallery is independent of the real preference.

## Build from source

Use a Linux path without spaces for development. A recent GNU make with grouped target support and Python 3.11 or later are recommended. These packages cover the desktop and its window tests on Ubuntu.

```sh
sudo apt-get install git ca-certificates make g++ libx11-dev libegl-dev libgles-dev libgl1-mesa-dri \
  python3 python3-pil python3-numpy fonts-lato xvfb xauth xdotool zlib1g-dev openssl unzip
bash tools/sdk.sh
make -s -j4 test
```

The first setup downloads the pinned [SDK](https://github.com/NBTFoundry/sdk/tree/cc79fbdf0afd2ec16b7bcc3ea38d1556feef0e24). It must be available before invoking the Makefile directly. Keep source and resources together. The graphical tests launch private X servers, emulate the controller and write test captures in `previews/`. Set `WAYLINE_PREVIEWS=build/test-previews` to keep captures outside the gallery.

The following tests are optional. The first fetches recorded i3 cases from a pinned OBDb revision. The remaining map checks use the full data file and need approximately 410 MB of additional working space.

```sh
python3 tests/obdb.py
make test-core REPLIES=build/replies.txt
unzip Wayline-UK-20261227.zip -d build/pack
make test-pack
```

With Node.js, Playwright and Chromium installed, run `node tests/gallery.cjs`. If needed, set `PW` to the Playwright module path and `CHROME` to a Chromium executable. This exercises local files, both marker choices, width changes and direct image links.

## Build and verify NBT packages

```sh
bash tools/evo.sh
```

This pins [Manager](https://github.com/NBTFoundry/manager/tree/107cb9595957fd72d36453b900face69227aedc1), checks out the required submodules, downloads the SDK's checksum-pinned 1.6.0 toolchain and builds the verifier and `build/wayline.so`. The [native module toolchain](https://github.com/NBTFoundry/sdk/blob/cc79fbdf0afd2ec16b7bcc3ea38d1556feef0e24/docs/native-apps.md) can build this payload without BMW firmware or a QNX installation.

To verify the distributed builds, copy both original .nbt files into `release/` alongside their public key. No private key is needed to verify them.

```sh
make verify
bash tests/manager.sh deps/manager release
```

The second command compiles a check against the same Manager's grant library. Repeat with a separate Manager 0.43.0 checkout to verify the Core requirement and expected Full refusal. Use that release's own SDK revision `1f5d80e9dbb338fc4f04b935178fa97714adef05`, its submodules and its own nbt-verify build. Pass the other checkout's path as the first argument. Alternatively run `bash tests/manager-matrix.sh` to fetch v0.43.0 and v0.57.4, check each SDK pin, build each local verifier and exercise the two package grants. These tests contact no car.

**Signing a new build** needs the matching private key outside this tree. `make package` uses `KEY` or the local file `~/.nbt/wayline-key.pem`. Choose fresh, increasing CORE_SEQ and SEQ values above the highest deployed sequence and update the version before signing a changed app. The verifier checks the result against the public key in this checkout. A new key represents a separate trust decision and cannot sign an update under the old identity. Never put private keys in the repository or a ZIP. For a private redistribution, update the instructions, hashes, notices and test record first. `python3 tools/package.py` verifies the signed pair and assembles the NBT, desktop and screenshot archives from an explicit file list.

## Wayline Auto 0.78

Open the separate Android Auto source kit, or the android-auto directory in a complete checkout. Use Android SDK 35, JDK 21 and the included Gradle wrapper. Use an absolute path to the national map ZIP to include the optional full-pack test.

```sh
bash gradlew :app:testDebugUnitTest :app:assembleDebug :app:bundleDebug :app:lintDebug -PwaylineUk=/path/to/Wayline-UK-20261227.zip
python3 tools/verify_debug.py --sign-bundle
node tests/nbt.cjs
node tests/auto.cjs
```

The two WebView checks use Playwright with Chromium. PW may be an absolute path to the Playwright module and CHROME may point to a locally installed Chrome. The JVM suite uses the AndroidX Car App test host, Robolectric API 34, Android graphics and a Companion page captured in the Linux SDK service test. It exercises the Manager request through a local response fixture, navigation, host handoff, charge planning and stale data. The renderer and widget captures are in app/build/auto-checks. The three finder JSON files in that folder contain AndroidX charger text and actions, including a 25% starting level and a route that requires a top-up. These checks do not connect to a physical Android Auto receiver, Wi-Fi or an ECU. See [Android Auto](AndroidAuto.md).

### Offline walkthrough

The [interactive preview](../previews/auto/index.html) uses test renders and template text. Run `python3 tools/capture_auto.py /path/to/Wayline-Auto` after the Android and WebView tests to refresh eight template states and eighteen images. Then run `node tests/auto-preview.cjs`. The script checks the simulation, keyboard controls, offline loading, chart selection, and six browser widths. It also accepts the path to the single-file HTML walkthrough.

### Verify the archives

For a check of the extracted Linux demo in a disposable folder, run the following in the native checkout after packaging.

```sh
LIBGL_ALWAYS_SOFTWARE=1 xvfb-run -a -s '-screen 0 1440x600x24' python3 tests/desktop_kit.py Wayline-0.5.3-Desktop-Source.zip
```

For both phone kits, use one build of `android-auto`. Add Android build-tools and JDK binaries to PATH. The verification command above can sign an unsigned debug bundle with the standard local debug keystore and checks it against the APK. Use the same ANDROID_USER_HOME for SIM and the live build. From the combined checkout run these commands after the native captures, with the version, test record and package digests current.

```sh
python3 tools/dhu/prepare.py
(cd android-auto && bash gradlew -p ../build/dhu/sim :app:testDebugUnitTest :app:assembleDebug)
python3 tools/capture_auto.py android-auto
python3 tools/stage_auto.py
python3 tools/package.py --parked
python3 tools/package_auto.py
python3 tools/package_live.py
python3 tools/verify_release.py
```

Extract the combined parked kit into an empty folder. Run `node tests/parked-kit.cjs /path/to/extracted/START.html` and `node tests/auto-preview.cjs release/Wayline-Auto-0.78.html` to check offline navigation, image sizes and the package links.

The staging step checks version, package identity and the replay data boundary. The archive check compares both kits with the fresh APK, checks the bundle, all Android sources, the native pair, desktop source, galleries and UK package. Only the native public key belongs in Git. A fresh checkout will have its own debug key unless you already have the matching local development environment.

### Test the phone reader through Manager

From the native checkout, run `make test-ui` to generate the simulated Companion page in build/link. Build the Manager test worker as in the section below. With Java 17 or later and the Wayline Auto source kit in `android-auto`, run the following commands. Override the first line if the phone source is unpacked elsewhere.

```sh
AUTO=android-auto/app/src/main/java/dev/wayline
javac --release 17 -encoding UTF-8 -d build/auto-worker tests/AutoWorker.java "$AUTO/NbtProtocol.java" "$AUTO/HuReading.java"
python3 tests/auto_worker.py
```

The temporary publisher replays a Linux service page with the current time on Manager's Companion descriptor. The test checks the unauthorised response, matches the six-digit code, pairs a disposable key, reads the battery and tyre values with the Android protocol and checks expiry, revocation and asynchronous shutdown. It only uses Manager's loopback test server. The real Android network selection and hardware Keystore are outside this test.

## Android Auto and Manager interoperability

Build and test the Android project as above. Run these commands in the combined checkout after the core and UK tests. Use a Robolectric android-all JAR with a working org.json. The platform stub android.jar cannot execute these methods. The built-in synthetic meter fixture also exercises the older phone-to-car direction without a separate checkout or a dongle. Only the optional legacy encoder comparison in tests/LegacyMeter.java uses Wayline Android 0.76.

```sh
python3 tests/android.py android-auto /path/to/android-all.jar --pack Wayline-UK-20261227.zip
make test-transfer test-link
git -C deps/sdk -c url.https://github.com/.insteadOf=git@github.com: submodule update --init --depth 1 third_party/lvgl
make -s -j4 -C deps/manager "$PWD/deps/manager/build/managerd-test"
make test-worker JAVA=java UK_ZIP="$PWD/Wayline-UK-20261227.zip"
```

The JVM generates the route, preview, reports and places. `make test-transfer` reads the Android unit test exports for each temperature, weather expiry and a custom vehicle profile. `make test-link` checks actual dial events, the older battery relay, verified and unverified BMW readings and fresh versus expired charging stops. The 64 MiB heap check covers ZIP and raw map streaming. The worker test uses Manager's disposable **localhost** fixture, including pairing, signed uploads and byte comparisons of all seven files. No car credentials or head unit are involved. A separate Manager checkout can be selected with `WAYLINE_MANAGER`. Keep extra space available for the worker's copy.

## Linux ARM and simulator checks

After the module, national pack and desktop builds, build the SDK's ARM Linux runner. Set `WAYLINE_ARM_EXEC` on x86-64 to a local qemu-arm command with an ARM hard-float sysroot and the necessary ARM dynamic libraries. On a suitable native ARM host the prefix can be omitted.

```sh
make -C deps/sdk NBT_TOOLCHAIN="$HOME/.cache/wayline/nbt-toolchain-1.6.0" linux-runner
export WAYLINE_ARM_EXEC="qemu-arm -L /path/to/armhf -E LD_LIBRARY_PATH=/path/to/arm-libs"
make test-arm
```

The tests use the SDK's fake GL and audio modes. This tests module loading, ABI, file and controller access, graphics calls and the service. It cannot validate the car's GPU, real processor timing, diagnostic gateway or BMW window manager. The separate [simulator](https://github.com/NBTFoundry/simulator) host tests exercise its own SDL window and event translation. Those tests are independent of Wayline's desktop executable.

## Matching firmware for a full EVO simulation

The [simulator setup instructions](https://github.com/NBTFoundry/simulator#set-up) require the complete **opt** and **etc** trees from the same NBT EVO installation. For a faithful test use an authorised backup of the actual unit and software build. Preserve the directory structure and links. The photographed NBTevo_P software line and Europe EVO map version alone cannot reproduce the firmware. The setup guide specifies the input folders. It gives no public matching EVO download or unit extraction procedure. A BMW map USB, an SDK checkout and PSdZData instructions for other targets do not provide these two EVO trees.

Use a licensed **QNX SDP 6.5 SP1 for Linux** on the simulator's supported Linux x86-64 host. Keep firmware and the proprietary toolchain outside the repository. For example, place the two firmware directories side by side at `~/my-nbt-evo/opt` and `~/my-nbt-evo/etc`. Use `~/qnx650` as the parent of host and target or supply the documented environment script. From the Wayline checkout run the read-only check.

```sh
bash tools/evo-check.sh ~/my-nbt-evo ~/qnx650
```

It checks for a readable HmiMain3D, opt/sys, someip.conf and the toolchain layout. It cannot prove that the files match or are complete. Then, **from a trusted NBTFoundry simulator checkout** with the upstream prerequisites installed, follow its current instructions.

```sh
./setup.sh --qnx ~/qnx650 --firmware ~/my-nbt-evo --units evo
./bin/nbt-sim up
```

This step has not been run here. The owner's matching backup and QNX installation are absent. Confirm the Manager version and app launch inside that environment before any parked hardware tests. Even a successful QNX session cannot substitute for the i3's actual sensors or the owner's Android phone.
