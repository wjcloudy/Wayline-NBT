## Wayline for the UK BMW i3

**Install wayline-0.5.6.nbt in NBT Manager.** The optional **Wayline-Auto-0.81.apk** is the same phone companion used for reading vehicle data, searching for destinations, sending routes, Android Auto and the battery widget. The combined parked kit contains those exact files, the public key, guides, licences and hashes. No second car service or OBD dongle is needed.

### Local readings now start automatically

- With Car data and Diagnostics granted, local polling starts at the first fresh stationary signal, including first launch. **OPTION → Car readings** saves On or Off across restarts. An existing saved Off remains Off.
- **OPTION → Data status** shows charge, power and cell reading ages and the number of tyres reporting. The collector pauses after losing the speed signal and waits for a fresh stop.
- For background collection grant Service and enable **Start with the car** in Manager. **Send car data** is separate, remains opt-in and stops within two hours. Only use it on a trusted network.

### Car and phone

- MENU opens All pages. Hold OPTION for the Control guide. MENU again minimises Wayline. The native screen adds the Drive power display, energy training views, i3 and i3s animations, cabin cutaway, battery flows, radio and phone audio information, and parked fault reads.
- In the phone app choose **Settings → BMW iDrive → Widget gauge** for a horizontal bar, open arc or vertical bar. The compact widget omits the car, branding and clock. Live i3 retains the illustration on the wider Android Auto page.
- Send a selected stop to Google Maps for an independent range estimate. Hosts control widget placement. An arbitrary active Maps route cannot be read by Wayline.
- Download the [unchanged UK map pack](https://github.com/wjcloudy/Wayline-NBT/releases/download/v0.5.3/Wayline-UK-20261227.zip) separately. Keep it zipped for import.

Read the [setup guide](https://github.com/wjcloudy/Wayline-NBT/blob/v0.5.6/docs/Drive.md) and [test results](https://github.com/wjcloudy/Wayline-NBT/blob/v0.5.6/release/results.txt). Bridge 1.26 is required. Manager 0.57.4 passed the local grant check. This private build is for parked evaluation. A phone APK alone cannot establish [trusted Android Auto projection](https://developer.android.com/training/cars/testing). Real QNX, the car's signals, startup after vehicle sleep and wireless coexistence need hardware testing.
