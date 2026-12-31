# Wayline cockpit for the BMW i3

For the current packages and actual startup behaviour use [Drive.md](Drive.md). NBT 0.5.11 automatically reads locally after a fresh speed heartbeat with Manager access. A saved Off persists. Phone sharing and automatic startup in Manager remain separate. Android 0.84 combines the phone companion and projected app.

This is the design and engineering plan. The test report and release notes record which parts have shipped and which ones still need an in-car check.

## 1. Design goal

Use Wayline for the everyday trip from the driver's seat. Start with the state of the car, pick a destination or an available saved route, check energy and charging, play music and return to the map in one action. The 2021 UK i3 has a rotary controller. Every task needs to work without touching the screen. Use the 1440 × 540 canvas and a 960 × 540 compact layout. Keep the dark glass finish, restrained blue lighting, legible numbers, a consistent area for instructions and no automatic carousel.

| Reference | Decision for this car |
| --- | --- |
| [BMW QuickSelect](https://www.press.bmwgroup.com/usa/article/detail/T0410518EN_US/bmw-presents-the-new-bmw-idrive?language=en_US) and [Panoramic iDrive](https://www.press.bmwgroup.com/asia/article/detail/T0447361EN/new-bmw-panoramic-idrive-revolutionises-vehicle-operation-visionary-technology-package-for-the-neue-klasse-celebrates-world-premiere-at-ces-2025?language=en) | Keep four groups in fixed positions. Show all destinations at once, offer direct actions and give the owner a choice of what to see first. |
| [BMW iX3](https://www.press.bmwgroup.com/canada/article/detail/T0452404EN/the-start-of-a-new-era-the-all-new-bmw-ix3?language=en) | Keep navigation in reach while changing a widget. Put the live state beside the depiction of the car. |
| [BMW UK Maps](https://www.bmw.co.uk/en/digital-services/bmw-maps.html) | Bring charger stops, remaining charge and route context together. Distinguish a stored location from a live availability update. |
| [Tesla range and energy](https://www.tesla.com/ownersmanual/model3/en_gb/GUID-4AC32116-979A-4146-A935-F41F8551AFE6.html) | Show the effect of temperature and speed, the margin to reserve and the cost of a session. Identify where a prediction uses assumptions. |
| [Tesla navigation](https://www.tesla.com/ownersmanual/model3/en_gb/GUID-01F1A582-99D1-4933-B5FB-B2F0203FFE6F.html) | Make frequent destinations easy to revisit. Give a separate return estimate and a clear point to accept a route. |
| [Tesla media](https://www.tesla.com/ownersmanual/model3/en_gb/GUID-7A85FB6B-9DF6-4C55-A2F9-793207E48E9D.html) | Provide a source list and consistent transport keys. Make it clear who owns playback. |
| [BMW i3 120 Ah](https://www.press.bmwgroup.com/global/article/detail/T0284828EN/with-new-high-voltage-batteries-for-an-even-further-extended-range-and-retaining-characteristic-bmw-sporty-flair%3A-the-bmw-i3-120-ah-and-the-bmw-i3s-120-ah) | Use the i3's proportions, short overhangs, tall cabin, blue body and black glass. Show eight modules of twelve cells as an explanatory model. |

### Lessons from other systems

| System | Useful pattern | Adaptation and limits |
| --- | --- | --- |
| [Mazda Connect commander](https://www.mazdausa.com/static/manuals/mazdaconnect-6gb/contents/47020100.html) and [Favourites](https://owners-manual.mazda.com/gen/en/mzdconnect/gen_mzdconnect_en_v1/contents/32020500.html) | Surround the knob with predictable shortcuts. Save an item where the driver is looking at it. | MAP, NAV and MEDIA always have a destination. Offer saving from the map pin. Leave BMW's numbered favourites alone. |
| [Mercedes-Benz MBUX](https://group.mercedes-benz.com/technology/digitalisation/connectivity/mbux-hyperscreen.html) | Offer the relevant next step without entering a menu. | Keep a stable home surface. Show a charging or route action when supported by readings. No automatic page changes while someone is using the dial. |
| [Polestar Range Assistant](https://www.polestar.com/uk/manual/polestar-2/2025/article/665586bc802a2a79c0a801514da9e670/) | Show a range interval for different consumption levels. | Compare the car's observed efficiency under different conditions. Label sample sizes and hide a comparison until there is enough evidence. |
| [Rivian Energy](https://rivian.com/stories/software-update-2025-18) and [Trip Planning](https://rivian.com/stories/software-spotlight-trip-planning) | Separate charging and consumption. Consider the desired charge at the destination. | Link the graph, charge summary and reserve. Use measured pack energy only. HVAC and other loads cannot be split accurately by this feed. |
| [Porsche Charging Planner](https://newsroom.porsche.com/en/2024/products/porsche-charging-planner-christophorus-413-38093.html) | Evaluate stops and arrival reserve together. | Present the margin for the current leg and a symmetric return estimate when appropriate. A stop still needs a usable road route. |
| [Hyundai EV menu](https://ownersmanual.hyundai.com/ivi/ccNC/AVNT/EUR/English/EV.html) | Place consumption history and station search within reach from EV screens. | Keep energy and charging together. Distinguish dated observations, estimates and unknown station status. |
| [Kia destinations](https://ownersmanual.kia.com/ivi/STD_GEN5_WIDE/AVNT2/AUS/English/searchingfordestination.html) | Home, office and other favourite destinations from the navigation button. | Store named pins in the head unit's private data. A user can revisit them with no network and separately request guidance. |

## 2. One controller model

* Turn to move the highlight. On a dial-controlled view the caption names the active function, such as zoom, rotate or adjust. No action fires from a highlight alone.
* Jog up from any page to focus the top tabs. Turn and press to open. Turning past the left edge at Car opens All pages. Down returns focus unchanged. Delete text using the detent before A or 0.
* MENU opens All pages. Turn through items, Right changes group, and Down advances towards Minimise. Press opens the highlighted item. The dot marks the page you came from.
* Left and BACK always cancel or return a level. At the start page both show a MENU hint. MENU in All pages minimises. MAP returns to guidance. NAV opens destinations. MEDIA opens Music when enabled. COM opens Phone link, and OPTION opens contextual settings when Foundry forwards these keys.
* Keep input responsive throughout the glide. Changing direction must retarget immediately. Use a short, continuous transition with no blank frame, bounce or automatic spinning. Stop expensive animation when it is hidden or finished.

## 3. Pages and priorities

| Group | First row | Second row | Third row | Fourth row |
| --- | --- | --- | --- | --- |
| Car | Vehicle and home | Tyres | Cabin | Trip data |
| Navigation | Journey | Overview | Places | Chargers |
| Energy | Battery | Charging | Energy plan | Efficiency |
| More | Phone link | Music | Settings | Diagnostics |

1. **Vehicle and 3D inspection.** Preserve the illustrated front and side view and add a genuinely modelled i3. Orbit with the knob, reveal the underfloor battery and rear drive unit, then inspect each wheel with its own pressure and temperature. Use a fixed ground plane and round wheels. Pair a stable vehicle view with useful glance information or a configured startup screen. Keep the flat tyre diagram for simultaneous comparison.
2. **Power and charging.** Make net measured pack power visible in 3D. Energy travels towards the pack for positive current and away for negative current. Mark unknown or idle states, never infer torque, individual module health, charger power at the wall or a specific auxiliary load from one number. Keep the time graph, temperature range, cell spread and energy added. Let the owner enter a tariff and see a clearly labelled estimate.
3. **Journey.** Preserve arrow-first 3D guidance, lane recommendations and 2D overview. Provide local favourites, offline postcode search and stored routes. Show phone-dependent actions at the point of use. Check arriving charge, reserve and a return journey assumption. Keep traffic and availability time-limited. Never treat a straight line to an offline pin as a road route. The current native build offers experimental phone-first routing with a UK offline fallback. See [Maps.md](Maps.md) for limits.
4. **Comfort and learning.** Surface outside and cabin temperatures, seat heat and the reported set point. Summarise consumption and regeneration. Keep observed efficiency grouped by speed and outside temperature, showing the sample basis. Use missing values for stale sensors. Preserve monitoring separately from visible navigation where the installed Foundry version supports it.
5. **Audio.** Keep the two choices the owner uses, BMW radio and YouTube Music. Leave audio routing to the car, including radio presets, Bluetooth and master volume. Show active phone controls, offer optional track details with explicit permission, and distinguish a key acknowledgement from actual playback. Wayline never claims to retune BMW or read its station.
6. **Connections and help.** The on-screen guide and the parked checklist must explain the same steps. Show which part is ready, how to start a session, and how to return to the interrupted task.

## 4. Where each function runs

| Part | Owns | Without it |
| --- | --- | --- |
| Native Wayline on NBT Evo | Screen, rotary events, vehicle readings, local maps, saved trips, estimates, media controls and the 3D view | Use BMW iDrive or phone apps separately. |
| Foundry and NBT Manager | Hosting, permissions, signed app installation and file transfer | Do not try to install a phone APK in the car. |
| Optional Wayline Auto on Android | Network search, route creation, forwarding updates and permitted media commands over the paired session | Car readings, local files and installed map data remain available. |
| Optional Android Auto host | Projects an eligible Android app using its own controls and host rules | Native Wayline can run without projection. No assumption of a Google Maps overlay or simultaneous ownership of the display. |

The permitted [Foundry bridge](https://github.com/NBTFoundry/manager/blob/main/docs/app-bridge.md), [controller](https://github.com/NBTFoundry/manager/blob/main/docs/controller-input.md) and [mixer](https://github.com/NBTFoundry/manager/blob/main/docs/audio-mixer.md) define the boundary. Keep the current read-only vehicle profile. BMW remains responsible for the instrument cluster, safety warnings, reversing camera, driver assistance, climate actuation, charging limits, locks, phone calls, native tuner, Bluetooth input selection and master volume. Expose a label or a return path where appropriate. Never simulate a successful command. No changes to firmware, motion lockouts or the user's phone are part of the build.

## 5. Delivery and acceptance

| Stage | Evidence required |
| --- | --- |
| Baseline and controls | Reproduce the old dial traps. Walk every destination from every other destination. Check BACK, repeated shortcuts, interrupted editing and phone help over a zoomed pin. |
| Audio | Verify radio selection sends no command. Check phone commands, stale metadata and disabled permissions against a paired test endpoint. |
| Graphics | Inspect body, cutaway and wheel views at multiple angles on both layouts. Verify wheels touch the ground, pressure labels match physical corners and missing signals stop motion. Time rendering and check bounded memory. |
| Trip and energy | Test offline search, saved favourites, GPS loss, an expired update, route hand-off, tariff persistence, start-up choice and unavailable pack readings. |
| Release | Rebuild desktop and ARM modules. Run lifecycle, link, map, manager compatibility and signature checks. Keep the previous release available. Record evidence, disclose remaining hardware checks and supply the parked test order. |

In the parked car, first confirm BACK and MENU recovery, then compare fresh readings with the car, test restored settings, verify the optional phone session and check BMW source selection at a low volume. Check real controller forwarding, frame pacing, wake-up, mixer routing and split-screen behaviour on the installed firmware before relying on the build. A desktop pass cannot validate these hardware behaviours.
