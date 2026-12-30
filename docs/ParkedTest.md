# Parked check for NBT 0.5.6 and Android 0.81

Start with [Drive.md](Drive.md). Fit the car package through Manager. Leave the OBD port empty. Keep the car parked. The desktop tests used simulated signals. Record only pass, fail and approximate timings. Do not publish pairing codes, vehicle identifiers or private routes.

## Native display

1. Check Wayline is sequence 17 and Manager grants Car data, Diagnostics and Service on bridge 1.26. Remove competing diagnostic tools. Leave Phone battery off.
2. On a new install wait for a fresh stationary speed signal. **OPTION → Car readings** should show On. A saved Off stays off. Changing the switch applies to later trips. The adjacent live state may still say Waiting while data arrives.
3. Compare **Vehicle** with the BMW range and available charge. Press for tyres. In **OPTION → Data status** check ages for charge, power, cell temperatures and cell voltage. Missing tyres can be asleep. Do not treat missing readings as zeros.
4. Check **Battery** for voltage, current, net power, cell spread and temperature. With the car already charging, compare a steady interval with **Charging**. Pack power and charger output differ. Confirm a lost reading leaves a gap. Do not expect an immediate target prediction.
5. Turn, press, tilt and use BACK through MENU, the six shortcut groups, the Control guide and the current page. Test Minimise. If the actual drawing area becomes narrow, check the layout. When the host does not resize the surface use the Display option.
6. Check **Diagnostics** separately while stationary. Read only. Avoid other readers. No automatic fault scan is part of local startup.
7. In Manager enable **Start with the car**. At the next normal wake, check for the service before opening the app. Minimise and return. The service can keep collecting while Manager permits it. It can end when the car sleeps. A stale speed feed pauses collection until the next fresh stop.
8. To test persistence, switch Car readings Off, restart the app and service, and check Off remains. Set On again while stopped and repeat. With no Service grant expect foreground operation only. If the preference cannot be saved, check available storage before relying on it.

## Optional phone checks

- Install **Wayline-Auto-0.81.apk** on the phone. Pair in **Settings → BMW iDrive** and check Files access. Confirm that no battery page is shared by default.
- Select **OPTION → Send car data** on the head unit and **Read from iDrive** on the phone. Verify battery and tyre readings agree. Disable sharing and confirm phone readings go away while native readings continue.
- With sharing restored, choose **Keep battery widget live** on Android. Check the Stop notification. Choose each **Widget gauge** style and verify the updated panel on a host that offers a widget. It contains no wordmark, clock or car. Check a non-trip, a shared trip and a charging case independently.
- Test **Send current route** with a public destination. Then try automatic transfer. Confirm the destination and route on **Journey**. New routing needs network access. [The UK map](Maps.md) is a separate import.
- With BMW audio selected, check radio metadata and the optional YouTube Music link separately. Cancel the link when done. Revoke Android notification access if no longer needed.

## Optional Android Auto checks

A real projected navigation session requires a compatible receiver and [trusted installation](https://developer.android.com/training/cars/testing). Direct APK installation is suitable for a phone and desktop check. The receiver's parked-test restrictions still apply.

1. Minimise native Wayline. Select the Android Auto receiver from Manager. Confirm the separate service and local Wi-Fi link remain active.
2. Open **Live i3** in the Android Auto launcher and compare the projected reading, the phone and the car. Test **Battery details**, **Find charger**, **Navigate**, rotary focus and BACK.
3. Choose a stop in Wayline and hand it to Maps. Only a matched stop should show an arrival prediction. A route created solely in Google Maps provides no stop or route back to Wayline. Dashboard widget placement is up to the host.
4. Stop the phone widget service and car sharing. After the next normal start, check phone sharing has not restarted. Native readings can stay On independently.

If the test fails, retain the error message and versions. Use Manager to stop Wayline and disable its startup. Never override a compatibility or signature check. See the [current results](../release/results.txt) and [older 0.5.3 procedure](https://github.com/wjcloudy/Wayline-NBT/blob/v0.5.3/docs/ParkedTest.md).
