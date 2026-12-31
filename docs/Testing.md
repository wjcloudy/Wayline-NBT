# Building and testing Wayline

**NBT 0.5.14 · Android 0.87**. Start in the repository root. Use a Linux workspace or WSL for native code. The Java build can also run from Windows with the SDK command-line tools. No BMW firmware is needed for these tests.

## Local pipeline

Before pushing, stage the intended changes and run the [publication checks](https://github.com/wjcloudy/Wayline-NBT/blob/main/docs/Privacy.md#publication-checks). Public CI checks history and attributions before the build, simulator and phone jobs.

The entire check runs locally without GitHub-hosted minutes, a connected phone, signing credentials or BMW firmware. On Windows, install Node 22 with npm, JDK 21 and the Android command-line tools. Point `ANDROID_HOME` at the Windows SDK with `platforms;android-35` and `build-tools;34.0.0`. Use Ubuntu in WSL with the packages under [Build from source](#build-from-source). From the checkout in PowerShell run

```powershell
.\tools\ci\local.ps1
```

The first run downloads the pinned SDK, toolchain, Gradle dependencies and Chromium. Set `CHROME` to an installed Chromium or Edge executable to reuse it. Optional arguments include `-Gradle` for a local Gradle 8.9 executable, `-OfflineGradle` for a populated cache, `-TestJars` for local test dependencies, `-UkZip` for the full UK pack and `-RegionalMaps` for a directory of signed regional file pairs. Missing optional data skips the corresponding full-size tests.

The native step builds the desktop simulator and ARM module, verifies a trial package with a throwaway key and checks its size. It then tests pages, controller input, data collection and routes with simulated inputs. The Android step runs unit and layout tests, lint, APK signing and alignment checks. The last step composes the header from the current captures and checks the illustrated README against the generated files. The debug APK is at `android-auto/app/build/outputs/apk/debug/app-debug.apk`. The unsigned ARM module is `build/wayline.so`. Follow [packaging](#build-and-verify-nbt-packages) to create a signed car update.

On Linux with the same SDK, JDK, Node and native dependencies, use these commands from the repository root.

```sh
bash tools/ci/native.sh
bash android-auto/gradlew -p android-auto :app:testDebugUnitTest :app:lintDebug :app:assembleDebug
"$ANDROID_HOME/build-tools/34.0.0/apksigner" verify android-auto/app/build/outputs/apk/debug/app-debug.apk
"$ANDROID_HOME/build-tools/34.0.0/zipalign" -c 4 android-auto/app/build/outputs/apk/debug/app-debug.apk
npm ci --prefix tools/ci --ignore-scripts --no-audit --no-fund
export PW="$PWD/tools/ci/node_modules/playwright"
tools/ci/node_modules/.bin/playwright install --with-deps chromium
node android-auto/tests/nbt.cjs
node android-auto/tests/auto.cjs
node tools/ci/header.cjs
python3 -B tools/ci/test_guide.py
python3 -B tools/guide.py
python3 -B tools/guide.py --check
```

## Native text and reproducibility

The ARM module contains the size and position of every letter in `wayline.bin`. Build both from the same source. Different Linux font renderers can measure a letter a pixel apart and move every later offset. Ordinary builds read the reviewed Lato masks and measurements in `assets/type.wli`. They do not rasterise fonts. The NBT workflow prints SHA-256 for the module and its screen data together.

To change the text sizes or type, review the font licence before changing `tools/glass.py`. The original masks use Lato 2.015 from Ubuntu, Pillow 12.1.1 and FreeType 2.14.2. For a comparison, run `python3 -B tools/glass.py build/type.wli` with `fonts-lato` installed and compare the result to the committed asset. After a deliberate replacement, review the new fingerprint, rebuild the module and screen data, run `python3 -B tests/glyphs.py` and inspect the simulator captures.

## Hosted checks

CI stages the two [Robolectric Android runtimes](https://robolectric.org/configuring/) before starting the tests. A cached copy is checked on every run. If Maven Central is unavailable the download script tries its Google Cloud mirror. Both copies must match the pinned file sizes and SHA-256 values. The test runner reads the files locally, so a missing runtime fails once during setup.

To prepare the same files on a development machine, run `python3 -B tools/ci/robolectric.py build/aa/test-jars`. Use `--offline` to verify an existing cache without downloading. Supply that directory to the local PowerShell pipeline with `-TestJars`, or pass its absolute path to Gradle with `-PautoTestJars`. Gradle and Android SDK dependencies have their own caches.

Pushes and pull requests use the small test maps in the checkout. Four Android tests that need the complete national and regional downloads are skipped. The job summary reports how many tests ran.

For a release check, open **Actions → Build, test and update guide → Run workflow** on `main` and tick **Verify public downloads and run all regional Android tests**. The companion code fetches the signed public catalogue and about 1.8 GB of map files without a token. It checks the files, repeats the integrity checks offline and passes the same data to Gradle. This run fails if any Android test is skipped or the four map cases are missing. The runner discards the map files. Only test reports, build outputs and simulator captures are uploaded.

The desktop guide uses `--guide-still` to hold the separate charging replay, the heated-seat glow and the example Settings clock steady. Controller input, network deadlines and live animations keep their usual timing outside the guide. The image checks need Pillow. They reuse a previous PNG for tiny colour rounding differences between machines. Any opacity change, any colour change over five levels or a wider change to the image publishes the new capture.

The [workflow](https://github.com/wjcloudy/Wayline-NBT/blob/main/.github/workflows/build.yml) skips all jobs for private repositories. For public builds, a pull request produces a preview. A successful main branch build updates only the marked README sections and the approved images under `docs/screens` if the branch is still at the tested revision. The final job needs permission to write to main. Branch protection may require applying its preview via a pull request instead. No release signing key goes to the runner. Edit `tools/guide.py` for captions, `tools/ci/header.cjs` for composition and [Artwork.md](https://github.com/wjcloudy/Wayline-NBT/blob/main/tools/ci/Artwork.md) for the image source. All captures use test fixtures. For the phone-size PDF, install ReportLab and run `python3 -B tools/ci/quickstart.py` after the screenshot checks. The guide is written to `output/pdf/Wayline-Start.pdf` and also ships in the public workflow preview.

## Run the desktop simulator

With X11 or WSLg, use `bash run.sh`, `bash run.sh --lane` or `bash run.sh --compact --lane`. These use simulated readings. MENU opens the page directory. Hold OPTION for the current Control guide. Keyboard shortcuts are in the desktop source and tests.

## Build from source

Use a Linux path without spaces for development. A recent GNU make with grouped target support and Python 3.11 or later are recommended. These packages cover the desktop and its window tests on Ubuntu.

```sh
sudo apt-get install git ca-certificates make g++ libx11-dev libegl-dev libgles-dev libgl1-mesa-dri \
  python3 python3-pil python3-numpy fonts-lato xvfb xauth xdotool zlib1g-dev openssl unzip
bash tools/sdk.sh
make -s -j4 test
```

The first setup downloads the pinned [SDK 0.29.2](https://github.com/NBTFoundry/sdk/tree/eacb0088501d7a9792f8f5a72b4c65ac287cda1c). It must be available before invoking the Makefile directly. Keep source and resources together. The graphical tests launch private X servers, emulate the controller and write test captures in `previews/`. Set `WAYLINE_PREVIEWS=build/test-previews` to keep captures outside the gallery.

These additional tests use the pinned OBDb i3 cases and real UK data files. For the network test install uk.wlg in build/pack next to the unpacked ZIP. Allow at least 1.4 GB for those installed files. See [the graph builder](Maps.md) to rebuild both national and synthetic roads.

```sh
python3 tests/obdb.py
make test-core REPLIES=build/replies.txt
unzip Wayline-UK-20261227-r2.zip -d build/pack
make test-roads
make test-pack
```

With Node.js, Playwright and Chromium installed, run `node tests/gallery.cjs`. If needed, set `PW` to the Playwright module path and `CHROME` to a Chromium executable. This exercises local files, both marker choices, width changes and direct image links.

For a silent video of the controller tour set FFMPEG to an executable supporting x11grab and run `xvfb-run -a -s "-screen 0 1440x600x24" python3 tools/cockpit_video.py`. The tour uses a simulated vehicle and the real desktop window.

### Instrument and speech tests

The native tests include 60-second rolling power peaks, history gaps, independent polling, cache expiry and stable track interpolation. `tests/service.py` exercises a combined SME reply, rejection with separate reads and a minimised learner. `tests/state.cpp` checks cubic bounds, interrupted motion and a forward-only display clock with simulated jitter. `tests/spoken.cpp` covers route eligibility, replay suppression, cue selection, corrupt data, resampling and stereo output. These tests use local files and private sockets, with no live car connection.

Run `make test-cadence` separately for a 95-second timed comparison. It starts the real desktop window with Road and then Panorama using synthetic inputs. It delays each reply by 10, 40 and 85 ms plus a repeatable pattern of jitter. The second run refuses the first combined request. It checks the sampler's recovery, independent tyre, temperature, motor and power clocks, and suppression of unrelated queries. At the slowest setting it verifies that optional KOMBI speed has yielded to battery replies. The ARM service test also verifies both combined reads and D107 via the SDK diagnostic bridge without a raw MOST grant. These timings illustrate latency sensitivity. The delays do not come from a physical vehicle.

To rebuild the layout comparison and the simulated instrument clip, set up the SDK, build the app, then use the same screenshots directory for Python and Node. Use Playwright Chromium or set `EDGE=1` for an installed Edge browser.

```sh
export WAYLINE_PREVIEWS="$PWD/build/cockpit/captures"
mkdir -p "$WAYLINE_PREVIEWS" output/wayline-drive
xvfb-run -a -s "-screen 0 1440x600x24" python3 tests/drive_views.py
node tools/drive_review.cjs
FFMPEG=ffmpeg xvfb-run -a -s "-screen 0 1440x600x24" python3 tools/drive_motion.py output/wayline-drive/Simulated-Drive.mp4
```

The gallery uses the same rotary input path at 1440 and 960 pixels wide. It covers A1 Road, M1 Map, A4 Panorama, the settings shortcut, save and cancel, and preferences after relaunch. The controls test checks both jog symbols at each width. The video uses timed synthetic Manager packets and simulated positions from the public London to Oxford fixture. The 30 fps capture file is independent of display throughput on NBT hardware. The checked-in instrument paths and English sound pack are installed by `tools/assets.py`. See `tools/instruments.cjs` and `tools/voice_pack.py` for their formats.

### UK charger coverage

Run `make test-uk-chargers` from the root with the December UK pack and road file in build/pack. The optional `WAYLINE_CHARGERS` and `WAYLINE_GRAPH` environment variables accept alternate local file paths. Use the same date for both. When running in WSL, a Linux filesystem is considerably faster for the many small graph reads.

The 27 December 2026 pack contains **8,013** charger records. The offline matcher found an eligible destination road within 120 m for **7,962**, including **987 of 992** tagged CCS. Of all points, 7,562 were within 25 m. This comparison uses the map coordinates only. It cannot prove access to a specific entrance.

For a harder test, each of the 992 CCS pins is a destination. Its start is the nearest other CCS pin at least 2 km away in a straight line. The two coordinates are passed directly to the native route engine with no heading. The test includes car parks, private approaches and unmapped entrances. No coordinates are adjusted to obtain a successful calculation.

| Result | Pairs |
| --- | ---: |
| Route returned | 852 |
| No connecting path | 134 |
| Destination outside 120 m limit | 5 |
| Start outside 65 m limit | 1 |

Each returned route passed endpoint bounds, non-empty shape, distance and time checks. Turn distances were nondecreasing and the final instruction matched the route length. This is a test of selected charger pairs, not an estimate of route success on the road. Duplicate pins, disconnected roads, one-way access, conditional restrictions and unsupported crossings can affect the result. The map directory says nothing about whether a charger is working.

**If a route fails**, check the intended entrance and the BMW GPS fix. A private forecourt may have no usable exit in the data. Retry from a verified public access road when parked, try the phone or use approved navigation. The car will not invent an exit across an unmapped gap. The distance on the Nearby list is straight-line distance. A calculated drive can be much longer, especially where time-dependent roads are omitted.

## Build and verify NBT packages

```sh
bash tools/evo.sh
```

This pins [Manager](https://github.com/NBTFoundry/manager/tree/8bb8696bb7091321833f838ab0c44be06bc669d2), checks out the required submodules, downloads the SDK's checksum-pinned 1.6.0 toolchain and builds the verifier and `build/wayline.so`. The [native module toolchain](https://github.com/NBTFoundry/sdk/blob/eacb0088501d7a9792f8f5a72b4c65ac287cda1c/docs/native-apps.md) can build this payload without BMW firmware or a QNX installation.

To verify the distributed builds, copy the original wayline-0.5.14.nbt file into `release/` alongside its public key. No private key is needed to verify them.

```sh
make verify
bash tests/manager.sh deps/manager release
bash tests/manager-matrix.sh
```

Manager 0.60.6 and 0.57.4 should both accept Wayline's bridge 1.26 requirement. The 0.43.0 check should report an incompatible bridge. The test also verifies a reduced grant and rejection without the required controller. The tests perform no calls to a car.

To sign a changed build use a fresh increasing VER and SEQ in the Makefile and the matching private key outside the checkout. `make package` uses KEY or the owner's configured local key. The verifier checks the result against release/wayline-public.pem. Never ship signing secrets. Update the test record and installation checksums for each new binary.

## Android app

Use JDK 21, Android SDK 35 and the wrapper in android-auto. The Java source level is 17. For all UK tests supply the intact data ZIP. Without it, omit the property. Run inside android-auto.

```sh
bash gradlew :app:testDebugUnitTest :app:assembleDebug :app:lintDebug -PwaylineUk=/absolute/path/to/Wayline-UK-20261227-r2.zip
node tests/nbt.cjs
node tests/auto.cjs
```

For the five-region test pass, add `-PwaylineRegions=/absolute/path/to/map-release-folder` to the Gradle command. Use the complete signed set of paired archives and WLG files from the map release. With a matching LU graph in build/regional/LU run `make test-luxembourg`. The test checks route geometry, two roundabout exits and stored direction after restoring a trip. `make test-core` checks Android and native region parity. The Android offline update tests use real release files and an injected local downloader. They cannot validate cellular service, an on-device transfer from GitHub or actual free space on an EVO.

The wrapper also has a Windows gradlew.bat. The browser tests use Playwright. PW can point to the Playwright module and CHROME to a Chromium executable. AndroidX and Robolectric generate widget and car template checks in app/build/auto-checks. The widget tests exercise multiple dimensions, charge, regen, stale and missing data, route changes, screen reader text, Android parcel transport and all three face styles. A simulated host cannot verify placement on a particular car.

## One parked kit

From the project root, verify the locally built live APK using the SDK's apksigner and zipalign. Compare the signing certificate before offering a direct update. Run the following after verifying native and Android outputs.

```sh
python3 tools/package.py --parked
```

This command uses the signed 0.5.14 file, matching build/wayline.so, build/resources, SDK notices and live Gradle APK. It checks Gradle metadata, rejects a replay APK, verifies Manager's manifest, checks SHA-256 against INSTALL.txt and results.txt, then reads back every ZIP member and link. It does not require a second test APK or an AAB. A new build signed by a different owner must use its own audited fingerprints. The optional private proof generator runs as `node tools/proofs.cjs contact` or `node tools/proofs.cjs auto` after the native captures and Android tests are available in their specified directories. Historical desktop galleries and the old replay package are separate developer resources.

### Test the phone reader through Manager

From the native checkout, run `make test-ui` to generate the simulated Companion page in build/link. Build the Manager test worker as in the section below. With Java 17 or later and the Wayline Auto source kit in `android-auto`, run the following commands. Override the first line if the phone source is unpacked elsewhere.

```sh
AUTO=android-auto/app/src/main/java
javac --release 17 -encoding UTF-8 -d build/auto-worker -sourcepath "$AUTO" tests/AutoWorker.java
python3 tests/auto_worker.py
```

The temporary publisher replays a Linux service page with the current time on Manager's Companion descriptor. The test checks the unauthorised response, matches the six-digit code, pairs a disposable key, reads the battery and tyre values with the Android protocol and checks expiry, revocation and asynchronous shutdown. It only uses Manager's loopback test server. The real Android network selection and hardware Keystore are outside this test.

### Test a display handover

`tests/window.py` switches the same window between 1440 and 960 pixels, checks the heartbeat after SHOW and makes sure that turning the knob behind iDrive cannot change Wayline's page. `tests/service.py` pauses the viewer with background readings on and off. It also sends the signals for Manager's timeout and checks the page on the next launch. The test sends the signals directly and does not time Manager. `tests/arm_runner.py` checks the ARM module's heartbeat and controller after SHOW.

`AutoSessionTest` checks that Android Auto can move the focus to another pane, hide a map, resume it and change the available map area. It checks that guidance for an existing trip can continue while hidden and that a different trip cannot take over in the background.

For the full two-minute timeout, run the optional Linux host test below after building Wayline. It uses Manager 0.60.6's test worker and simulated controller. It checks four short handovers, waits for Manager to retire the paused viewer and opens a new one on the same service. Each pass takes about 135 seconds. This test uses no live diagnostic connection.

```sh
git -C deps/sdk -c url.https://github.com/.insteadOf=git@github.com: submodule update --init --depth 1 third_party/lvgl
export NBT_SDK_DIR="$PWD/deps/sdk"
export NBT_BUILD_DIR="$PWD/deps/manager/build"
make -s -j4 -C deps/manager "$NBT_BUILD_DIR/managerd-test" "$NBT_BUILD_DIR/test-app-host" "$NBT_BUILD_DIR/libfake_dsi.so"
xvfb-run -a -s "-screen 0 1440x600x24" python3 -B -u tests/manager_window.py
```

After the ARM setup below, use `python3 -B -u tests/manager_window.py --arm` for the same check with the built module. Under QEMU, use an absolute path to the emulator and a small translation cache, for example `WAYLINE_ARM_EXEC="/usr/bin/qemu-arm -tb-size 16 -L /path/to/armhf -E LD_LIBRARY_PATH=/path/to/arm-libs"`. The Linux test host limits the emulator and app together to 256 MiB of data. The desktop viewer defaults to two Mesa software rendering workers. Manager's limits are unchanged.

### Check the desktop replay and background feed

Run `xvfb-run -a -s "-screen 0 1440x600x24" python3 -B tests/dhu_replay.py` from the project root. CI also runs this test. It opens an isolated viewer, uses COM twice to select **Send car data**, closes the viewer and checks fresh low, high, charging and driving readings. Nothing is installed on a phone.

For the additional Manager check, build the test worker below and compile the phone reader above. On a Windows machine with WSL, first run `tools/dhu/start-nbt.ps1` in PowerShell. Then run `bash tests/receiver_pair.sh` in WSL. The local worker tests a second foreground app, updates to the Companion feed and removal of consent. End the standalone replay with `Set-Content -LiteralPath build/dhu/live/run.id -Value stopped` in PowerShell.

## Android Auto and Manager interoperability

Build and test the Android project as above. Run these commands in the combined checkout after the core and UK tests. Use a Robolectric android-all JAR with a working org.json. The platform stub android.jar cannot execute these methods.

```sh
python3 tests/android.py android-auto /path/to/android-all.jar --pack Wayline-UK-20261227-r2.zip
make test-transfer test-link
git -C deps/sdk -c url.https://github.com/.insteadOf=git@github.com: submodule update --init --depth 1 third_party/lvgl
make -s -j4 -C deps/manager "$PWD/deps/manager/build/managerd-test"
make test-height
make test-worker JAVA=java UK_ZIP="$PWD/Wayline-UK-20261227-r2.zip"
```

The JVM generates the route, preview, reports and places. `make test-transfer` reads the Android unit test exports for each temperature, weather expiry and a custom vehicle profile. `make test-link` checks actual dial events, verified and unverified BMW readings and fresh versus expired charging stops. The 64 MiB heap check covers ZIP and raw map streaming. The worker test uses Manager's disposable **localhost** fixture, including pairing, signed uploads and byte comparisons of the staged files including the elevation layer. No car credentials or head unit are involved. A separate Manager checkout can be selected with `WAYLINE_MANAGER`. Keep extra space available for the worker's copy. Service tests inject transient diagnostic faults, speed loss and fresh recovery. The accelerated persistence case checks eight hours of repeated and new observations including a simulated 32-bit rollover. The Android worker fixture accepts the separate network when present.

## Linux ARM and simulator checks

After the module, national pack and desktop builds, build the SDK's ARM Linux runner. Set `WAYLINE_ARM_EXEC` on x86-64 to a local qemu-arm command with an ARM hard-float sysroot and the necessary ARM dynamic libraries. On a suitable native ARM host the prefix can be omitted.

```sh
make -C deps/sdk NBT_TOOLCHAIN="$HOME/.cache/wayline/nbt-toolchain-1.6.0" linux-runner
export WAYLINE_ARM_EXEC="qemu-arm -L /path/to/armhf -E LD_LIBRARY_PATH=/path/to/arm-libs"
make test-arm
```

The tests use the SDK's fake GL and audio modes. This tests module loading, ABI, file and controller access, graphics calls and the service. It cannot validate the car's GPU, real processor timing, diagnostic gateway or BMW window manager. The separate [simulator](https://github.com/NBTFoundry/simulator) host tests exercise its own SDL window and event translation. Those tests are independent of Wayline's desktop executable. The fake audio sink checks a non-silent stereo stream for the example prompt. Physical speaker output and interactions with BMW sources still require a parked head-unit check.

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
