# Using Google Maps with Wayline in a UK BMW i3

## Which display can show the battery?

| Driver choice | What works | Where an estimate comes from |
| --- | --- | --- |
| Wayline navigation in Android Auto | Map, current battery, BMW range, arrival and charger finder in one app. Android Auto can put music alongside it. | Wayline route and live NBT feed when available |
| Google Maps as navigator | Choose the destination or charging stop in Wayline first. Send it to Maps and let Wayline follow in the background. | Wayline can show an independent estimate on the phone. Maps can choose a different road. |
| Battery widget | Choose a compatible widget host. Android Auto decides whether a slot exists alongside Maps. | Current BMW range, pack readings and the matched shared leg when available. The widget has no map overlay, clock or car illustration. |
| Wayline panel beside projection | [Tested separately on Linux](../previews/receiver/driving.png). Requires changes to the receiver to reserve space and accept the data. | First reported stop distance plus a verified charge, capacity and assumed efficiency |
| Google Maps charging suggestions | Check Google Maps on the phone under **Settings → Your vehicles**. Choose the exact vehicle, then check for **Battery predictions**. Eligible cars can use **Add charging** and enter the starting percentage. | Google's own model. Availability for this UK i3 is unknown. |

[Google's Android Auto help](https://support.google.com/androidauto/answer/6348322?hl=en-GB) separates manual starting charge from automatic live integration. The 2021 i3 in this project has NBT EVO. Instructions for vehicles with Google built-in concern a different platform.

## Why the music card cannot be repurposed

Android Auto draws [media playback](https://developer.android.com/training/cars/media) from an audio app. Its [supported categories](https://developer.android.com/training/cars/apps/library/set-up-project) do not give a navigation service an arbitrary second panel alongside a different navigator. Wayline does not publish fake track metadata, take audio focus for a battery gauge, read notifications or draw over projection. Music keeps its controls.

Google describes [widgets on cars](https://developer.android.com/design/ui/mobile/guides/widgets/adapt) as a rollout. Its [18.3 beta announcement](https://www.reddit.com/r/AndroidAuto/comments/1yih9wb/the_new_android_auto_experience_is_heading_to/) put rotary-only displays in a later group. Google [clarified](https://www.reddit.com/r/Android/comments/1yihjbj/the_new_android_auto_experience_is_heading_to/) that the previewed widgets were absent from that beta. Android Auto 18.2.664664 on the test Pixel did not appear as a bound widget host. No widget beside Google Maps has been demonstrated on the i3. The [map and widget tests](AndroidAuto.md#map-and-battery-widget) exercise separate components.

When you select Wayline for navigation, the blue map, arrival panel and green MAX speed estimate all belong to Wayline. If Android Auto shrinks the map, Wayline arranges those elements inside its remaining space. Opening Google Maps hands the map area to Google. A media card does not grant Wayline the same space.

## Hand over a stop from Wayline

1. Choose a destination in Wayline or share a supported place from the phone. Review any intermediate CCS stops. A proposed stop is only included once added.
2. In **Navigate**, use **Send stop to Google Maps** for the selected destination or charge stop. The app requests [navigation to that coordinate](https://developer.android.com/reference/androidx/car/app/CarContext). Selecting it in the host is separate from tracking an estimate.
3. Wayline relinquishes guidance prompts and cluster updates. The running trip can keep using phone GPS and the paired BMW feed. A projected handoff leaves the phone overlay closed. The phone's own Maps launch can use its optional floating card.
4. The widget uses **At stop** for a shared intermediate stop or **Arrival** for the final destination. A tilde indicates a prediction. It suppresses estimates during edits, missing GPS, stale battery or unmatched routes. Recalculation can restore the estimate only for the stop actually handed off. For background readings, choose **Car link → Car readings → Keep widget live** on the paired phone. [See the map and battery widget](AndroidAuto.md#map-and-battery-widget).
5. Use **Resume Wayline guidance** to return. If the desired destination changes inside Maps, share or select it again in Wayline.

[NavigationManagerCallback](https://developer.android.com/reference/androidx/car/app/navigation/NavigationManagerCallback) tells Wayline when to stop guidance. It supplies no other app's destination, geometry, traffic or ETA. Google's [Navigation Connect](https://developers.google.com/maps/documentation/navigation/connect/overview) excludes Android Auto. A separate [Google Navigation SDK surface](https://developers.google.com/maps/documentation/navigation/android-sdk/android-auto) would let Wayline host its own Google-powered guidance. It requires a configured Google Cloud project, an eligible key and [billing](https://developers.google.com/maps/documentation/navigation/android-sdk/usage-and-billing). This build uses its own maps and accepts optional [TomTom traffic reports](Maps.md).

## Receiver evidence

The [Foundry adapter](https://github.com/NBTFoundry/nf-android-auto/tree/v0.12.1) pins NBT-AAD at [4fcdc14](https://github.com/NBTFoundry/Supra-iDrive6-Android-Auto/blob/4fcdc147e32750cbac947449116f745bc99d4379/milestone-7/src/cluster/nav_msg.hpp). The inspected 0.13.1 tag uses the same revision.

* **Incoming guidance.** The [decoder](https://github.com/NBTFoundry/Supra-iDrive6-Android-Auto/blob/4fcdc147e32750cbac947449116f745bc99d4379/milestone-7/src/cluster/nav_msg.hpp#L209-L232) reads the next turn and the first destination distance into separate fields. Android Auto can send no destination distance, especially with older messages. This is a distance to the first reported stop. It cannot identify a charger, recover an address, count all via points or reproduce a Google route. Whether the phone and the i3 receiver actually negotiate these messages needs a real test. BMW's factory `navigation.finalDestination` is a separate input.
* **Outgoing EV data.** A [generic template](https://github.com/NBTFoundry/Supra-iDrive6-Android-Auto/blob/4fcdc147e32750cbac947449116f745bc99d4379/milestone-7/src/sdr_builder.cpp#L213-L227) includes an electric entry. [Configuration at runtime](https://github.com/NBTFoundry/Supra-iDrive6-Android-Auto/blob/4fcdc147e32750cbac947449116f745bc99d4379/milestone-7/src/sdr_builder.cpp#L602-L610) applies [petrol with no EV connectors](https://github.com/NBTFoundry/Supra-iDrive6-Android-Auto/blob/4fcdc147e32750cbac947449116f745bc99d4379/milestone-7/src/sdr_builder.cpp#L805-L828). The [sensor sender](https://github.com/NBTFoundry/Supra-iDrive6-Android-Auto/blob/4fcdc147e32750cbac947449116f745bc99d4379/milestone-7/src/aa_session.cpp#L1108-L1207) implements position and driving signals but acknowledges unsupported requests without a measurement. An advertised fuel sensor alone cannot feed the i3 battery into Maps.
* **Screen ownership.** Foundry's [managed panel contract](https://github.com/NBTFoundry/Supra-iDrive6-Android-Auto/blob/4fcdc147e32750cbac947449116f745bc99d4379/milestone-7/src/panel_managed.hpp#L5-L13) covers its picture, volume and favourites. The [adapter agreement](https://github.com/NBTFoundry/nf-android-auto/blob/v0.12.1/docs/upstream-interface.md#L207-L218) describes the Manager's focus and surfaces. A regular Wayline NBT window cannot take a free third of that screen. Reserving a strip requires the receiver and Manager to agree on geometry while preserving the phone's aspect ratio, iDrive focus, original layout on exit and all safety prompts.
* **Two EV paths.** [Wayline NBT → Companion → Wayline Auto](Receiver.md) is the existing no-dongle route. Sending EV information onward to Maps would require a separately consented receiver integration, correct Type 2 / CCS2 configuration for the actual car, validated usable energy and live remaining energy, an i3-specific consumption and charging model, and compatibility testing. [The E-GMP project](https://github.com/willemcvu/egmp-aa-ev-feat/releases/tag/v0.2.1) shows the idea for Hyundai/Kia Gen5W. Its [calibration](https://github.com/willemcvu/egmp-aa-ev-feat/blob/v0.2.1/docs/ENERGY-MODEL.md) is inappropriate for a BMW. The current apps do not send vehicle data to Google.

## Reproduce the receiver panel bench

This is a read-only prototype separate from both APKs and the signed NBT packages. In a Linux checkout with the existing native build dependencies, pass a local copy of the pinned NBT-AAD checkout to the following script.

```sh
bash tests/receiver_panel.sh /path/to/Supra-iDrive6-Android-Auto
```

The script uses the original checkout's `milestone-7/src/aa_proto.hpp` and `cluster/nav_msg.hpp` headers. They remain under their upstream terms and are not shipped as part of this source. For this local bench they are already available in the ignored `build/receiver` folder, so the argument is optional. The test supplies synthetic navigation events to the real decoder. It also reads the WSL SIM's local EV1 page if running. No address, VIN or route is stored by the card.

[The adapter](../receiver/next_stop.hpp) rejects stale, missing and legacy distances and clears the summary on rerouting, route changes, clock rollback, an explicit stop and disconnect. It accepts a new distance only after active guidance and a current navigation state. The [panel](../receiver/panel.hpp) needs separate confirmation of stationary charging. Regeneration alone must never switch modes.

The example uses 37.9 kWh usable and 3.6 mi/kWh, with a 10% reserve. Driving 25 miles would consume 6.94 kWh. From 67.3% that gives roughly 49% at the next stop. These are fixture assumptions. A vehicle implementation needs calibrated capacity, temperature-adjusted efficiency and a fresh evidence source. Distance alone gives no elevation or speed profile.

[Driving](../previews/receiver/driving.png) · [Below reserve](../previews/receiver/reserve.png) · [Charging](../previews/receiver/charging.png) · [Missing distance](../previews/receiver/waiting.png) · [Lost feed](../previews/receiver/lost.png)

## Before any vehicle release

Test real BMW service permissions, the selected receiver with guidance status enabled, physical inputs, Wi-Fi coexistence and charging with the vehicle parked. Verify actual power sign, SOC, sensor ages and range against BMW. Check multiple stops, reroutes and switching navigators. The panel is not shipped as an overlay. The two stock foreground apps continue to run separately.
