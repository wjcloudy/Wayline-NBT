## BMW i3 · Wayline NBT 0.5.8 and Android 0.82

**Private parked test** · [Car package](https://github.com/wjcloudy/Wayline-NBT/releases/download/v0.5.8/wayline-0.5.8.nbt) · [Complete kit](https://github.com/wjcloudy/Wayline-NBT/releases/download/v0.5.8/Wayline-i3-0.5.8-Auto-0.82-Parked.zip) · [Controller guide](https://github.com/wjcloudy/Wayline-NBT/releases/download/v0.5.8/iDrive-controls.png) · [48 native screens](https://github.com/wjcloudy/Wayline-NBT/releases/download/v0.5.8/Wayline-NBT.png)

Install the single signed NBT update in Manager. The existing **0.82 APK** and December UK map files still work. Sequence 19 uses the same developer key and needs Manager bridge 1.26. Keep Car data and Diagnostics enabled. Grant Service and select **Start with the car** and **Background car readings** for collection behind Android Auto. A saved Off persists. Phone sharing remains opt-in and applies to all paired Manager phones with Companion access.

### Drive

[See the instruments in motion](https://github.com/wjcloudy/Wayline-NBT/releases/download/v0.5.8/Simulated-Drive.mp4) · [Compare all 64 views](https://github.com/wjcloudy/Wayline-NBT/releases/download/v0.5.8/Wayline-Drive.html) · [Full width](https://github.com/wjcloudy/Wayline-NBT/releases/download/v0.5.8/Drive-wide.png) · [BMW split screen](https://github.com/wjcloudy/Wayline-NBT/releases/download/v0.5.8/Drive-split.png)

- **Jog Down** on Drive, turn to preview, press to save. **Right** toggles map sharing. **Left** and **BACK** cancel a preview. Try Orbit for power, G-force and tyres or Pulse for motor speed and torque.
- **Drive → OPTION → Power graph → Live** shows the measured update rate, Paired or Separate, and speed source. A simulated gateway delivered 4 Hz for combined pack voltage and current, or 3 Hz when it required separate requests. Physical rates depend on the i3. Normal remains the default.
- The collector asks for optional channels only when needed. Motor, tyre and temperature reads have separate clocks. The two peaks use 60 seconds of measured power. Only the graph and moving tracks interpolate. Efficiency opens at Contours with existing training retained.
- Allow optional receive-only **MOST** to try the second speed source. CDS remains the fallback. BMW range now comes from the instrument cluster using Diagnostics to make room for G-force. An estimated longitudinal reading is marked **Est**. Missing values stay blank. See [sources and limits](https://github.com/wjcloudy/Wayline-NBT/blob/v0.5.8/docs/Compatibility.md#refresh-and-speed-sources).

### Routes and announcements

- **Settings → Spoken turns** enables short UK English instructions on accepted Wayline routes with Wayline in front. It starts off. Test the audio example and the car’s radio or Bluetooth mix while parked. Phone-mirrored and expired guidance stay silent.
- In [Wayline Auto 0.82](https://github.com/wjcloudy/Wayline-NBT/releases/download/v0.5.8/Wayline-Auto-0.82.apk) use **Settings → BMW iDrive → Send UK files to iDrive**. Send the [map ZIP](https://github.com/wjcloudy/Wayline-NBT/releases/download/v0.5.7/Wayline-UK-20261227.zip) intact and [uk.wlg](https://github.com/wjcloudy/Wayline-NBT/releases/download/v0.5.7/uk.wlg) separately for offline routing. Use **Route source → auto** to try the phone first. Start **iDrive navigation** on the paired phone for live requests.
- With the December network, 987 of 992 CCS pins had a road within 120 m. The offline test calculated 852 of 992 CCS routes. The rest lacked a path or close road match. Check the actual site entrance. Offline directions cannot provide live traffic or availability.

[Parked checks](https://github.com/wjcloudy/Wayline-NBT/blob/v0.5.8/docs/ParkedTest.md) · [Test record](https://github.com/wjcloudy/Wayline-NBT/blob/v0.5.8/release/results.txt) · [File hashes](https://github.com/wjcloudy/Wayline-NBT/releases/download/v0.5.8/SHA256SUMS.txt)

Linux and ARM simulation cannot verify QNX hardware, live BMW signals or speaker mixing. This is a parked developer build. Use approved vehicle instruments and navigation. Projection in a real vehicle requires a trusted Android installation.
