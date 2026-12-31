# Parked check for NBT 0.5.9 and Android 0.82

Start with [Drive.md](Drive.md). Fit the car package through Manager. Leave the OBD port empty. Keep the car parked. The desktop tests used simulated signals. Record only pass, fail and approximate timings. Do not publish pairing codes, vehicle identifiers or private routes.

## Native display

1. Check Wayline is sequence 20 and Manager grants Car data, Diagnostics and Service on bridge 1.26. Remove competing diagnostic tools. Leave Phone battery off.
2. On a new install wait for a fresh BMW speed signal. **OPTION → Car readings** should show On. A saved Off stays off. Changing the switch applies to later trips. The adjacent live state may still say Waiting while data arrives.
3. Compare **Vehicle** with the BMW range and available charge. Press for tyres. In **OPTION → Data status** check ages for charge, power, cell temperatures and cell voltage. Missing tyres can be asleep. Do not treat missing readings as zeros.
4. Check **Battery** for voltage, current, net power, cell spread and temperature. With the car already charging, compare a steady interval with **Charging**. Pack power and charger output differ. Confirm a lost reading leaves a gap. Do not expect an immediate target prediction.
5. Try Up from a chart, an edit and a postcode. Turn to each top tab. Down returns focus. Go left past Car to open All pages. Confirm Left and BACK each return one level, MENU opens All pages, and MENU there minimises. Hold OPTION for the guide. Check the Display option if Manager doesn't resize the drawing surface.
6. Check **Diagnostics** separately while stationary. Read only. Avoid other readers. No automatic fault scan is part of local startup.
7. In Manager enable **Start with the car** and **Background car readings**. At the next normal wake, check for the service before opening the app. Minimise and return. The service can keep collecting while Manager permits it. It can end when the car sleeps. A stale speed feed pauses collection until a fresh heartbeat.
8. To test persistence, switch Car readings Off, restart the app and service, and check Off remains. Set On again while stopped and repeat. With no Service grant expect foreground operation only. If the preference cannot be saved, check available storage before relying on it.
9. Under Manager Settings try **drive**, **resume**, **auto** routing, Auto Drive and Charging on and Music off. Check the tab disappears. Set **app** to restore local choices. Inspect **Drive → OPTION → Power graph** for observed gaps and the reason. Note the page, rate and last sample age if it stalls.
10. Unplugged and stationary, choose **Drive → Down**. Turn from Panorama to Orbit and Vector. **Right** switches map and full. **BACK** cancels. Try again, press to save and reopen. In **Power graph** press and rotate through Normal, Faster and Live. Wait for at least six intervals. Record both measured rates, Paired or Separate and gaps. Restore Normal if reads stall. Stationary CDS alone is expected. A parked check cannot confirm extra instrument-cluster samples in motion or lateral acceleration.
11. On **Thermal**, give the wheels time to report. Some readings may require an earlier drive. On Charging compare AC supply and 12 V, then open a completed session to check health where available. Confirm **Efficiency** opens at Contours and the saved training cells are retained.
12. Turn down the radio, enable **Spoken turns** and check the example at a comfortable volume. Check radio return. Disable it if the mix is unsuitable. Open a native route and check guidance only after acceptance. A parked test cannot verify real turn timing.
10. With [UK data](Maps.md) installed, check both dates under **Map files**. With a clear sky and no phone link, try **NAV → Nearby chargers → Navigate** at a nearby public site. Compare the route to the intended entrance, then **NAV → End guidance**. Check a BMW destination preview separately. Decline a preview and check that delayed replies do not change the page. No road test is required.

## Optional phone checks

- Install **Wayline-Auto-0.82.apk** on the phone. Pair in **Settings → BMW iDrive** and check Files access. Confirm that no battery page is shared by default.
- Select **OPTION → Send car data** on the head unit and **Read from iDrive** on the phone. Verify battery and tyre readings agree. Disable sharing and confirm phone readings go away while native readings continue.
- With sharing restored, choose **Keep battery widget live** on Android. Check the Stop notification. Choose each **Widget gauge** style and verify the updated panel on a host that offers a widget. It contains no wordmark, clock or car. Check a non-trip, a shared trip and a charging case independently.
- Start **iDrive navigation** on the phone and lock it. Test a charger again. Look for phone guidance. Check a preview, cancel, then accept. Stop the notification and retry with auto and the offline file. The separate **Send current route** and automatic transfer modes use phone guidance. Test with a public destination and verify the native route.
- With BMW audio selected, check radio playback and the optional YouTube Music link separately. Factory radio titles are unavailable on this runner. Cancel the link when done. Revoke Android notification access if no longer needed.

## Optional Android Auto checks

A real projected navigation session requires a compatible receiver and [trusted installation](https://developer.android.com/training/cars/testing). Direct APK installation is suitable for a phone and desktop check. The receiver's parked-test restrictions still apply.

1. Minimise native Wayline. Select the Android Auto receiver from Manager. Confirm the separate service and local Wi-Fi link remain active.
2. Open **Live i3** in the Android Auto launcher and compare the projected reading, the phone and the car. Test **Battery details**, **Find charger**, **Navigate**, rotary focus and BACK.
3. Choose a stop in Wayline and hand it to Maps. Only a matched stop should show an arrival prediction. A route created solely in Google Maps provides no stop or route back to Wayline. Dashboard widget placement is up to the host.
4. Stop the phone widget service and car sharing. After the next normal start, check phone sharing has not restarted. Native readings can stay On independently.

If the test fails, retain the error message and versions. Use Manager to stop Wayline and disable its startup. Never override a compatibility or signature check. See the [current results](../release/results.txt) and [older 0.5.3 procedure](https://github.com/wjcloudy/Wayline-NBT/blob/v0.5.3/docs/ParkedTest.md).
