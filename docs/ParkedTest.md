# Test the i3 data service with Foundry installed

**Park the car and leave the OBD port empty.** Wayline Full contains both the native viewer and the background service. Launching Wayline starts the service automatically on a compatible Manager. Check it with iDrive and the existing NBT Manager phone app first. No additional service, diagnostic app, PC, internet API, BMW account, map download or Wayline phone APK is needed to read the car locally.

## Quick check for an installed copy

1. Keep iDrive awake. Close other diagnostic readers. Leave **Phone battery** off. It accepts a phone OBD reader in the opposite direction. On Vehicle, compare the outside air, range and odometer with BMW before starting diagnostics.
2. In native Wayline open **OPTION → Diagnostics**. Look for **Background / Until service stops**. Press the controller once if it says **Off**. Wait for **Reading** and check the Battery page against BMW. A reading can come from a single sensor. Check each field separately.
3. For a local test, press **MENU**, leave iDrive awake and open App Manager again. Look for **Service running** on the Wayline row once the viewer has ended. Do not hold the dial on that row or use Stop. Those actions stop the service. Return to Wayline after a minute and check that the monitoring session survived. A stationary charging session is useful for checking whether power history grew in the background.
4. For a phone test, return to native Wayline, turn on **OPTION → Send car data** and use **Car → Wayline → Phone page** in the existing Manager phone app. Check for **Wayline EV1** and **Wayline TY1** before and after MENU. Watch the timestamps for at least 15 seconds. Use a trusted local network. Sharing can expose the readings to **all approved Manager phones with Companion access** for up to two hours. Turn it off when done.
5. With data still arriving, open Foundry Android Auto and check for continuing timestamps again. Test this separately from just leaving the native screen. The simultaneous car test remains outstanding. A failure at projection start can be caused by Wi-Fi switching or loss of the service. Check the service indicator first, then verify the phone is on the same car network.
6. Reopen Wayline. Switch off **Send car data** and **Diagnostics**. Check the two data lines disappear. End the service using Stop in Manager.

