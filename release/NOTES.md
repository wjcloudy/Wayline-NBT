## BMW i3 · Wayline NBT 0.5.11 and Android 0.84

**Private parked test** · [Quick start PDF](https://github.com/wjcloudy/Wayline-NBT/releases/download/v0.5.11/Wayline-Start.pdf) · [Car package](https://github.com/wjcloudy/Wayline-NBT/releases/download/v0.5.11/wayline-0.5.11.nbt) · [Complete kit](https://github.com/wjcloudy/Wayline-NBT/releases/download/v0.5.11/Wayline-i3-0.5.11-Auto-0.84-Parked.zip) · [Controller guide](https://github.com/wjcloudy/Wayline-NBT/releases/download/v0.5.11/iDrive-controls.png) · [48 native screens](https://github.com/wjcloudy/Wayline-NBT/releases/download/v0.5.11/Wayline-NBT.png)

Install the single signed Manager package for the display and background service. Local readings start after a fresh speed signal and Manager permission. An explicit Off persists. Phone sharing is separate and off by default. Use the new APK for signed regional updates. Existing December UK map files remain valid.

### Phone companion

- [Illustrated guide](https://github.com/wjcloudy/Wayline-NBT/blob/v0.5.11/README.md) with the phone planner, live readings, map upload and iDrive pages. The new dark blue phone display uses a smaller i3, a low-light background and separate controls for the phone and car.
- Use **Pair Wayline** once, even if the NBT Manager app is paired. Keep the Manager pairing. On iDrive open **NBT Manager → Settings → Pair a phone**, request a code on Android, then match the digits and confirm.
- **Settings → Phone navigation** chooses Wayline or Google Maps for new phone trips. **Trip → Send to iDrive** transfers an active trip. **Car link → Car readings** handles live data. See [all iDrive settings](https://github.com/wjcloudy/Wayline-NBT/blob/v0.5.11/docs/Settings.md).

### Size and appearance

- The I0 monogram identifies the NBT and Android apps. Cabin stays directly overhead, with driver heat, door, bonnet and boot indicators. All 480 exterior and battery frames remain. The new packing format preserves their decoded pixels.
- The signed installer is **54.62 MiB**, down from 63.28 MiB in 0.5.9. Uncompressed resources are **81.84 MiB**. Optional maps are separate.
- Choose Ice blue or Ember, including the map. Settings offers Frost and Clear ring controller icons. The battery percentage changes from white to orange at 30% and red at 10%. The top-left Up cue now reads Menu.

### Drive

[See the instruments in motion](https://github.com/wjcloudy/Wayline-NBT/releases/download/v0.5.11/Simulated-Drive.mp4) · [Compare Road, Map and Panorama](https://github.com/wjcloudy/Wayline-NBT/releases/download/v0.5.11/Wayline-Drive.html) · [Full width](https://github.com/wjcloudy/Wayline-NBT/releases/download/v0.5.11/Drive-wide.png) · [BMW split screen](https://github.com/wjcloudy/Wayline-NBT/releases/download/v0.5.11/Drive-split.png)

- **Right** switches between **Instruments** and **M1 Map**. **A1 Road** is the default. For centred speed and a full-width power trace, jog **Down** in Drive, press **Instruments**, turn to **A4 Panorama** and press to save. Press **BACK** to return. Changing the instruments leaves the map layout alone.
- **Left** and **BACK** cancel an edit or return from Map to Instruments. **Up** reaches the menu. Turn left to zoom out on Map, right to zoom in. The Map trace stays at 60 seconds. Turn on the instruments to change history. Named buttons keep their glass finish. The old 16-layout setting migrates to A1, preserving the map choice and other settings.
- **Drive → OPTION → Power updates → Live** shows [measured power and speed rates](https://github.com/wjcloudy/Wayline-NBT/releases/download/v0.5.11/Power-rate.png). On the simulator combined pack voltage and current reached 4 Hz. Separate reads reached 3 Hz. At 40 ms per simulated reply the two paths delivered about 3.3 and 2.4 Hz. The i3’s actual rate is unknown. Normal remains the default.
- The collector asks for optional channels only when needed. Motor, tyre and temperature reads have separate clocks. The two peaks use 60 seconds of measured power. Only the graph and moving tracks interpolate. Efficiency opens at Contours with existing training retained.
- **CDS + cluster** means the speed dial recently used the second source. Extra instrument-cluster readings only run while moving, when needed, in gaps between power reads. Standstill, stale data, disagreement, fast CDS or a slow gateway leave the standard speed feed in charge. BMW range uses the instrument cluster via Diagnostics.
- The ARM runner does not expose desktop raw MOST packets to this app. No raw MOST grant is required. Speed, range and power use the existing Car data and Diagnostics grants. BMW radio continues independently without station titles in Wayline. See [sources and limits](https://github.com/wjcloudy/Wayline-NBT/blob/v0.5.11/docs/Compatibility.md#refresh-and-speed-sources).

### Routes and announcements

- **Settings → Spoken turns** enables short UK English instructions on accepted Wayline routes with Wayline in front. It starts off. Test the audio example and the car’s radio or Bluetooth mix while parked. Phone-mirrored and expired guidance stay silent.
- In [Wayline Auto 0.84](https://github.com/wjcloudy/Wayline-NBT/releases/download/v0.5.11/Wayline-Auto-0.84.apk) open **Offline maps**. Use **Choose map files** to select a ZIP and optional matching WLG in Drive. Check Manager space and tap **Send to iDrive**. **Install on this phone** updates Android Auto as well. **Download a map instead** needs read access while this repo is private. [Manual files](https://github.com/wjcloudy/Wayline-NBT/releases/tag/maps-20261231) work without a token in the app.
- One area at a time, covering the UK, Ireland, Belgium, Luxembourg or Nord-Pas-de-Calais in France. Check both dates under Map files. The full UK update with routing needs 1.22 GiB plus staging. The car's Wayline Files allowance is capped at 1,536 MiB, with an optional lower phone transfer cap. [Storage, data sources and USB](https://github.com/wjcloudy/Wayline-NBT/blob/v0.5.11/docs/Maps.md).
- Choose **Route source → auto** to try the paired phone first. Choose **Car link → Navigate from iDrive → Start iDrive navigation** on the phone for live requests. A matching road pack enables local fallback.
- With the December network, 987 of 992 CCS pins had a road within 120 m. The offline test calculated 852 of 992 CCS routes. The rest lacked a path or close road match. Check the actual site entrance. Offline directions cannot provide live traffic or availability.

[Parked checks](https://github.com/wjcloudy/Wayline-NBT/blob/v0.5.11/docs/ParkedTest.md) · [Test record](https://github.com/wjcloudy/Wayline-NBT/blob/v0.5.11/release/results.txt) · [File hashes](https://github.com/wjcloudy/Wayline-NBT/releases/download/v0.5.11/SHA256SUMS.txt)

Linux and ARM simulation cannot verify QNX hardware, live BMW signals or speaker mixing. This is a parked developer build. Use approved vehicle instruments and navigation. Projection in a real vehicle requires a trusted Android installation.
