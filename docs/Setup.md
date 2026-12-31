# Phone and destination setup

Follow [the current installation guide](Drive.md) for pairing, background collection and controls. The phone companion and projected navigation app are the same **Wayline-Auto-0.84.apk**. The NBT package supplies the car data. The Manager app installs packages and manages grants. You can search on your phone and send a route to the native display without running the Android Auto receiver.

## Choose how to send a route

| Method | Use it for | Important limit |
| --- | --- | --- |
| Plan on Android | Search, say an address with the microphone button, or share a supported location to Wayline. Review the destination and plan. Enable automatic transfer for the current phone guidance | Requires a valid phone fix. New traffic and charger reports need a working provider and connection |
| Send trip to iDrive | A manual route and report snapshot with the phone paired | Reports expire. A manual snapshot alone does not keep progress or traffic current |
| Save route ZIP | Export a phone plan and import the ZIP in the Manager's Files page for Wayline, or by USB | No automatic updates. Use car GPS where available |
| Start iDrive navigation | Search or use BMW GPS and a selected destination to calculate while the phone is locked. Select a charger for direct guidance. Confirm other previews | Start with no active Wayline phone trip. OSRM needs internet. Optional With traffic adds incident checks with your key |
| Allow phone review | Review a point with the setup page open. Also offers playback controls | This session does not supply direct charger routes |
| Native offline | Import uk.wlg and choose auto or offline in Manager, then use a BMW pin, GB postcode or saved charger | Requires a fresh BMW GPS start and a road near both endpoints. No live traffic or automatic stop selection |

For phone-led guidance with planned charging stops, use automatic transfer. Route changes replace one of three slots. **Settings → Stored routes → Latest** follows phone transfers again. A dial route can survive a viewer restart on the same service. Live route replies must match the outstanding request, time, endpoints and a recent start position. Selecting Navigate on a charger or accepting recalculation authorises that destination immediately. Ordinary places use an explicit preview. BACK cancels. **NAV → End guidance** returns to the free map.

Automatic updates use phone progress when appropriate, alongside the vehicle position feed. Traffic is shown only with recent matched reports. Charger availability is independent of the offline charger list. A wrong route ID, a bad checksum or an expired observation prevents use of the affected data. If Wayline says it is off route, check phone guidance. If a dial route offers recalculation, press once to request it from the currently selected route source.


## Quick checks

- **No battery or tyres in the car.** Verify Car data and Diagnostics in Manager with no competing reader. Check **Car readings** is On. Wait for a fresh speed signal. Look in **Data status** for sample ages. A previously saved Off survives the update.
- **Data vanishes when opening the receiver.** Confirm Manager granted Service, enable Start with the car and Background car readings, and choose Minimise from the native menu. The phone never enables sharing automatically. Check **Send car data** on the car and **Read from iDrive** on the phone.
- **Missing phone readings.** Check the vehicle Wi-Fi mode, pairing and the active Send car data session. Use **Keep widget live** to keep the phone poller running without an open planner or active route. Check the link again with projection running. Shared wireless access needs a test on your own receiver.
- **Can read but cannot send destinations.** The local EV feed uses Companion. Route transfer also needs Files. Check **Car link → Car connection → Check file access**, the route's phone fix and the app's automatic transfer setting.
- **A charger sends me to setup.** Start iDrive navigation on the 0.84 phone app or install **uk.wlg** in the head unit and use Manager Route source **auto**. A map ZIP alone has no turn network. Check GPS and the message next to Navigate.
- **Blank map or missing postcode search.** Check the active region and [installed files](Maps.md). In **Offline maps** update the phone and optionally send to iDrive. For a file on this phone, tap **Choose map files** and use **Install on this phone** or **Send to iDrive**. Local postcode lookup is limited to GB.
- **Phone app installed but absent on the car launcher.** Check [projection requirements](AndroidAuto.md). Installing a local APK and installing an NBT app do not create a trusted Android Auto navigation install.

For a parked test, use [the checklist](ParkedTest.md). Historical 0.76 OBD phone instructions are in [the previous release](https://github.com/wjcloudy/Wayline-NBT/blob/v0.5.3/docs/Setup.md). That phone reader is unnecessary for this i3 setup.
