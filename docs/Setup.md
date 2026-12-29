# Getting started in the parked i3

This guide covers Wayline NBT 0.5.3 and Wayline Auto 0.78. For the head unit feed, follow [Android Auto and iDrive](AndroidAuto.md). Use the **Core** kit for NBT Manager 0.43.0. The **Full** kit requires a Manager with bridge 1.26 and a diagnostic-capable runner, as in 0.57.4. See the [first real-data test](ParkedTest.md). [Compare the editions](Compatibility.md) before installing. The NBT app is read-only with respect to the car. A media key may affect the phone's player. The controls never write to the battery, pressure sensors or climate system.

## Where to install each file

| File | Where it goes |
| --- | --- |
| Desktop-Source ZIP | On Windows extract everything, open Wayline-i3 and double-click Launch Wayline.cmd with WSLg. No car setup required |
| Wayline-i3-0.5.3-Auto-0.78-Parked.zip | Extract and open START.html for Full, the public key and the live Android APK. Check for bridge 1.26. The map ZIP is separate |
| EVO ZIP | Extract it. On a phone paired to Manager, import the public key and the single .nbt file following INSTALL.txt |
| Wayline-UK-20261227.zip | Keep it zipped. After installation, import into Wayline's Files using the [map instructions](Maps.md) |
| Wayline-0.78-Auto-debug.apk or the identical Auto-rotary APK in the Live i3 ZIP | Android phone and desktop host tests. For real projection use a [trusted distribution channel](https://developer.android.com/training/cars/testing) |
| Wayline-0.76-NBT-debug.apk | Earlier companion with an optional phone reader. Keep this feature off for the head unit feed. |

First check **Media/Radio → App Manager** in the i3. A stock car needs the [Foundry installation and pairing steps](https://nbtfoundry.github.io/install.html) before it can receive a private package. The first install changes head unit software and carries a risk of failure. Use the [current installer](https://github.com/NBTFoundry/installer/releases). Its [0.16.0 release notes](https://github.com/NBTFoundry/installer/releases/tag/v0.16.0) explain why an older method was withdrawn. Leave beta releases off for Core. The phone's [NBT Manager app](https://play.google.com/store/apps/details?id=org.nbtfoundry.manager) does the installation. The Wayline companion handles data after that.

Keep App Manager open during [developer key approval](https://github.com/NBTFoundry/manager/blob/v0.43.0/docs/in-car-procedure.md#7b-developer-keys). The short fingerprint for this release is **aac9 9184 8083 eb97**. The six-digit pairing number is separate and changes with each request. In the [phone interface](https://github.com/NBTFoundry/mobile-app/blob/main/docs/ui.md) open **More → Downloads** for local files. Always check which build you picked before approving the install on the car.

## Start with the dial

Press **MAP** for Journey or **NAV** for Places when the controller bridge delivers those keys. Turn the dial to visit other pages. Press the dial for an action. Press **BACK** to undo an edit or step out of the current view. **MENU** leaves the display. The optional number-keys capability leaves the eight favourite buttons with iDrive where supported. See the [controller contract](https://github.com/NBTFoundry/manager/blob/main/docs/app-bridge.md#4-controller-input).

| On screen | Press | Tilt up or down |
| --- | --- | --- |
| Vehicle | See all four tyres | Switch between front three-quarter and side view |
| Overview | Open Journey or Places if empty | Zoom |
| Journey | Toggle perspective and north up, or open Places if empty | Zoom |
| Battery / Charging | Switch between them | On Charging, adjust the estimated target in the car |
| Energy plan | Open Chargers | Change the arrival reserve in the car |
| Tyres | Return to Vehicle | Switch between bar and psi |
| Chargers | Enter the list, then select a location | Before entering, up changes the CCS filter. Down changes source if route chargers are available |
| Efficiency | Next speed band | Step through speed bands |
| Places | Enter or confirm the highlighted action | Step through choices, or use the typing gestures below |
| Cabin | Switch between cabin readings and trip totals | Same action |
| Music | Enter playback controls or send the highlighted request | Choose a key |
| Settings | Edit, save, confirm or act on the selected row | Same as turning the dial |

To see the controls in the car, open **OPTION → How to use** and press to step through the pages. In the desktop demo, use the keys in README.md. The demo has a separate Settings list for its simulated scenarios.

### Change the position marker

1. In Journey or Overview press **OPTION**. The focus jumps to **Map marker**.
2. Press the dial. Turn one step to preview **Arrow** or **BMW i3**.
3. Press to commit. **BACK** instead cancels the change. Press **BACK** to leave Settings.

A new installation uses the arrow. The optional dark blue i3 uses the high-angle Android Auto artwork. The choice is stored locally. The blue arrow replaces the model in perspective and in the highlighted lane. North up uses the direction along the route when known. With no reliable direction, a dot avoids inventing a heading. Vehicle and Tyres keep their illustrations.

### Enter a destination with no touchscreen

1. Open **NAV → Postcode** or tilt right from Journey and select Postcode. Use **Place or address** for words. Turn in either direction around the wheel. Press to insert. A wraps backwards to Z.
2. Type **OX1 1A** without the space to try the offline GB index. The wheel anticipates letters or numbers as the prefix becomes clearer. Tilt up to switch manually. Tilt left deletes the last character. Tilt down clears a postcode or inserts a space in an address.
3. Tilt right for up to five matches. Turn to select **OX1 1AB**. Tilt right again for the map pin. Turn to zoom. BACK returns to the results. The point is a postcode location, so check the road and entrance.
4. Press on the result or pin to ask Android for a review or a route. The desktop example stops at the local pin. A fresh stationary car position and the separate phone preview permission are required for dial-only route acceptance.

**BMW destination** reuses coordinates if the head unit publishes a final destination. BMW's own text entry and voice interface can be used to set that destination first. Wayline receives no handwriting strokes or BMW voice transcripts through the basic controller API. Park before entering text. A fresh zero-speed reading from the car is required. Entry pauses if speed becomes stale or unavailable. Zero speed alone cannot establish Park.

## Read the i3 battery from Android Auto

Pair once using the steps below. Leave **Phone battery** off on iDrive. With Full, allow **Diagnostics** for SME battery and tyre information where available. Once iDrive reports a fresh zero speed, press **OPTION → Send car data** to start a two-hour session. Check the time left in Settings. Press again to stop sharing, even if the speed signal has dropped. Then in Wayline Auto on the phone choose **BMW iDrive → Read from iDrive**. If the car only supplies the hybrid CDS channel, compare its scale with the dashboard at several charge levels before enabling it for predictions. If it matches, use **OPTION → BMW CDS level** and press twice in the parked car, then **Verify BMW CDS percentage** on the paired phone. These are independent choices. Press **BMW CDS level** again to withdraw consent. Direct SME values take priority. See the [phone and car test checklist](AndroidAuto.md).

## Set up the phone

1. Install the signed Wayline app on iDrive using INSTALL.txt. Import the [map pack](Maps.md) for local roads and postcodes. Wayline can display a route line separately from the road layer.
2. The separate Wayline Auto build uses package `dev.wayline.autopreview`, version code 78, Android 8.0 or newer. It uses the development signing certificate. If Android reports a signature conflict, keep the existing install and its data. Use a matching build or a separate test device. The NBT Manager phone app and Wayline Android have different roles.
3. Join the car's existing Wi-Fi network. Permit location access while setting up Wayline. Android may hide Wi-Fi identity if precise location or location services are off. Keep internet access over mobile data available for searches and routing. Keep the vehicle and phone clocks correct.
4. In Android Wayline settings open **BMW iDrive**. Choose **Wi-Fi Direct** or the **Car hotspot** you are actually using. Open the phone-pairing prompt on the car's Manager. In Wayline choose **Pair with iDrive → Request code**. Check all six digits match on the two devices before confirming on the car. Choose **Check confirmation** and **Check Files access**. This takes its own phone slot.
5. Automatic transfer starts disabled. Choose only the permissions needed below. **Forget this car** removes this device's Wayline key. Remove the matching entry in the car separately. Changing networks can require pairing again.

Wayline confines the Manager requests to the selected local network and checks its identity. The two supported Manager addresses are `172.16.222.1:8080` and `172.16.224.1:8080`. Requests are signed using an Android Keystore key. Local HTTP traffic and responses are **unencrypted**. Network identity and a short confirmation code do not guarantee confidentiality. Use only your trusted car network. The module opens no public internet service.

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

## Use a phone OBD reader with either edition

**Legacy direction, only for Wayline Android 0.76.** Skip this section for Wayline Auto 0.78. Native Wayline can still receive data from an earlier phone with an adapter. Phone battery and Send car data are mutually exclusive. Enable only one reader.

1. With the car parked, stop native diagnostics in Wayline NBT. Pair the Android companion as above. Keep any other diagnostic readers off.
2. In **Wayline Android → BMW iDrive → Share phone OBD readings**, approve the session. On the head unit open **OPTION → Phone battery** and press to allow reception. The heading changes to **PHONE OBD**. Each end has its own two-hour limit. This is independent of automatic route transfer.
3. Open the existing Android battery monitor or use its active trip reader. For cell spread, open Android's battery diagnostics page so it has fresh cell minimum and maximum voltages. A healthy power sample is required. The relay starts no new reader or ECU requests.
4. Check the current readings on Battery or Charging. Available data includes charge level, paired voltage and current, cell temperature minimum, mean and maximum, and voltage spread. The phone feed has no tyre readings. Charging detection also needs a current zero-speed value from iDrive.
5. To stop, press **Phone battery** again, then **Stop sharing battery readings** in Android. Stop the Bluetooth reader before enabling native diagnostics. Stopping reception on iDrive clears the current display but does not control the phone or the Bluetooth adapter.

Opt-in is temporary. The app validates each compact reading and drops stale, repeated or malformed observations. The relay has no independent keep-awake mechanism. If the Android monitor goes to sleep, the phone goes out of range or a map transfer occupies the connection, current readings expire. Observed charge history stays available for the service session. Temperature and speed totals are saved locally when there are sufficient readings.

## Check the car while parked

- Start with diagnostics **off**. Compare range, reported battery percentage, odometer, outside temperature and time with BMW. Record any missing or differently scaled values. The meaning of a reported hybrid charge value on this BEV must be confirmed on the vehicle.
- Stop other diagnostic readers first, including the Android OBD reader. With Full, if Manager grants read access, use **OPTION → Diagnostics** and press once. Compare the battery measurements and tyre values with independent measurements taken separately. Missing tyre data while parked can mean that the wheel sensors have not reported. Never drive just to test this app.
- During a normal parked charging session, compare the trace with the car and charger display. Power is the net flow at the pack. Energy added covers the observed interval. Timing uses available usable capacity from the route or a fallback of 37.9 kWh at 90% health, with a taper estimate. The target changes only the prediction.
- Open another BMW page, then reopen Wayline. With Manager service support and current consent, the trace can continue while the screen is closed and the unit is awake. Stopping the service ends live history. A fresh service starts with diagnostics off.
- To stop monitoring use **Diagnostics** again. Stop the app from Manager if necessary. **Clear learning** takes a second press. Remove route and search files in Manager separately if desired.

## Music and layout

Select Bluetooth audio in BMW and open the player on Android. Enable **Allow search and music controls** in Wayline, then use **MEDIA** if delivered or turn to Music. Press for the controls, turn and press for previous, play/pause or next. Android decides which player receives a key. Press BACK to leave the controls. The session can last up to two hours during an active phone trip. It does not read notifications or stream audio into the Wayline interface.

**Display → Automatic** responds to the size granted by the host. **Left 2/3** reserves the right third of a wide frame. A BMW widget appearing alongside it depends on the head unit compositor. See [Compatibility.md](Compatibility.md) for limits and the QNX test requirements.
