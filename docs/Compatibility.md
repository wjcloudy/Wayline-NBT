# The i3 head unit and the surrounding projects

Checked on 29 December 2026. The photograph shows Europe EVO map data and an NBTevo_P software line. That identifies an EVO family unit. A navigation database marked 2018-3 does not tell us which individual bridge features are supported, the exact firmware backup needed or whether every data field is present. The display target of 1440 × 540 is a design assumption until verified on the car.

## Choose the Manager build first

[Manager 0.57.4](https://github.com/NBTFoundry/manager/releases/tag/v0.57.4) is now the stable release. We also checked the package grants in [0.43.0](https://github.com/NBTFoundry/manager/releases/tag/v0.43.0) and [0.57.2](https://github.com/NBTFoundry/manager/releases/tag/v0.57.2). The Manager version, app bridge number, runner ABI and BMW software line are independent.

| Wayline kit | Required bridge | 0.43.0 | 0.57.2 and 0.57.4 |
| --- | --- | --- | --- |
| Core · sequence 11 | 1.23 | Manager grant checks passed | Manager grant checks passed |
| Full · sequence 12 | 1.26 | Correctly refused | Manager grant checks passed |

Both use the same signed application identity and ARM module. The Core manifest excludes diagnostic access. Full also declares the optional number-keys capability to let iDrive keep its favourites. Both require the controller, show and runner capabilities. Manager grants the rest according to the unit and installation. The build checks the signature, app identity, processor and Manager grant rules separately. These checks cannot establish hardware support.

**Why two packages?** The [0.43 runner's SDK](https://github.com/NBTFoundry/sdk/blob/1f5d80e9dbb338fc4f04b935178fa97714adef05/module/sdk/diag_module.cpp) lacks a working diagnostic transport for this kind of application. The [diagnostic bridge](https://github.com/NBTFoundry/manager/blob/v0.57.2/docs/diag-bridge.md#wire) and [newer SDK](https://github.com/NBTFoundry/sdk/blob/cc79fbdf0afd2ec16b7bcc3ea38d1556feef0e24/docs/native-apps.md) document runner support with 1.26. Use Core if limited to the older bridge. The earlier Android 0.76 [phone OBD option](Setup.md#use-a-phone-obd-reader-with-either-edition) can supply battery data to either package. Full is the route to testing direct head unit reads without a phone adapter. A newer Manager is unnecessary for the arrow or offline map.

## What the car may supply

The [car-data catalogue](https://github.com/NBTFoundry/manager/blob/main/docs/car-data-properties.tsv) lists possible signals. Wayline subscribes to ten. Its reader rejects invalid ranges and stale values. Some signals only change when the physical reading changes.

| Source | Where it appears | What to validate on the car |
| --- | --- | --- |
| sensors.temperatureExterior | Header, Cabin, Efficiency | Compare with the i3's outside display. Temperature observations can persist while an independent fresh speed heartbeat and the subscription are present |
| driving.speedActual | Stationary charge checks, travel totals, efficiency bands and entry guard | Speed availability and updates, especially at rest |
| sensors.SOCBatteryHybrid and driving.displayRangeElectricVehicle | Vehicle, journey estimates | The reported range is independent. Both apps exclude the CDS percentage until separately verified and prefer direct SME readings. Compare several dashboard levels before opting in |
| driving.odometer | Vehicle | Conversion from kilometres to miles |
| sensors.temperatureInterior, climate.driverSettings, climate.seatHeatDriver | Cabin | Actual and requested temperature and reported seat heat where supported |
| navigation.GPSPosition, navigation.finalDestination | Position matching and reuse of a BMW destination | A stationary point can be held only with current supporting car data. Check coordinates and freshness when BMW navigation is inactive |

### Full edition and direct readings

**Diagnostics** is off at the start of each service or standalone app lifetime. The bridge policy permits reads at two ECU addresses. Wayline's implementation requests only nine identifiers with the UDS read-by-identifier service. It never writes a control value, clears faults, changes coding or starts a charging operation. The car's gateway, diagnostic transport and ECU software must all agree to the read. Use a single diagnostic reader.

| ECU | Identifier | Native use |
| --- | --- | --- |
| 07 · SME | DDBC | State of charge |
| 07 · SME | DD68, DD69 | Paired pack voltage and current. Positive net kW enters the pack |
| 07 · SME | DDC0 | Minimum, maximum and average pack cell temperatures |
| 07 · SME | DDBF | Minimum and maximum cell voltage. The difference is displayed in mV |
| 29 · DSC | DC98, DC99, DC9A, DC9B | Front left, front right, rear left and rear right pressures and temperatures |

The decoder was checked against [recorded 2021 BMW i3 cases](https://github.com/OBDb/BMW-i3/tree/f66b9ba173501dc2b8848ceb20def162463bbee2/tests/test_cases/2021/commands), including [cell temperatures](https://github.com/OBDb/BMW-i3/blob/f66b9ba173501dc2b8848ceb20def162463bbee2/tests/test_cases/2021/commands/6F1.607.22DDC0%7Ce%3D07%2Cfc%3D1.yaml) and [front-left tyre data](https://github.com/OBDb/BMW-i3/blob/f66b9ba173501dc2b8848ceb20def162463bbee2/tests/test_cases/2021/commands/6F1.629.22DC98%7Ce%3D29%2Cfc%3D1.yaml). Unavailable tyre values such as 6.30 bar and 127 °C are rejected. The app does not know which pressure BMW recommends for a specific tyre or load and never labels a reading safe.

The charger trace starts after at least three valid positive samples covering ten seconds at a reported standstill. It interrupts integration on a stale or missing pair, a gap of six seconds, or an unsuitable speed reading. Measured pack power can differ from the charging station display because of losses and vehicle loads. The time-to-target figure uses observed power and a model taper, with no control over charging.

### Background operation and temperature learning

The [service bridge](https://github.com/NBTFoundry/manager/blob/main/docs/service-bridge.md) can give one Wayline service the data connections while its screen is closed. The service continues the charge history, observed trip and temperature bins while the head unit is awake, monitoring is enabled and readings keep arriving. Opening a different BMW view can leave it running. A Manager stop, restart, update or vehicle sleep can end it. The app issues no keep-awake request. Without a service grant the foreground process owns the readings and they stop on exit.

The app bins matched power and speed by outside temperature and by 5–29, 30–49, 50–64 and 65–100 mph. Below five miles of data, a bin shows no efficiency. An effect estimate requires at least 20 miles in both the selected bin and the 15–19 °C reference at the same speed. The adjustment is weighted by coverage and bounded. A phone forecast already accounting for weather takes precedence. The comparison shows an association. Wind, tyres, heating, traffic and terrain can still change the result. Aggregate bins survive restarts. The recent trace and moving trip belong to the current service session.

### Map, display and driver controls

The perspective camera follows the route on a projected ground plane. OpenGL ES 2 projects the ground texture when available. CPU workers prepare the road tiles and the interface. A software perspective path covers unsupported shader paths. This is an angled road map without building geometry. The lane panel uses route-provided indications near a junction. It cannot see which lane the car actually occupies. Road markings and signs take precedence.

The app adapts when its render surface becomes narrow. The [documented host interface](https://github.com/NBTFoundry/manager/blob/main/docs/head-unit-interfaces.md) does not give this module a dependable global iDrive split-screen state. **Left 2/3** leaves the right side blank on a full surface. Coexistence with an actual BMW widget needs verification. The controller path follows the [i3 manual](https://firstev.de/wp-content/uploads/2024/10/i3-2021-betriebsanleitung.pdf#page=42) and [Manager controller API](https://github.com/NBTFoundry/manager/blob/main/docs/app-bridge.md#4-controller-input). The touch surface on some knobs is separate from rotation, tilt and press. Handwriting and steering-wheel voice input have not been implemented.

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
