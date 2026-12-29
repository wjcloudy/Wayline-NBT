# Wayline on an NBT EVO with Android Auto

For a UK i3 with a non-touch controller. The Pixel and Linux bench tests below used simulated BMW readings. We have no in-car verification on NBTevo_P18362I. Keep the Foundry test receiver and both Wayline builds for parked testing.

## Which app owns the screen?

| Mode | GPS and maps | Battery and car | Screen |
| --- | --- | --- | --- |
| [Wayline in Android Auto](architecture/wayline-1.png) | Phone location, local road pack, phone routing services | Paired Wayline NBT service over Manager Companion | Wayline draws the map on the phone. Android Auto draws templates, ETA and focus and the receiver projects them. |
| [Native Wayline](architecture/wayline-2.png) | BMW position and local pack. Phone transfers routes and updates. | BMW car data and optional read-only diagnostics | Native BMW-style interface rendered on NBT EVO |
| [Wayline on the phone](architecture/wayline-3.png) | Phone location and map pack | Same paired feed in Wayline Auto | Handset UI |
| [Google Maps handoff](architecture/wayline-4.png) | Maps does its own location, mapping and route calculation | Wayline's estimate stays tied to its own route | Maps owns guidance. The optional Android overlay stays on the handset. |
| [Desktop replay](architecture/wayline-5.png) | Simulated position, saved London–Oxford directions, local roads and recorded speed data | Linux Wayline service with simulated i3 sensors over USB | Wayline SIM on the phone and Google's Desktop Head Unit on the PC |
| [Receiver panel bench](architecture/wayline-6.png) | Simulated first-stop distance through the pinned navigation decoder | Simulated EV1 plus a sample efficiency profile | Standalone 432 × 540 render. No BMW compositor integration. |
| [Proposed EV-enabled receiver](architecture/wayline-7.png) | Maps would own location, route and traffic | Would require an i3 energy model and live energy on projection | Research only. The stock receiver does not do this. |

See [Maps handoff and side-panel tests](Hybrid.md) for the evidence and the remaining integration work.

The static sheets are also available in [one PDF](../output/pdf/Wayline-i3-architecture.pdf). Run `python tools/architecture.py` with ReportLab and pypdf installed to rebuild it. Use `pdftoppm -png -r 96 output/pdf/Wayline-i3-architecture.pdf docs/architecture/wayline` for the PNGs.

