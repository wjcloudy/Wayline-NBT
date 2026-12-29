Wayline for BMW i3 | Android Auto test builds 0.78

To see the screens, open Wayline-i3-screens.html in a browser. It works offline.
Use Left and Right to step through the earlier 0.77 host captures.
For current 0.78 test renders, use the Wayline Auto offline walkthrough.

To try the rotary controller with the USB phone, open Start Wayline SIM.cmd
in the project root. In the Desktop Head Unit, turn with 1 and 2, nudge with
the arrows, press with Enter and go back with Backspace. If the right dock
has focus, nudge left into Wayline. A turn may first wake the action strip.
Check the outline before selecting. The phone can give focus to a notification.

The lightning bolt opens route chargers. The battery icon opens four choices
for range, efficiency, battery and tyre readings, and charging. On the SIM phone screen, choose 25% then A40 and Map
to test a charge stop. For a power graph, choose Charging, wait for a stationary
charge and several readings, then select Battery and Charging in the DHU.

Wayline-0.78-SIM-debug.apk is the replay app (dev.wayline.dhu). This is the one
used by the launcher. It uses synthetic sensor data and a test route over USB.
Wayline-0.78-Auto-rotary-debug.apk is a separate development preview
(dev.wayline.autopreview). It expects a real data source for vehicle readings.
For the first parked test use Wayline-EVO-0.5.3.zip from the project root.
Start with the native app. Compare individual values with the BMW displays.
See ../../docs/ParkedTest.md for the complete checklist and rollback.

For handset-only testing use the regular Auto APK. To project Wayline Auto
in a car, use a trusted install via Play Internal App Sharing or an internal
test track. Android Auto's unknown-sources option excludes Car App Library
navigation apps. A change of signing key can require a new installation.
Neither APK can be installed on iDrive. These are private development builds.

Use Stop Wayline SIM.cmd to end the session. Stop the head unit server on the phone.
See ../../docs/DesktopHeadUnit.md for setup, test cases and limitations.
