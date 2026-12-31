# Regional maps and phone updates

Wayline draws a separate map. It can combine BMW GPS and a destination pin with its own directions. Installing these packs leaves the BMW maps and firmware alone. An offline map is optional for vehicle readings.

## Pick one region

[Download dated packs and checksums](https://github.com/wjcloudy/Wayline-NBT/releases/tag/maps-20261231-r2). Each r2 ZIP contains the display map, regional chargers and terrain. Update the NBT app to 0.5.13 and Wayline Auto to 0.86 before transferring it. The separate WLG file adds offline directions on the car. Installed sizes below are rounded up to the next MiB. They exclude existing files, the app itself and temporary update space.

| Area | Snapshot | Traffic side | Sites | Map only | Map with routing |
|---|---|---|---:|---:|---:|
| UK | 27 Dec 2026 | Left | 8,013 | 452 MiB | 1,316 MiB |
| Ireland including Northern Ireland | 30 Dec 2026 | Left | 1,326 | 85 MiB | 237 MiB |
| Luxembourg | 30 Dec 2026 | Right | 539 | 14 MiB | 22 MiB |
| Belgium | 30 Dec 2026 | Right | 5,393 | 94 MiB | 225 MiB |
| Nord-Pas-de-Calais, France | 30 Dec 2026 | Right | 1,529 | 32 MiB | 94 MiB |

Use one active area per device. Maps stop at the extract boundary. Use phone routing across borders. **FN covers only the northern French extract.** Local turn instructions use the installed region's circulation. UK and Irish roundabouts run clockwise. Luxembourg, Belgium and France use counterclockwise circulation. Phone routes can carry the [provider's driving side](https://project-osrm.org/docs/v5.15.2/api/?language=Python) per step. The regional default covers missing data. The display still uses the UK units and the right-hand-drive vehicle artwork.

## Update from Android

Wayline Auto 0.86 includes a UK overview, M40 demonstration detail, a local charging file and GB postcode centres. These are starter data for the phone. The car and phone include separate [UK, US and French fast charger lists](../android-auto/NETWORKS.md). They work without a regional road download. A charger listing in the US or France does not imply that Wayline has a complete road map for that country.

### From Google Drive or Files

1. On the phone, open **Offline maps → Choose map files**. Pick the original ZIP for one area. For offline directions on the car, select the matching WLG too. Leave the ZIP closed. You can select both at once or use **Choose different map files** to add the second file. The phone verifies the region, revision, file length and SHA-256 against its signed list. You can prepare this at home without a GitHub token.
2. Check **Ready to install**. Choose **Install on this phone** for the phone and Android Auto. The car has its own copy. Only the head unit uses the WLG.
3. To update the car, park with stable power. Pair Wayline separately even if the NBT Manager app is paired. Join the car Wi-Fi. Check **iDrive storage → Check iDrive storage**. If you selected a WLG, check **Include offline routing for iDrive**. Tap **Send to iDrive**. Verify the area and size before confirming.
4. Stay on the transfer page and keep iDrive awake. A large upload may temporarily delay vehicle readings. Allow about 15 seconds after completion. In Wayline on iDrive open **Settings → Map files**. Check the area, date, **Elevation / Offline map** and, if included, the road date. If interrupted, send the same area again before using guidance.

### Download from the release catalogue

Open **Offline maps → Download a map instead**. Public updates need no sign-in. The phone checks the catalogue signature and the download checksum. If you used a private beta, **Remove old GitHub token** clears the saved copy on this phone. Revoke it on GitHub separately.

Choose the area and **Check for newer maps**. A date such as **27 Dec 2026 · r2** identifies the data snapshot and packaging revision. Use **Save offline routing for iDrive** to download directions data. **Update this phone** works at home. Send the saved files to iDrive when parked. **Update phone and iDrive** needs internet and the paired car network at the same time.

The APK downloads prepared data. It cannot compile a national OSM extract. **Saved files and USB** lets you **Save phone map as ZIP** from an installed pack, **Save routing file for USB** from a saved road file or **Clear saved downloads** while keeping installed maps. Android Auto needs an online router to calculate a new trip.

## Protect the head unit’s storage

The [Manager Files bridge](https://github.com/NBTFoundry/manager/blob/main/docs/files-bridge.md) grants a read-only view of Wayline files to the native app. The package asks for at most **1,024 MiB per file and 1,536 MiB total**. That is an upper bound on the app's Files area, not a statement of available BMW disk space. Signed application resources, learned settings and BMW’s own data are outside this quota.

The phone reads Manager's reported quota, per-file limit, used bytes and available room. Manager's free-space reserve is already accounted for. The app checks replacement sizes and temporary storage before sending. Set the phone cap to **256, 512, 1,024 or 1,536 MiB**. It applies to transfers from this phone and includes existing Wayline files. A lower limit cannot delete data. The UK map alone fits a 512 MiB cap when enough room remains. The full UK road network requires the largest cap. Allow additional room for staging and saved routes.

- A completed file can survive a later failed transfer. Update the same region again to finish. The entire set of files is not an atomic transaction. A mismatched area or road date disables that local routing network.
- Deselecting offline routing leaves existing roads on the car. To reclaim space, check storage, then explicitly select **Remove offline routing from iDrive** and confirm the reported size. This keeps the map and chargers. Old GB postcodes are ignored outside the UK. Use Manager Files to remove unused personal data.
- For low storage keep just the display map, then use **phone** routing. With an older UK pack already installed, keep it. No map reimport is needed to update the application.

## Manual install with a ZIP and optional road file

1. Keep the downloaded region ZIP intact. Use the same region, date and revision for the WLG. For Manager import rename that standalone file to **`uk.wlg`** even outside the UK. The names inside each ZIP are fixed Manager slots. File headers identify the area and date.
2. In **Offline maps**, use **Choose map files** for signed packs. For a custom file from a trusted source, open **Saved files and USB**. **Import a single file on this phone** and **Send a single file to iDrive** check file structure but skip matching against the signed list. For USB, put the ZIP and optional `uk.wlg` on a supported stick. Open **Wayline → Files** in Manager and import them separately. The Manager phone app's Files page is another option.
3. Check **Map files**. If a file is rejected, replace it with a verified copy. Reopen Wayline if needed. The **auto** route source prefers a responding phone and falls back to matching offline roads. **phone** and **offline** force the respective choice. A manual phone search and stored trips have separate controls.

### UK contents

The versioned UK r2 ZIP is 368,059,215 bytes. It expands to 473,765,055 bytes. The previous UK ZIP still works without terrain. If the 27 December 2026 road network is already on the car, send just the new ZIP. The r2 road file is byte-for-byte identical to r1.

| File | Bytes | Contents |
| --- | ---: | --- |
| uk.wlv | 380,736,624 | 37,030 vector tiles containing selected roads, place names, water and land features |
| uk.wlc | 205,899 | 8,013 charging locations from the same UK OpenStreetMap extract |
| uk.wlh | 64,682,628 | Copernicus GLO-90 heights for local learning, incline and route estimates |
| gb.wlx | 28,139,904 | 1,748,497 postcode locations from Code-Point Open for England, Scotland and Wales |

UK map coverage includes Northern Ireland. The local **postcode** index is GB only. Use phone search for BT postcodes, addresses and coverage gaps. A pin is an approximate location and may have the wrong entrance. The charger file is a selection of tagged sites and may contain duplicates or omissions. Check access, vehicle compatibility, power, price and operating status with the operator. An offline entry never implies that a bay is available.


The optional road network is 905,141,716 bytes. The combined UK data is **1,378,906,771 bytes** (1.29 GiB) before other files and staging overhead.

## Check elevation

With a current BMW fix, the car samples the height map locally. No WLG is needed for training or the signed slope in free drive. Look for **Estimated slope** at the top left of the map, or below the live marker in **Efficiency → Training**. Wayline hides the angle when stopped or when the data cannot support it. With an offline route it uses heights along the planned road for the energy estimate. Bridges, trees, tunnels, retaining walls and nearby hills can distort the surface. See [Efficiency and terrain](Efficiency.md).

## Native route calculation

Use **NAV → Nearby chargers** to start immediate guidance, or **NAV** to preview a BMW destination, search result or GB postcode. The start needs fresh BMW GPS. The active navigation service on Android can resolve an address or calculate with public OSRM. It is available from **Car link → Navigate from iDrive → Start iDrive navigation** in 0.86. An open review screen alone cannot promise direct routing. In auto mode, a phone failure or timeout can switch to the installed road network. BACK cancels a request. A late reply cannot start guidance after cancellation. A route will not automatically change just because the phone reconnects.

The native engine reads the relevant 8 KiB pages with CRC checks and a bounded cache. The graph indexes directed road spans with precomputed shortcuts. A foreground worker searches near the supplied points, unpacks the route and builds local turn and roundabout prompts. A GPS fix more than 65 m from a suitable road or a destination more than 120 m away can be rejected. Nearby parallel carriageways, multiple entrances and private approaches are particularly uncertain. Verify the final pin. Press the offered recalculation after leaving a dial route. Use **NAV → End guidance** to return to the free 3D map.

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

Use the SHA-256 file on the [map release](https://github.com/wjcloudy/Wayline-NBT/releases/tag/maps-20261231-r2) for the new versioned files. The r2 UK ZIP and its installed files have these digests. Page CRCs detect accidental damage.

```text
89639c41120d62e0e0d8032ea7447d2df67fd09f45881ea8c6832623762a1de1  Wayline-UK-20261227-r2.zip
6ae0d0668003169ecccfeed46a7b28037842de059b7d0c611f65b60ede01de0a  uk.wlh
d40c1f990adf2dc089503255217667101b4ddb0ebd16b610e8a87220bdca78a9  uk.wlv
ac32c58356dbf187355442041c2c68dfbfe3d9db55869d0d4d6589efb282fba7  uk.wlc
049b62e7e163ec6239c521cab0adaf44a314c6a2c29333cc5632ea286001caa9  gb.wlx
dec49e610219c9d86adc53b4d74702aa079ecf3057e51a03bf67895e4fa21dea  uk.wlg
```


## Build a fresh pack

Use a Linux workstation with a C++17 compiler, libosmium headers, protozero, zlib development headers, Python 3, NumPy, Pillow and pyproj. Run the SDK setup described in Testing.md. Use an ID-sorted [Geofabrik United Kingdom PBF](https://download.geofabrik.de/europe/united-kingdom.html) and an [OS Code-Point Open GB CSV ZIP](https://www.ordnancesurvey.co.uk/products/code-point-open). Check source integrity with the publisher, verify the licence year, and replace the sample date with the date of the PBF. The example assumes the input files are in the working directory.

```sh
bash tools/maps/build.sh united-kingdom-261227.osm.pbf auto build/pack UK
python3 tools/maps/postcodes.py codepo_gb.zip build/pack/gb.wlx
make test-pack
python3 -B tools/maps/height.py build/pack
python3 tools/maps/bundle.py build/pack Wayline-UK-20261227-r2.zip --revision 2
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


### Other regions and update publishing

The two compilers accept a stable two-letter profile code. Only the entries in the signed catalogue have downloadable files. Check the PBF timestamp and choose the same day in both databases. A reproducible example for the Luxembourg snapshot follows. Use a new folder for every region. Never include a GB postcode file in a non-UK ZIP.

```sh
bash tools/maps/build.sh luxembourg-261230.osm.pbf auto build/regional/LU LU
bash tools/maps/build-routes.sh luxembourg-261230.osm.pbf 20261230 build/regional/LU/uk.wlg LU
make test-luxembourg
python3 -B tools/maps/height.py build/regional/LU
python3 tools/maps/bundle.py build/regional/LU Wayline-LU-20261230-r2.zip --revision 2
cp build/regional/LU/uk.wlg Wayline-LU-20261230-r2.wlg
```

Prepare pairs named `Wayline-CC-YYYYMMDD-rN.zip` and `Wayline-CC-YYYYMMDD-rN.wlg` in a release folder. Check the tiles, charger count, traffic side, graph bounds and route restoration. The workstation needs more memory than a portable phone for the UK contraction step. No second repository or GitHub Action is required.

The [terrain compiler](../tools/maps/height.py) reads public [Copernicus GLO-90 tiles](https://registry.opendata.aws/copernicus-dem/) and builds a separate block index and signed-metre samples. Keep downloaded GeoTIFFs out of Git. Use `--cache /path/to/cache` and add `--offline` to reuse a complete download. The tool embeds [attribution and liability notices](../assets/Height-NOTICE.txt) inside the height file so it can travel independently of the ZIP.

For an authorised release, upload the data to a new release in the same repository. Preserve stable asset IDs. `python3 tools/maps/catalogue.py FOLDER TAG SERIAL --key /secure/path/to/map-signing.pem` checks the asset lengths and hashes, retains other areas and signs the next catalogue. Use the v2 catalogue for packs with heights. Keep the existing v1 catalogue available to older phone versions. Increase SERIAL on every catalogue change and the edition or revision on every asset change. Use `--refresh-apk` to update the catalogue bundled with a new APK. Keep the private key outside the repository. A new build can be necessary for new profiles or signing keys. Publish the files before advertising the new catalogue on main.

For a new profile, update `src/regions.hpp` and `MapRegion.java` together. Preserve existing offsets and driving sides. Run `python3 tests/regions.py` and cross-check the first route and an exit on both displays before listing it. Split larger extracts into supported areas if they exceed file or transfer limits.

## Data credits

**Regional roads, routing networks, places, charging sites and route examples.** © [OpenStreetMap contributors](https://www.openstreetmap.org/copyright). OpenStreetMap data and the derived road and charger databases are available under the [Open Database Licence 1.0](https://opendatacommons.org/licenses/odbl/1-0/). The 27 December 2026 input came from Geofabrik. The reference route was calculated with [OSRM](https://project-osrm.org/). The source kit contains the processing code. Respect ODbL obligations if distributing derived databases or public works.

**Elevation** uses Copernicus WorldDEM™-90. Retain the [credit and liability notices](../assets/Height-NOTICE.txt) and pass on the [GLO-90 licence obligations](https://dataspace.copernicus.eu/sites/default/files/media/files/2025-06/copernicus_contributing_mission_data_access_v2_cop_dem_licenses.pdf#page=20) with every copy. The height layer is separate from the OSM and postcode databases.

**GB postcodes.** [OS Code-Point Open](https://www.ordnancesurvey.co.uk/products/code-point-open), source metadata dated 19 October 2026, used under the [Open Government Licence v3.0](https://www.nationalarchives.gov.uk/doc/open-government-licence/version/3/).

Contains Ordnance Survey data © Crown copyright and database right 2026.

Contains Royal Mail data © Royal Mail copyright and database right 2026.

Contains National Statistics data © Crown copyright and database right 2026.
