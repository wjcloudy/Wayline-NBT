# Phone and destination setup

Follow [the current installation guide](Drive.md) for pairing, background collection and controls. The phone companion and projected navigation app are the same **Wayline-Auto-0.81.apk**. The NBT package supplies the car data. The Manager app installs packages and manages grants. You can search on your phone and send a route to the native display without running the Android Auto receiver.

## Choose how to send a route

| Method | Use it for | Important limit |
| --- | --- | --- |
| Plan on Android | Search, say an address with the microphone button, or share a supported location to Wayline. Review the destination and plan. Enable automatic transfer for the current phone guidance | Requires a valid phone fix. New traffic and charger reports need a working provider and connection |
| Send current route | A manual route and report snapshot with the phone paired | Reports expire. A manual snapshot alone does not keep progress or traffic current |
| Save route ZIP | Export a phone plan and import the ZIP in the Manager's Files page for Wayline, or by USB | No automatic updates. Use car GPS where available |
| Allow search and music controls | Type an address with the dial while the BMW iDrive page is open on Android. Review the chosen point on the phone | The search uses the Android geocoder. Results vary by provider |
| Allow dial route previews | With no active phone trip, keep the BMW iDrive page open. Press the pin on iDrive and wait for a proposed route. Check it and press again to accept | Uses the saved Android vehicle profile. Check capacity and efficiency on the preview. One direct OSRM route with no planned charging, automatic rerouting or live updates. BACK rejects it |

For the richest trip, plan on the phone and use automatic transfer. Route changes replace one of three route slots. **Settings → Stored routes → Latest** resumes automatic selection after a manual selection or dial preview. A dial preview lasts for the current session. It is checked against the outstanding request, endpoints, time and a fresh stationary position. The origin and destination must be inside the supported UK-region bounding box. Results expire and previews are never silently accepted.

Automatic updates use phone progress when appropriate, alongside the vehicle position feed. Traffic is shown only with recent matched reports. Charger availability is independent of the offline charger list. A wrong route ID, a bad checksum or an expired observation prevents use of the affected data. If Wayline says it is off route, check phone guidance. The offline road layer cannot calculate a detour.


## Quick checks

- **No battery or tyres in the car.** Verify Car data and Diagnostics in Manager with no competing reader. Check **Car readings** is On. Wait for a fresh, stationary speed signal. Look in **Data status** for sample ages. A previously saved Off survives the update.
- **Data vanishes when opening the receiver.** Confirm Manager granted Service, enable Start with the car, and choose Minimise from the native menu. The phone never enables sharing automatically. Check **Send car data** on the car and **Read from iDrive** on the phone.
- **Missing phone readings.** Check the vehicle Wi-Fi mode, pairing and the two-hour sharing session. Use **Keep battery widget live** to keep the phone poller running without an open planner or active route. Check the link again with projection running. Shared wireless access needs a test on your own receiver.
- **Can read but cannot send destinations.** The local EV feed uses Companion. Route transfer also needs Files. Check Files access, the route's phone fix and the app's automatic transfer setting.
- **Blank map or missing postcode search.** Install the [UK files](Maps.md) into the car. The phone has a separate store. In the phone's BMW iDrive section, **Update Android Auto offline files** affects only Android. **Send maps, chargers or postcodes** affects the head unit.
- **Phone app installed but absent on the car launcher.** Check [projection requirements](AndroidAuto.md). Installing a local APK and installing an NBT app do not create a trusted Android Auto navigation install.

For a parked test, use [the checklist](ParkedTest.md). Historical 0.76 OBD phone instructions are in [the previous release](https://github.com/wjcloudy/Wayline-NBT/blob/v0.5.3/docs/Setup.md). That phone reader is unnecessary for this i3 setup.
