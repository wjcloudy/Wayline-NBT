# UK maps and phone updates

Wayline draws its own vector map and can compute an experimental route on the car. It does not read BMW's map database or mirror BMW turn instructions. BMW GPS, a destination pin, a road network and a live update feed have separate roles. No BMW map subscription is used by the route engine.

## Android Auto map storage

Wayline Auto opens the same vector, charging and postcode formats on the phone. The bundled starter data covers UK overview scales plus M40 detail. For full detail choose **BMW iDrive → Update Android Auto offline files**, select the intact ZIP and keep the phone app open until verification completes. The importer checks the index, file sizes and integrity, stages the new files and compares each digest before changing the local selection. Allow space for both the old and new copies. The existing car data is unaffected. **Send UK files to iDrive** separately targets the car. Android Auto still needs a phone network for a new route. The separate uk.wlg network is for native iDrive only.

## Install or refresh the UK data

The private data kit is **Wayline-UK-20261227.zip**. It occupies 333,614,674 bytes in transit and 409,082,427 bytes installed. The ZIP contains three files at its root.

| File | Bytes | Contents |
| --- | ---: | --- |
| uk.wlv | 380,736,624 | 37,030 vector tiles containing selected roads, place names, water and land features |
| uk.wlc | 205,899 | 8,013 charging locations from the same UK OpenStreetMap extract |
| gb.wlx | 28,139,904 | 1,748,497 postcode locations from Code-Point Open for England, Scotland and Wales |

UK map coverage includes Northern Ireland. The local **postcode** index is GB only. Use phone search for BT postcodes, addresses and coverage gaps. A pin is an approximate location and may have the wrong entrance. The charger file is a selection of tagged sites and may contain duplicates or omissions. Check access, vehicle compatibility, power, price and operating status with the operator. An offline entry never implies that a bay is available.

