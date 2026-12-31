# Parked check for NBT 0.5.13 and Android 0.86

Start with [Drive.md](Drive.md). Fit the car package through Manager. Leave the OBD port empty. Keep the car parked. The desktop tests used simulated signals. Record only pass, fail and approximate timings. Do not publish pairing codes, vehicle identifiers or private routes.

## Native display

1. Check Wayline is sequence 24 and Manager grants Car data, Diagnostics and Service on bridge 1.26. Remove competing diagnostic tools.
2. On a new install wait for a fresh BMW speed signal. **OPTION → Car readings** should show On. A saved Off stays off. Changing the switch applies to later trips. The adjacent live state may still say Waiting while data arrives.
3. Compare **Vehicle** with the BMW range and available charge. Press for tyres. In **OPTION → Data status** check ages for charge, power, cell temperatures and cell voltage. Missing tyres can be asleep. Do not treat missing readings as zeros.
4. Check **Battery** for voltage, current, net power, cell spread and temperature. With the car already charging, compare a steady interval with **Charging**. Pack power and charger output differ. Confirm a lost reading leaves a gap. Do not expect an immediate target prediction.
5. Try Up from a chart, an edit and a postcode. Turn to each top tab. Down returns focus. Go left past Car to open All pages. Confirm Left and BACK each return one level, MENU opens All pages, and MENU there minimises. Hold OPTION for the guide. Check the Display option if Manager doesn't resize the drawing surface.
6. Check **Diagnostics** separately while stationary. Read only. Avoid other readers. No automatic fault scan is part of local startup.
7. In Manager enable **Start with the car** and **Background car readings**. At the next normal wake, check for the service before opening the app. Minimise and return. The service can keep collecting while Manager permits it. It can end when the car sleeps. A stale speed feed pauses collection until a fresh heartbeat.
8. To test persistence, switch Car readings Off, restart the app and service, and check Off remains. Set On again while stopped and repeat. With no Service grant expect foreground operation only. If the preference cannot be saved, check available storage before relying on it.
9. Under Manager Settings try **drive**, **resume**, **auto** routing, Drive or Charging on and Music off. Check the tab disappears. Set **app** to restore local choices. Inspect **Drive → OPTION → Power updates** for observed gaps and the reason. Note the page, rate and last sample age if it stalls.
10. With the car stationary and unplugged, open **Drive**. Check **A1 Road**, then jog **Right** to **M1 Map** and **Left** to return. Jog **Down** for **A4 Panorama**. Check that the screen changes immediately. Use **OPTION → Instruments** to preview a change and cancel with **BACK**. Check that A4 survives reopening, Right still opens M1 and the Back and Menu arrows are legible at both widths. Turn in Map to check zoom in both directions and a fixed 60-second trace. Restore A1 if preferred.
11. Allow time for the tyres to report. Some readings need an earlier drive. In **Drive → OPTION → Power updates** try Normal, Faster and Live. Wait for six intervals. Record both measured rates, Paired or Separate and any gaps. Restore Normal if reads stall. A parked check should show CDS alone. Check motor, inverter and cell temperatures where supported. On Charging compare AC supply and 12 V and check battery health in a completed session. Verify that Efficiency opens at Contours with existing learning intact.
12. Turn down the radio, enable **Spoken turns** and check the example at a comfortable volume. Check radio return. Disable it if the mix is unsuitable. Open a native route and check guidance only after acceptance. A parked test cannot verify real turn timing.
13. Check both iDrive icon finishes and both colours, including the map. Relaunch and verify the selections. In Cabin, confirm the overhead driver seat matches the heat level where reported. Press for doors and boot. Compare with the parked car.
14. With [UK data](Maps.md) installed, check both dates and the elevation layer under **Map files**. With the car stationary, the free map and Training should hide the estimated slope. Press MAP repeatedly to check Journey, Overview, Places and Chargers. With a clear sky and no phone link, try **NAV → Nearby chargers → Navigate** at a nearby public site. Compare the route to the intended entrance, then **NAV → End guidance**. Check a BMW destination preview separately. Decline a preview and check that delayed replies do not change the page. No road test is required.

## Optional phone checks

- Install **Wayline-Auto-0.86.apk** on the phone. Choose **Pair Wayline** even if the Manager app is paired. Try **Scan car QR code** on Android 10 or later or join the car network manually. Compare all six digits on iDrive and the phone. Check **Car link → Car connection → Check file access**. Confirm that no battery page is shared by default.
- Open **Offline maps**. Check actual capacity. Confirm that a low limit prevents a large transfer. Download on home Wi-Fi, then send the saved files while parked. Check area and dates on the head unit. Leave existing maps alone if no update is needed.
- Select **OPTION → Send car data** on the head unit and **Read from iDrive** on the phone. Verify battery and tyre readings agree. Disable sharing and confirm phone readings go away while native readings continue.
- With sharing restored, choose **Keep widget live** on Android. Check the Stop notification. Choose each **Widget gauge** style and verify the updated panel on a host that offers a widget. It contains no wordmark, clock or car. Check a non-trip, a shared trip and a charging case independently.
- Choose **Car link → Navigate from iDrive → Start iDrive navigation** on the phone and lock it. Test a charger again. Look for phone guidance. Check a preview, cancel, then accept. Stop the notification and retry with auto and the offline file. The separate **Trip → Send to iDrive** and automatic transfer modes use phone guidance. Test with a public destination and verify the native route.
- With BMW audio selected, check radio playback and the optional YouTube Music link separately. Factory radio titles are unavailable on this runner. Cancel the link when done. Revoke Android notification access if no longer needed.

## Optional Android Auto checks

A real projected navigation session requires a compatible receiver and [trusted installation](https://developer.android.com/training/cars/testing). Direct APK installation is suitable for a phone and desktop check. The receiver's parked-test restrictions still apply.

1. Minimise native Wayline. Select the Android Auto receiver from Manager. Confirm the separate service and local Wi-Fi link remain active.
2. Open **Live i3** in the Android Auto launcher and compare the projected reading, the phone and the car. Test **Battery details**, **Find charger**, **Navigate**, rotary focus and BACK.
3. Choose a stop in Wayline and hand it to Maps. Only a matched stop should show an arrival prediction. A route created solely in Google Maps provides no stop or route back to Wayline. Dashboard widget placement is up to the host.
4. Stop the phone widget service and car sharing. After the next normal start, check phone sharing has not restarted. Native readings can stay On independently.

If the test fails, retain the error message and versions. Use Manager to stop Wayline and disable its startup. Never override a compatibility or signature check. See the [current results](../release/results.txt) and [older 0.5.3 procedure](https://github.com/wjcloudy/Wayline-NBT/blob/v0.5.3/docs/ParkedTest.md).