Native Wayline and Android Auto have separate foreground interfaces. Only one takes the BMW display at a time. In projection, Wayline uses [Android Auto navigation](https://developer.android.com/design/ui/cars/guides/templates/navigation-template), [panes](https://developer.android.com/design/ui/cars/guides/templates/pane-template) and [map panels](https://developer.android.com/design/ui/cars/guides/templates/map-content-template). The host determines the dock, focus, system colours, action layout, splits and available map area. The Android Auto dashboard can put media beside Wayline. The phone overlay cannot be placed on the projected Google Maps screen.

## What the controller sends

Checked the [0.12.1 release](https://github.com/NBTFoundry/nf-android-auto/releases/tag/v0.12.1) and [0.13.1 release](https://github.com/NBTFoundry/nf-android-auto/releases/tag/v0.13.1). Both use the NBT-AAD 1.9.133 fork at [4fcdc14](https://github.com/NBTFoundry/Supra-iDrive6-Android-Auto/tree/4fcdc147e32750cbac947449116f745bc99d4379). These are the [default receiver controls](https://github.com/NBTFoundry/nf-android-auto/tree/v0.12.1#controls) while it has focus.

| iDrive action | Android Auto input | What to expect |
| --- | --- | --- |
| Turn controller | Relative wheel 65536, signed detents | Wake the action strip, then move the highlight |
| Press | Centre 23 | Select the highlighted row or action |
| Nudge up, down, left, right | 19, 20, 21, 22 | Shift focus between panels or across host controls |
| Short BACK | Back 4 on release | Return a level in the focused app |
| Hold BACK for about 2.5 seconds | Receiver handles the hold | Open Manager. BACK again returns to iDrive. |
| MENU | Home 3 | Android Auto home by default. The receiver can return MENU to iDrive. |
| MEDIA, COM | Media 65537, call 5 | Host shortcuts |
| NAV or MAP | Navigation 65538 | Host navigation shortcut. The selected navigation app depends on Android Auto. |
| OPTION | Unmapped 0 | Cannot be used as a custom Wayline menu in projection |
| Long steering-wheel voice press | Phone Assistant when enabled in the receiver | The phone decides which app handles the request. |

[Controller translation](https://github.com/NBTFoundry/Supra-iDrive6-Android-Auto/blob/4fcdc147e32750cbac947449116f745bc99d4379/milestone-7/src/car/controller_feed.cpp#L41-L72), [button defaults](https://github.com/NBTFoundry/Supra-iDrive6-Android-Auto/blob/4fcdc147e32750cbac947449116f745bc99d4379/milestone-7/src/car/ccs_decoder.hpp#L62-L64) and [receiver hold and steering logic](https://github.com/NBTFoundry/Supra-iDrive6-Android-Auto/blob/4fcdc147e32750cbac947449116f745bc99d4379/milestone-7/src/main.cpp#L2406-L2544) are upstream code. The receiver passes translated inputs to the Android Auto host. Wayline receives the resulting actions through the AndroidX Car App Library. A notification may move focus, so check the outline before pressing.

## Sharing BMW data without an OBD adapter

1. Follow the [parked test](ParkedTest.md). Full 0.5.3 uses Manager bridge 1.26 for its optional read-only battery and tyre channels. Core 0.5.3 uses 1.23 and lacks these channels. BMW may supply basic range and outside air on both. Availability depends on the car.
2. In native Wayline, choose **OPTION → Diagnostics** on Full, then **OPTION → Send car data**. Leave **Phone battery** off. It sends data the other way. Check the displayed charge against BMW. Use the generic CDS percentage only after independently verifying it. The temporary sharing grant applies to all approved Manager phones that can read this page and lasts up to two hours.
3. Leave the viewer with MENU and keep the [Manager service](https://github.com/NBTFoundry/manager/blob/v0.57.4/docs/service-bridge.md) running. Open Foundry Android Auto. Connect the phone to the same car network as projection. In Wayline Auto settings, open **BMW iDrive**, pair using the matching code in Manager and select **Read from iDrive**. Phone precise location and an accurate clock are required.
4. Check the live source and timestamps, then reopen the battery page during projection. With consent off or a lost link, live predictions must disappear. The phone discards expired Companion readings within seven seconds of the car timestamp. It can still browse charger locations and give directions.
5. Stop sharing and diagnostics in native Wayline when finished. Consent is required again after a service restart. No part of this test writes to an ECU.

The paired phone reads [Manager Companion](https://github.com/NBTFoundry/manager/blob/v0.57.4/docs/companion-bridge.md) via signed requests to the selected car endpoint, `172.16.222.1:8080` on Wi-Fi Direct or `172.16.224.1:8080` on the car hotspot. Wayline checks the paired Wi-Fi identity and network before each local request. It does not switch the projection network or bind general phone traffic to the car. USB projection alone does not deliver the feed. Keep the local connection on a trusted private car network. See [Manager's Wi-Fi notes and open car test](https://github.com/NBTFoundry/manager/blob/v0.57.4/docs/android-auto-wifi.md).

The EV1 and TY1 feed contains available state of charge, range, exterior air, voltage and current, battery temperatures, cell voltage difference and four pressure and temperature pairs. It excludes GPS, VIN, tyre IDs and route history. Android Auto navigation uses phone location. Native navigation can use BMW GPS. Each installation keeps its own learning history.

## What was verified

- [Receiver keys](../tests/receiver_keys.sh) ran the pinned decoder and its upstream tests, including release of held keys on disconnect. [Wayline's check](../tests/receiver_keys.cpp) exercised 12 buttons and six signed detents.
- [The concurrent service test](../tests/receiver_pair.sh) used the Manager 0.57.4 Linux test worker, a service proxy forwarding Linux Wayline's simulated pages, and a second SDK test app holding foreground focus. The phone-side client verified five changing pages and five distinct power samples after the native viewer closed. Pairing, expiry, consent removal and shutdown passed.
- [The desktop replay](DesktopHeadUnit.md) projected from a Pixel 7 Pro with rotary input and no touch. The SIM substitutes the USB link for the paired Wi-Fi transport. It never reads a real car.

These tests leave the real receiver running with the live service, physical iDrive buttons, HU firmware permissions, BMW sensor availability and RF coexistence unverified. A trusted distribution build is also needed for [real vehicle testing with the Car App Library](https://developer.android.com/training/cars/testing#test-real-vehicles).