[Manager's background service](https://github.com/NBTFoundry/manager/blob/v0.57.4/docs/service-bridge.md) can start with the car if that option is enabled. It is optional for this test. Starting a fresh service **does not grant diagnostic or sharing consent**. Normal sleep and shutdown can interrupt collection. **Monitoring stops on exit** identifies a foreground-only session. **Connecting** or **Service error** needs resolving before testing the phone.

### Read the Manager phone page

The two records travel over the existing [Manager Companion phone page](https://github.com/NBTFoundry/manager/blob/v0.57.4/docs/in-car-procedure.md#7e-phone-page). The service tries to refresh this page about every 1.5 seconds. The phone UI can refresh more slowly. A changing timestamp proves delivery. Check the following fields to establish what the car actually supplied.

| Example prefix or status | Meaning |
| --- | --- |
| `Wayline EV1 1798506000 S 673` | Example only. Timestamp in seconds, direct SME charge source, 67.3%. Compare with BMW. |
| `C` after the timestamp | Generic CDS percentage. Its meaning and scale on this i3 need checking at several charge levels. |
| `X` after the timestamp | No current percentage. Other fields may still be valid. |
| `Wayline TY1` | Wheel pairs in front-left, front-right, rear-left, rear-right order. Pressure is in millibar, temperature in °C. |
| `-9999` | Unavailable value. A line made up of missing fields is still a working transport. |
| **No link** or **Manager Companion unavailable** | Check Manager version and the Phone screen permission. |
| **No channel** or **Not granted** | Check Full edition, Manager runner and diagnostic permission. |
| **No gateway** or **No reply** | The head unit has no confirmed path or response for that read. Wi-Fi pairing cannot supply a missing battery reading. |

There is no need to send a complete log. Record the Manager version, diagnostic status, whether the footer says Background, the source letter, whether timestamps advanced after MENU and during projection, and which pack and tyre fields appeared. Omit VIN, location, network details, codes and phone keys.

## 1. Manager and package requirements

Check the **head-unit Manager version** on the paired phone under **Car**. Full needs bridge 1.26 with the [diagnostic runner](https://github.com/NBTFoundry/manager/blob/v0.57.4/docs/diag-bridge.md#wire). Local grant checks passed with [Manager 0.57.4](https://github.com/NBTFoundry/manager/releases/tag/v0.57.4) and 0.57.2. The older 0.43.0 supports Core only, which omits pack and wheel diagnostic access. Accept only the permissions the package declares.

| [Manager permission](https://github.com/NBTFoundry/manager/blob/v0.57.4/docs/permissions.md) | What the service uses it for |
| --- | --- |
| Background | Continue sampling with another app on screen |
| Car data | BMW vehicle signals, including range, speed and outside air where available |
| Engine data | Read-only access on this EV to the SME battery computer and DSC wheel data |
| Phone screen | Publish the temporary Companion feed to paired phones |
| Your files | Local Wayline route and map files |

On updates, Manager may show only added permissions. Wayline does not need permission to clear codes, control the car or send car commands.

An optional [Manager self-test](https://github.com/NBTFoundry/manager/blob/v0.57.4/docs/self-test.md) can help **before** starting Wayline. In App Manager choose **Settings → Maintenance → Self test** while parked with iDrive awake. It stops running apps and plays a tone. Use BACK to skip touch input. Look for car data, phone page and control units. Manager 0.57.4 [checks address 29](https://github.com/NBTFoundry/manager/blob/v0.57.4/apps/selftest/diag_probe.cpp#L16) for a generic response. It omits the SME at 07. Only Wayline's actual reads can establish whether these specific signals are available to this app.

## 2. Install the native Full build

1. If needed, pair the [NBT Manager Android app](https://play.google.com/store/apps/details?id=org.nbtfoundry.manager) using **App Manager → Settings → Pairing → Add Phone → Wi-Fi**. Scan the code from **Pair a car** and compare all six digits. Confirm only your own device.
2. Extract **Wayline-i3-0.5.3-Auto-0.78-Parked.zip** or the native-only **Wayline-EVO-0.5.3.zip**. Both contain the same Full package. Copy **wayline-public.pem** and **wayline-0.5.3.nbt** to the phone. In Manager, find **Car → Tools** or **Manage → Developer keys**. Read the current list. Only if absent, import the public key. Confirm on iDrive only if the fingerprint is **aac9 9184 8083 eb97** and you trust the developer. This grants ongoing trust to the signing key. Full hashes are in INSTALL.txt.
3. In Manager use **More → Downloads → Add file**. Choose **wayline-0.5.3.nbt**, select **Install**, review the app identity and requests on iDrive, then confirm. Expect Wayline Full, sequence 12. Diagnostic access to the battery and wheel controllers should be **read-only**. Stop on any mismatch. Core and Full share an app identity, so install one edition.
4. Open **Media/Radio → App Manager → Wayline**. Check that the controller and Back work. The module never generates demo readings. Leave **Phone battery** off throughout this test.

## 3. Verify the car readings before relying on the phone

| Test | What to look for |
| --- | --- |
| Diagnostics off | Compare BMW range, outside temperature and odometer against the dashboard. Record missing values as missing. |
| Stop all other diagnostic tools. Select **OPTION → Diagnostics** and press the dial once. | Look for **Reading**. Allow about a minute for successive readings. Check the battery percentage against BMW. On Battery look for fresh voltage, current, cell temperature and voltage difference. One valid signal does not validate the others. |
| Open Tyres | Check four pressures and temperatures if the car supplies them. Sensors can be asleep while parked. Do not drive to wake them for this test. |
| During an ordinary stationary charging session | Confirm positive power and a growing trace. The app shows net pack power, which can differ from the charger display. Note the time, battery %, mean cell temperature and voltage spread. |
| Leave with MENU, keep iDrive awake, then return | With the service granted and running, readings and the charge trace should advance. Sleep, shutdown or lack of service support can interrupt them. |

**No channel**, **Not granted** or **Unavailable** calls for checking the installed edition, bridge and Manager permissions. **Gateway busy** means stop competing readers. **No gateway**, **No reply**, **Unsupported** or persistent **Waiting** means the data is unverified. Record the exact message and turn monitoring off. Never assume dashes are zero. Stop the test on abnormal iDrive behaviour, warnings or implausible readings.

## 4. Read the same data on the Pixel

1. Wait for a fresh zero speed from iDrive while parked. Choose **OPTION → Send car data** in native Wayline. Confirm sharing is active. Only use a trusted car network. For up to two hours, all approved Manager phones with Companion access can read the shared page. Requests are signed and the local HTTP responses are unencrypted.
2. Use the **regular Wayline Auto** phone app, package `dev.wayline.autopreview`. The `dev.wayline.dhu` SIM is isolated and cannot read the car. Decide on Play distribution before installing if you also want projection, because different signing keys can require a reinstall and re-pairing.
3. Enable phone location, allow precise location and join the car’s Wi-Fi. In **Wayline Auto → Settings → BMW iDrive**, choose the matching Wi-Fi Direct or car hotspot connection. Open a new pairing prompt in Manager on the car. Select **Pair with iDrive**, request a code, compare it, approve on the car and select **Check confirmation**. This is a second pairing separate from NBT Manager.
4. Enable **Read from iDrive**. Look for **Live iDrive · SME**. Compare the source, time, battery and temperature with the car. If only **CDS** is available, leave the percentage unverified until checked against BMW at several charge levels. The hybrid battery channel can have a different meaning. If verified, NBT needs two presses on **OPTION → BMW CDS level**, and the phone has a separate **Verify BMW CDS percentage** setting. Revoke the NBT choice with one press. Confirm that the forecast disappears when no other trusted source is present.
5. Leave the native viewer with MENU. Check that the phone keeps receiving fresh updates. Turn **Send car data** off and verify that live estimates clear within about seven seconds of the last page. Re-enable only if continuing.

## 5. Test Android Auto separately

Install the [Foundry Android Auto receiver](https://github.com/NBTFoundry/nf-android-auto/releases/tag/v0.12.1) on a supported head unit using Manager. Test ordinary projection first. Use [Google Play Internal App Sharing](https://support.google.com/googleplay/android-developer/answer/9844679?hl=en-GB) with an authorised Play Console account or a properly signed internal test track for Wayline. [Google requires a trusted install](https://developer.android.com/training/cars/testing#test-real-vehicles) for real-vehicle navigation apps built with the Car App Library. A manually installed APK is sufficient for handset checks only.

Start the Wayline service and consented feed, leave the viewer, then launch the receiver. Keep the phone on the same supported car network as projection. USB projection by itself does not transport the Companion feed. Look for matching fresh battery data in Wayline Auto. If it drops only when projection starts, record the receiver version, Wi-Fi mode and status. The receiver-side panel beside Maps is a separate Linux experiment. It is absent from the car builds.

With the phone connected and no trip running, open **Journey and battery → Battery**. Check Pack and Tyres. A precise, fresh GPS fix with measured stationary speed is needed for the parked details. During a normal charging session wait for sustained positive pack power and compare the graph, temperatures and cell spread. Do not count regeneration as evidence of charging. Record missing channels separately.

Watch **Send car data** for time remaining. In the final ten minutes check the countdown warning. Stop sharing or let it expire and check that the live figures clear. Start a new session only while parked.

## Finish

Turn off phone reading, **Send car data** and **Diagnostics**. Stop Wayline in Manager when finished. Service restarts require fresh consent. If removing the software, also remove unneeded phone pairings and the developer key if no other app depends on it. See INSTALL.txt for rollback and file removal.

See [signal sources and compatibility](Compatibility.md) for the mapping of the nine diagnostic reads. The Linux tests use simulated sensors. The actual i3 gateway, battery, tyres and simultaneous Android Auto operation remain unverified.
