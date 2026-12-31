## BMW i3 · Wayline NBT 0.5.9 and Android 0.82

**Private parked test** · [Car package](https://github.com/wjcloudy/Wayline-NBT/releases/download/v0.5.9/wayline-0.5.9.nbt) · [Complete kit](https://github.com/wjcloudy/Wayline-NBT/releases/download/v0.5.9/Wayline-i3-0.5.9-Auto-0.82-Parked.zip) · [Controller guide](https://github.com/wjcloudy/Wayline-NBT/releases/download/v0.5.9/iDrive-controls.png) · [48 native screens](https://github.com/wjcloudy/Wayline-NBT/releases/download/v0.5.9/Wayline-NBT.png)

Install the single signed NBT update in Manager. The existing **0.82 APK** and December UK map files still work. Sequence 20 uses the same developer key and needs Manager bridge 1.26. Keep Car data and Diagnostics enabled. Grant Service and select **Start with the car** and **Background car readings** for collection behind Android Auto. A saved Off persists. Phone sharing remains opt-in and applies to all paired Manager phones with Companion access.

### Drive

[See the instruments in motion](https://github.com/wjcloudy/Wayline-NBT/releases/download/v0.5.9/Simulated-Drive.mp4) · [Compare all 64 views](https://github.com/wjcloudy/Wayline-NBT/releases/download/v0.5.9/Wayline-Drive.html) · [Full width](https://github.com/wjcloudy/Wayline-NBT/releases/download/v0.5.9/Drive-wide.png) · [BMW split screen](https://github.com/wjcloudy/Wayline-NBT/releases/download/v0.5.9/Drive-split.png)

- **Jog Down** on Drive, turn to preview, press to save. **Right** toggles map sharing. **Left** and **BACK** cancel a preview. Try Orbit for power, G-force and tyres or Pulse for motor speed and torque.
- **Drive → OPTION → Power graph → Live** shows [measured power and speed rates](https://github.com/wjcloudy/Wayline-NBT/releases/download/v0.5.9/Power-rate.png). On the simulator combined pack voltage and current reached 4 Hz. Separate reads reached 3 Hz. With 40 ms per simulated reply, Orbit averaged 3.31 and 2.37 Hz respectively. The i3’s actual rate is unknown. Normal remains the default.
- The collector asks for optional channels only when needed. Motor, tyre and temperature reads have separate clocks. The two peaks use 60 seconds of measured power. Only the graph and moving tracks interpolate. Efficiency opens at Contours with existing training retained.
- **CDS + cluster** means the speed dial recently used the second source. Extra instrument-cluster readings only run while moving, when needed, in gaps between power reads. Standstill, stale data, disagreement, fast CDS or a slow gateway leave the standard speed feed in charge. BMW range now uses the instrument cluster via Diagnostics to make room for G-force. An estimated longitudinal reading is marked **Est**.
- The ARM runner does not expose desktop raw MOST packets to this app. This build removes that permission. Speed, range and power use the existing Car data and Diagnostics grants. BMW radio continues independently without station titles in Wayline. See [sources and limits](https://github.com/wjcloudy/Wayline-NBT/blob/v0.5.9/docs/Compatibility.md#refresh-and-speed-sources).

### Routes and announcements

- **Settings → Spoken turns** enables short UK English instructions on accepted Wayline routes with Wayline in front. It starts off. Test the audio example and the car’s radio or Bluetooth mix while parked. Phone-mirrored and expired guidance stay silent.
- In [Wayline Auto 0.82](https://github.com/wjcloudy/Wayline-NBT/releases/download/v0.5.9/Wayline-Auto-0.82.apk) use **Settings → BMW iDrive → Send UK files to iDrive**. Send the [map ZIP](https://github.com/wjcloudy/Wayline-NBT/releases/download/v0.5.7/Wayline-UK-20261227.zip) intact and [uk.wlg](https://github.com/wjcloudy/Wayline-NBT/releases/download/v0.5.7/uk.wlg) separately for offline routing. Use **Route source → auto** to try the phone first. Start **iDrive navigation** on the paired phone for live requests.
- With the December network, 987 of 992 CCS pins had a road within 120 m. The offline test calculated 852 of 992 CCS routes. The rest lacked a path or close road match. Check the actual site entrance. Offline directions cannot provide live traffic or availability.

[Parked checks](https://github.com/wjcloudy/Wayline-NBT/blob/v0.5.9/docs/ParkedTest.md) · [Test record](https://github.com/wjcloudy/Wayline-NBT/blob/v0.5.9/release/results.txt) · [File hashes](https://github.com/wjcloudy/Wayline-NBT/releases/download/v0.5.9/SHA256SUMS.txt)

Linux and ARM simulation cannot verify QNX hardware, live BMW signals or speaker mixing. This is a parked developer build. Use approved vehicle instruments and navigation. Projection in a real vehicle requires a trusted Android installation.