For offline directions import **[uk.wlg](https://github.com/wjcloudy/Wayline-NBT/releases/download/v0.5.7/uk.wlg)** as a separate file. The road network is 905,141,716 bytes. The combined installed data is 1,314,224,143 bytes, about 1.22 GiB, plus any saved trips. Existing users can keep the UK ZIP contents. Choose **auto** for phone routing with offline fallback, **phone** to disallow local calculation or **offline** to calculate locally. This setting selects a router. A manual phone search, sharing and imported routes have separate controls.

Choose one of these update paths while parked.

1. **Wayline Android**. Open BMW iDrive, pair with the car and choose **Send UK files to iDrive**. Select the original ZIP, then select uk.wlg in a second transfer. Keep both names unchanged. Keep the phone page open and the connection stable. Android checks the files, signs requests and streams the data in bounded memory. Each file is replaced individually. A partial transfer may leave different versions, so repeat the full pack if interrupted.
2. **USB**. Put the unmodified ZIP and uk.wlg in the root of a supported stick. In NBT Manager open the installed Wayline application's settings, choose **Files → Import from a USB stick** and select each item. This is a useful first-load option.
3. **NBT Manager phone app**. Select Wayline's **Files** and add the data ZIP and uk.wlg separately. Wait for the Manager to finish unpacking. The Manager handles disk writes.

Wayline checks for new map files about every 15 seconds. **OPTION → Map files** forces a reload. Look for 27/12/2026, 8,013 charger locations and 1,748,497 GB postcodes and the separate Offline roads date. The Manager route source appears below the file list. If a file is rejected, keep the prior version where available and replace the failing file with a verified copy. Reopen Wayline after a failed or same-size replacement if necessary.

The [Files bridge](https://github.com/NBTFoundry/manager/blob/main/docs/files-bridge.md) provides a read-only application view of `/mnt/share/nbt-manager/files/wayline` where granted. Wayline requests at most 1,536 MiB per file and 2,304 MiB altogether. The phone transfer limit is 1 GiB. The current network fits. Manager reserves at least 256 MiB free. Make room for staging the ZIP and/or the new file as well as existing data. Keep names unchanged and use the Manager's Files page to remove old personal files. No BMW map update or firmware change is involved.

## Native UK route calculation

Use **NAV → Nearby chargers** to start immediate guidance, or **NAV** to preview a BMW destination, search result or GB postcode. The start needs fresh BMW GPS. The active navigation service on Android can resolve an address or calculate with public OSRM. It is available from **BMW iDrive → Start iDrive navigation** in 0.82. An open review screen alone cannot promise direct routing. In auto mode, a phone failure or timeout can switch to the installed road network. BACK cancels a request. A late reply cannot start guidance after cancellation. A route will not automatically change just because the phone reconnects.

The native engine reads the relevant 8 KiB pages with CRC checks and a bounded cache. The graph indexes directed road spans with precomputed shortcuts. A foreground worker searches near the supplied points, unpacks the route and builds UK turn and roundabout prompts. A GPS fix more than 65 m from a suitable road or a destination more than 120 m away can be rejected. Nearby parallel carriageways, multiple entrances and private approaches are particularly uncertain. Verify the final pin. Press the offered recalculation after leaving a dial route. Use **NAV → End guidance** to return to the free 3D map.

This is an experimental passenger-car profile. It uses a snapshot of mapped access, one-way roads, selected turn restrictions and static travel costs. Some restricted movements and conditional or via-way cases are conservatively omitted. Map gaps, incorrect turns, omitted access restrictions and false road matches remain possible. There is no ferry routing, live closure check, offline traffic, inferred legal speed limit, lane recommendation or automatic charge-stop planning on these local routes. Check the range and use official navigation. An accepted dial route can be restored on returning to the same service. Ending guidance retains the underlying saved routes. Imported phone trips can still carry their own turns, lanes, energy and stop data.

## Updates during a phone trip

| Object | Behaviour |
| --- | --- |
| route0.wlr to route2.wlr | Three rotating route slots. Each carries the estimated travel time, shape, turns, lane data where available, vehicle profile and targets |
| updates.wlf | Latest route-specific energy sections, planned stops, incident information and charger reports. An unmatched update is ignored |
| places.wlp | Up to five Android search results. Search responses must match a current request and can remain on disk until replaced or removed |
| preview.wlr | A phone reply to one on-screen request. Ordinary places require acceptance. A selected charger or confirmed recalculation can start directly. The three stored files remain intact |
| preview.wlf | Optional incidents for the active phone preview. The route ID and freshness must match |
| Companion | Short progress and battery events plus opted-in place and media requests. No vehicle write commands |

The car looks for route changes roughly every three seconds. With automatic transfer enabled the Android guidance loop considers progress at most once per 2.5 seconds. Report changes are batched and periodic refreshes can run about every three minutes. These are scheduling limits, not guarantees of provider freshness. The phone's live traffic feature requires configuration and suitable coverage. The Android map tile cache and the NBT map files are independent.

Choose **With traffic** in the navigation link for an incident check about every four minutes on a matching accepted phone route. Progress in 100 m steps is sent on the local link. The phone uses the recent route geometry and saved TomTom key, subject to the provider allowance, for up to 45 miles ahead. This can add delay to the ETA. The route still comes from OSRM and does not automatically divert. Offline guidance does not request incident updates. End the link with Stop.

Wayline drops expired inputs. A usable matched route position needs a recent fix. A stationary GPS point can be held while an independent fresh zero-speed signal and valid car feed continue. Traffic requires current observations and a current envelope, both within 330 seconds. Charger counts expire after 15 minutes. Energy sections with weather expire after two hours, others after twelve. The WLE1 sections carry final phone energy estimates. These already include any learned temperature effect, even when weather is absent. The head unit uses local same-speed history only when usable sections are missing or expired. A saved stop remains on the map when the plan is 15 minutes old, with no extra energy or dwell counted. The dial preview uses the Android vehicle profile and displays its usable capacity and efficiency. Overlapping traffic sections are combined without summing the same delay twice.

These files store data locally. Destinations, GPS route geometry, previous searches and proposed routes can identify sensitive places. **Forget this car** on Android does not delete them from the head unit. App-private resume data can also contain the most recent accepted offline route. Stop guidance when finished. A request to the paired phone can be visible to other paired Manager phones.

## Integrity

Use SHA-256 for the exact private kit. File checks and page CRCs detect accidental damage. Use a pack obtained from a trusted builder.

```text
a1d73a8da1ea0186ea357f33c97a8be89c813b64030d3bd002bbeccd54cd6011  Wayline-UK-20261227.zip
d40c1f990adf2dc089503255217667101b4ddb0ebd16b610e8a87220bdca78a9  uk.wlv
ac32c58356dbf187355442041c2c68dfbfe3d9db55869d0d4d6589efb282fba7  uk.wlc
049b62e7e163ec6239c521cab0adaf44a314c6a2c29333cc5632ea286001caa9  gb.wlx
dec49e610219c9d86adc53b4d74702aa079ecf3057e51a03bf67895e4fa21dea  uk.wlg
```

## Build a fresh pack

Use a Linux workstation with a C++17 compiler, libosmium headers, protozero, zlib development headers, Python 3 and pyproj. Run the SDK setup described in Testing.md. Use an ID-sorted [Geofabrik United Kingdom PBF](https://download.geofabrik.de/europe/united-kingdom.html) and an [OS Code-Point Open GB CSV ZIP](https://www.ordnancesurvey.co.uk/products/code-point-open). Check source integrity with the publisher, verify the licence year, and replace the sample date with the date of the PBF. The example assumes the input files are in the working directory.

```sh
bash tools/maps/build.sh united-kingdom-latest.osm.pbf 20261227 build/pack
python3 tools/maps/postcodes.py codepo_gb.zip build/pack/gb.wlx
make test-pack
python3 tools/maps/bundle.py build/pack Wayline-UK-20261227.zip
```

The compiler reads the PBF directly. It does not scrape a tile server. A replacement UK release is a full pack or a replacement file, not a streaming tile subscription. The app retains a small local working set. The postcode directory is 163,932 bytes, with pages of up to 128 locations read and checked on demand. The conversion transforms OS National Grid coordinates to longitude and latitude and omits records with no usable coordinates. This edition omitted 888 records.

### Build the separate road network

Use ID-sorted OSM PBF data from [Geofabrik UK](https://download.geofabrik.de/europe/united-kingdom.html), libosmium headers with protozero, expat, zlib, OpenMP and a C++17 compiler. Build [RoutingKit](https://github.com/RoutingKit/RoutingKit) on the workstation. It is not required at runtime. The UK build used about 4 GiB peak resident memory. Allow additional memory and disk for the extract and intermediate output.

```sh
git clone https://github.com/RoutingKit/RoutingKit.git build/RoutingKit
git -C build/RoutingKit checkout a413c4647b4c0663d95e1f08ecedc011689ea6c0
make -C build/RoutingKit -j4 lib/libroutingkit.a
export ROUTINGKIT="$PWD/build/RoutingKit"
bash tools/maps/build-routes.sh united-kingdom-261227.osm.pbf 20261227 build/pack/uk.wlg
make test-roads
```

Match the date to the input extract. The December network contains 6,830,049 road spans and 12,949,413 directed states. Rebuild the small controller fixture with `bash tools/maps/build-routes.sh tests/roads.osm 20261227 build/roads/uk.wlg` and compare it with `tests/road-fixture/uk.wlg`. It is a synthetic network, unsuitable for the car.

The desktop replay includes 198 corridor tiles, the UK charging file and 50,611 selected postcodes for OX, SW1, W1 and HP1. The replay has example energy, traffic and charger information. Do not install that sample as the national pack.

## Data credits

**UK roads, routing network, places, charge locations and route example.** © [OpenStreetMap contributors](https://www.openstreetmap.org/copyright). OpenStreetMap data and the derived road and charger databases are available under the [Open Database Licence 1.0](https://opendatacommons.org/licenses/odbl/1-0/). The 27 December 2026 input came from Geofabrik. The reference route was calculated with [OSRM](https://project-osrm.org/). The source kit contains the processing code. Respect ODbL obligations if distributing derived databases or public works.

**GB postcodes.** [OS Code-Point Open](https://www.ordnancesurvey.co.uk/products/code-point-open), source metadata dated 19 October 2026, used under the [Open Government Licence v3.0](https://www.nationalarchives.gov.uk/doc/open-government-licence/version/3/).

Contains Ordnance Survey data © Crown copyright and database right 2026.

Contains Royal Mail data © Royal Mail copyright and database right 2026.

Contains National Statistics data © Crown copyright and database right 2026.
