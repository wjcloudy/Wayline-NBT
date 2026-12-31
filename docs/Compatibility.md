# NBT EVO compatibility and vehicle data

For **Wayline 0.5.12** use a Manager that grants bridge **1.26**. Package sequence 23 is a single update with the same Wayline identity. The [0.57.4 verifier](https://github.com/NBTFoundry/manager/releases/tag/v0.57.4) accepted the signed app and capability requests locally. Manager [0.43.0](https://github.com/NBTFoundry/manager/releases/tag/v0.43.0) only provides bridge 1.23 and correctly refused this build. Prior Core and Full choices belong to [0.5.3](https://github.com/wjcloudy/Wayline-NBT/tree/v0.5.3). The map release, NBTevo_P software line and model year do not by themselves establish compatibility.

Open [Drive.md](Drive.md) for the current installation and defaults. Show, controller and runner are mandatory. The signed manifest requests optional status, files, car-data, diag, companion, service, number-keys and live-settings. Missing access limits the affected features. The app asks for no diagnostic writes, ECU control or fault clearing.

## What the car may supply

The [Manager signal catalogue](https://github.com/NBTFoundry/manager/blob/main/docs/car-data-properties.tsv) is a list of possibilities. This package subscribes to ten signals. The presence of a name does not prove that this particular head unit exposes a working value.

| BMW signals | Purpose |
| --- | --- |
| driving.acceleration | Reserved Manager subscription. Drive does not poll it in Road, Panorama or Map |
| sensors.temperatureExterior and sensors.temperatureInterior | Outside conditions, efficiency model and Cabin |
| driving.speedActual | Fresh heartbeat for startup and recovery, session detection, observed speed bands, parked entry checks |
| navigation.GPSPosition and navigation.finalDestination | Vehicle location and destination if supplied by BMW. This is independent of Google Maps on the phone |
| climate.driverSettings and climate.seatHeatDriver | Climate target and driver seat heating in the cabin view |
| driving.acceleratorPedal and driving.brakeContact | Vehicle and 3D inspection use the brake signal. The Drive screens request neither pedal nor brake |

### Direct readings

With Manager grants, local monitoring starts at the first fresh speed heartbeat unless switched off. The old generic hybrid percentage and odometer subscriptions are absent from this signed profile. Direct readings take precedence over earlier imported values. The door query requires a relevant screen. Manual diagnostic scans require a separate parked action.

| ECU | Identifier | Native use |
| --- | --- | --- |
| 07 · SME | DDBC | State of charge |
| 07 · SME | DD68, DD69 | Paired pack voltage and current. Positive net kW enters the pack |
| 07 · SME | DDC0 | Minimum, maximum and average pack cell temperatures |
| 07 · SME | DDBF | Minimum and maximum cell voltage. The difference is displayed in mV |
| 29 · DSC | DC98, DC99, DC9A, DC9B | Front left, front right, rear left and rear right pressures and temperatures |
| 60 · KOMBI | D111 and D10D | Auxiliary load, range and distance readings where supported |
| 60 · KOMBI | D107 | Additional vehicle speed at 0.1 km/h resolution for the dial only |
| 56 · Body | DCDD | Opening status when a relevant vehicle view requests it |
| 1A · EME | DEA7, DEA6, DE8C | Motor rpm, delivered and requested torque, winding temperature, inverter and converter readings |
| 15 · KLE | DE86 | Charger AC supply and 12 V readings |
| 07 · SME | 6335 | Battery health reading on relevant battery and charge summaries |

The decoder was checked on 109 frames against [recorded 2021 BMW i3 cases](https://github.com/OBDb/BMW-i3/tree/f66b9ba173501dc2b8848ceb20def162463bbee2/tests/test_cases/2021/commands), including [cell temperatures](https://github.com/OBDb/BMW-i3/blob/f66b9ba173501dc2b8848ceb20def162463bbee2/tests/test_cases/2021/commands/6F1.607.22DDC0%7Ce%3D07%2Cfc%3D1.yaml) and [front-left tyre data](https://github.com/OBDb/BMW-i3/blob/f66b9ba173501dc2b8848ceb20def162463bbee2/tests/test_cases/2021/commands/6F1.629.22DC98%7Ce%3D29%2Cfc%3D1.yaml). Unavailable tyre values such as 6.30 bar and 127 °C are rejected. The app does not know which pressure BMW recommends for a specific tyre or load and never labels a reading safe.

The signed Manager property list has a byte ceiling. To make room for acceleration, this build takes indicated electric range from KOMBI D111 via Diagnostics and drops the duplicate range subscription. With Diagnostics off, or when D111 does not respond, the BMW range field can be empty. Route estimates are independent. The acceleration reader treats the numeric axes as m/s² and divides by 9.80665. A speed-derived longitudinal estimate is explicitly labelled. No lateral estimate is invented. Check the [adapted data attribution](../assets/Readings-NOTICE.txt).

The charger trace starts after at least three valid positive samples covering ten seconds at a reported standstill. It interrupts integration on a stale or missing pair, a gap of six seconds, or an unsuitable speed reading. Measured pack power can differ from the charging station display because of losses and vehicle loads. The time-to-target figure uses observed power and a model taper, with no control over charging.

### Refresh and speed sources

[ReadingPlan](../src/reading_plan.cpp) describes the page's demand. The single [diagnostic worker](../src/diagnostics.cpp) combines it with the [learning, charging and sharing requests](../src/reading_plan.hpp). It serialises reads, backs off on busy replies, drops page leases within 3.3 s and keeps separate validity times. Overview menus and a closed viewer release optional demand. The signed subscription list remains fixed.

| Value | Target when requested | Source |
| --- | --- | --- |
| Voltage and current for power | Normal 2 s, Faster 1 s, Live 250 or 333 ms plus reply time | SME. Live tries both identifiers once per pair, falling back to individual reads on rejection |
| Road speed | Drive checks the CDS cache about every 90 ms. Live may request at most one additional speed sample per spare 250 ms or longer power cycle | BMW CDS and optional KOMBI |
| Brake | 130 ms or next eligible viewer poll | Vehicle and 3D inspection |
| GPS | 225 ms or next eligible viewer poll | Maps, position-based search or guidance |
| Exterior and cabin temperature | 5 s | Manager cache. Cabin when displayed |
| Pack level, cell temperature and voltage spread | 4, 8 and 7.5 s respectively | SME |
| Shaft speed and torque | 1 s | EME |
| Motor, inverter and charger temperatures or supply | 8, 10 and 8 s respectively | EME and KLE |
| Tyres | Each wheel every 30 s, expires at 90 s | DSC reply age. A fresh reply can carry an older sensor sample |
| Range and auxiliary load, odometer, body, health | 7, 60, 2.3 and 90 s respectively | KOMBI, body and SME |

The [standard speed feed](https://github.com/NBTFoundry/manager/blob/main/docs/app-bridge.md) gets change notifications and a Manager poll once a second. Checking the cache more often does not create fresh BMW events. The screen shows **CDS** when only the standard speed feed is available.

When moving in Live on Drive or its rate screen, the reader can ask the instrument cluster for [speed D107](https://github.com/OBDb/BMW-i3/blob/f66b9ba173501dc2b8848ceb20def162463bbee2/tests/test_cases/2021/commands/6F1.660.22D107%7Ce%3D60%2Cfc%3D1.yaml). The existing KOMBI grant covers it. This read only runs in spare time after power and scheduled instruments. Repeated fast CDS updates, standstill, loss of speed, a slow gateway or an expired screen request suppress it. An unsupported reply ends the optional attempt for that worker. The dial checks each value against fresh positive CDS speed. It rejects a difference of 8 km/h or more, a value older than 720 ms, or one superseded by a newer CDS reading by at least 150 ms. Only the standard CDS speed supplies training, movement detection, parked checks and the heartbeat.

**CDS + cluster** means that at least one extra speed reading reached the dial in the last 1.85 s. The speed frequency is computed from the increasing timestamps selected for the dial over a rolling five seconds, up to 40 readings. Redraws and previously seen timestamps never count as updates. This is a delivery rate, not a measurement of the sensor's internal clock.

The [SDK runner](https://github.com/NBTFoundry/sdk/blob/cc79fbdf0afd2ec16b7bcc3ea38d1556feef0e24/runner/nbt_runner.cpp) and its [module polling interface](https://github.com/NBTFoundry/sdk/blob/cc79fbdf0afd2ec16b7bcc3ea38d1556feef0e24/module/runtime/sys_poll.c) do not expose arbitrary raw MOST datagrams to this module. The release omits that grant. Earlier desktop MOST experiments confirm only the test parser. They cannot provide factory radio text or speed on this runner. Manager can independently choose its supported transport for diagnostic reads.

[Manager's diagnostic policy](https://github.com/NBTFoundry/manager/blob/main/src/model/diag_policy.cpp) permits a read of both identifiers. A valid combined reply must contain both complete measurements in order. A partial or unsupported combination falls back for the worker lifetime. **Drive → OPTION → Power updates** measures up to six recent intervals. Compare the reported rate and input names with the target. The real i3’s combined response, instrument-cluster support, G signals and channel performance are unconfirmed.

Only the graph and instrument tracks interpolate. A monotone cubic joins valid samples. Live history uses a bounded 0.45 s look-behind, and an input gap of six seconds breaks power history. Training, digital values, energy integration and 60-second peak holds always use measurements. The desktop render rate does not establish a frame rate on QNX.

### Background operation and temperature learning

The [service bridge](https://github.com/NBTFoundry/manager/blob/main/docs/service-bridge.md) can give one Wayline service the data connections while its screen is closed. The service continues the charge history, observed trip and temperature bins while the head unit is awake, background readings and monitoring are enabled and readings keep arriving. Opening a different BMW view can leave it running. A Manager stop, restart, update or vehicle sleep can end it. The app issues no keep-awake request. Without a service grant the foreground process owns the readings and they stop on exit. **Start with the car** requests service startup. Background sampling never switches on Companion sharing or fault scans.

Training stores measured distance and net pack energy in 19 speed columns from 5 to 100 mph and 22 outside-temperature rows. Interior steps are 5 mph and 2 °C, with pooled cold and hot ends. A bin needs 5 miles for efficiency. The fine adjustment compares at least 20 miles in that bin and in the 16–17 °C row at the same speed. The older 8 × 4 observations are retained for broader estimates with a 15–19 °C reference. Historical data cannot reconstruct the fine chart. Cell temperature is a condition, not an independent second penalty. Phone forecasts that include weather take precedence. Actual heating, wind, traffic and terrain vary. Only aggregates survive a service restart.

### Map, display and driver controls

The perspective camera follows the route on a projected ground plane. OpenGL ES 2 projects the ground texture when available. CPU workers prepare the road tiles and the interface. A software perspective path covers unsupported shader paths. This is an angled road map without building geometry. The offline map and routing graph must match area and date. The UK and Ireland use left-hand traffic, other supplied packs use right-hand traffic. Imported phone steps can override the region default. In Drive Map, turning the knob zooms and the trace stays at 60 seconds. The lane panel uses route-provided indications near a junction. It cannot see which lane the car actually occupies. Road markings and signs take precedence.

**BMW position is independent of turn instructions.** The [Manager data catalogue](https://github.com/NBTFoundry/manager/blob/main/docs/car-data-properties.tsv) includes navigation position and a final destination, plus a guidance status and information to the destination. Its guidance-info name alone does not establish a usable manoeuvre schema for this firmware. This app reads the two former inputs only. It derives prompts from phone route data or the optional [regional routing graph](Maps.md). A BMW destination can differ from the exact entrance. There is no OEM next-turn feed, lane detection or automatic transfer of Google Maps directions in this build.

The app adapts when its render surface becomes narrow. The [documented host interface](https://github.com/NBTFoundry/manager/blob/main/docs/head-unit-interfaces.md) does not give this module a dependable global iDrive split-screen state. **Left 2/3** leaves the right side blank on a full surface. Coexistence with an actual BMW widget needs verification. The controller path follows the [i3 manual](https://firstev.de/wp-content/uploads/2024/10/i3-2021-betriebsanleitung.pdf#page=42) and [Manager controller API](https://github.com/NBTFoundry/manager/blob/main/docs/app-bridge.md#4-controller-input). The touch surface on some knobs is separate from rotation, tilt and press. Handwriting and steering-wheel voice input have not been implemented.


A conditional cell-temperature view uses matched speed and outside-temperature observations. The auxiliary channel cannot isolate battery heating or cooling. Pack energy already includes auxiliary loads. Check the coverage view before drawing conclusions from sparse or seasonal data.

## Other projects and Android Auto

| Project | Where it fits | Limits for this app |
| --- | --- | --- |
| [NBTFoundry](https://github.com/NBTFoundry/manager) | Manager, developer-signed apps, SDK, runner, phone and simulation tooling | Wayline's native target. Hardware validation still required |
| [NBT-AAD](https://nbtaad.com/compatibility/?q=I01) | Separate Android Auto projection project. The compatibility page lists a 2021 I01 i3 and a range of EVO firmware letters including P | The listing does not certify a specific UK car. Check prerequisites independently |
| [AAIdrive](https://github.com/BimmerGestalt/AAIdrive) | Android music, notifications and other BMW Connected Apps features over compatible phone integration | Depends on the vehicle and My BMW connection. Separate from full Android Auto projection |
| [iDriveDeck](https://github.com/inotbarnacle/iDriveDeck) | ID6 and EntryNav2 instrumentation and other integrations. Useful dashboard references | Separate installer and interfaces. The project withdrew 0.8.0 after restart problems. Do not assume every gauge works on an electric i3 |
| [nbtevo-id6-apps](https://github.com/FreZZZeR/nbtevo-id6-apps) | Earlier EVO work whose README describes a move toward ID6 Apps | Reference material for a different integration |
| [myNBT-iD4-Apps](https://github.com/Kammelleon/myNBT-iD4-Apps) | Original iDrive 4 NBT Classic project | Different platform. Its packages do not target this ARM build |

The [Manager Wi-Fi notes](https://github.com/NBTFoundry/manager/blob/main/docs/android-auto-wifi.md) describe sharing an existing car network with wireless Android Auto. The car receiver owns projection. Native Wayline can continue its data service if Manager keeps it alive. The Android Auto navigation app runs on the phone and reads its own paired Manager feed. Its Google Maps action hands over a destination. The phone overlay cannot draw on top of Android Auto. The native Music page accepts playback requests for an Android player.

The [Hyundai example](https://github.com/willemcvu/egmp-aa-ev-feat/tree/v0.2.1) concerns the US Ioniq 5 Gen5W system. The [Foundry receiver source](https://github.com/NBTFoundry/Supra-iDrive6-Android-Auto/blob/main/milestone-7/src/sdr_builder.cpp) advertises unleaded fuel and clears the EV connector list in configureSensors. This build makes no changes to the receiver or Google Maps. [Wayline Auto](AndroidAuto.md) uses the separate, temporary EV feed for its own charger planner.

I found a [2018 i3s REx owner's account with UK purchasing links](https://www.reddit.com/r/BMWi3MODS/comments/1yb3mjr/android_auto_free_if_you_already_have_carplay/) and the I01 compatibility entry above. Neither verifies a UK-spec 2021 i3 using Wayline, NBTFoundry or Android Auto in motion. The [Foundry installation guide](https://nbtfoundry.github.io/install.html) instructs parked use. A speed reading or absence of a software lock is insufficient evidence of safe operation. Keep this test build for parked evaluation.

## What remains

The [test record](../release/results.txt) describes the Linux tests. The actual BMW QNX environment requires the owner's matching firmware plus a licensed QNX toolchain. See [Testing.md](Testing.md). Confirm target compatibility, service behaviour, bus routing, GPS scaling, graphics performance, heat and sleep behaviour and the Android Wi-Fi link independently. Production routing also needs a provider and quota appropriate for sustained use. The direct preview uses a public OSRM endpoint. No lane alert, road guidance, battery estimate or charger status in this test build should replace the BMW instruments or a proven navigation system.
