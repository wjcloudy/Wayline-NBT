# Wayline offline maps · December 2026 · r2

Use **Wayline NBT 0.5.13 or later** with **Wayline Auto 0.86 or later** for this edition. Update Wayline on the car first. [Earlier map files](https://github.com/wjcloudy/Wayline-NBT/releases/tag/maps-20261231) remain available for older builds. BMW navigation stays unchanged. Each row is a separate region. Only one region is active at a time. Use phone guidance for a border crossing. Map data ends at the extract boundary and there is no offline stitching between packs.

| Region | Coverage from Geofabrik | Source date | Road side | ZIP | Routing file |
|---|---|---|---|---:|---:|
| UK | [United Kingdom](https://download.geofabrik.de/europe/united-kingdom.html) | 27 Dec 2026 | Left | 368 MB | 905 MB |
| IE | [Ireland and Northern Ireland](https://download.geofabrik.de/europe/ireland-and-northern-ireland.html) | 30 Dec 2026 | Left | 68 MB | 160 MB |
| LU | [Luxembourg](https://download.geofabrik.de/europe/luxembourg.html) | 30 Dec 2026 | Right | 10 MB | 8 MB |
| BE | [Belgium](https://download.geofabrik.de/europe/belgium.html) | 30 Dec 2026 | Right | 74 MB | 138 MB |
| FN | [Nord-Pas-de-Calais, France](https://download.geofabrik.de/europe/france/nord-pas-de-calais.html) | 30 Dec 2026 | Right | 23 MB | 65 MB |

Each ZIP now includes elevation for local efficiency learning and offline range forecasts. The **UK ZIP and roads together require about 1.29 GiB on iDrive**. The map screen checks free space and the selected storage cap. The road files are identical to r1 for these same dates. You can keep those roads when adding the matching r2 ZIP.

### Install while parked

1. In Wayline Auto choose **Offline maps → Choose map files**. Select the ZIP and optional matching WLG from Files or Drive. Use **Install on this phone** for the phone and Android Auto. For the car, pair Wayline separately from the NBT Manager app, check space, then choose **Send to iDrive**. Keep the page open and the car awake. To download with the app, choose **Download a map instead**. Wayline Auto can fetch public map files without a GitHub account.
2. For manual installation, pick the matching **ZIP** for roads, places, elevation and charging sites and **WLG** for optional offline routing. A UK pack also contains GB postcodes. Keep the archive intact. When importing the standalone WLG through Manager's Files page, first rename the downloaded WLG to `uk.wlg` even for other countries. Wayline Auto does this automatically. The filenames inside the ZIP are fixed Manager slots.
3. Check **OPTION → Map files** on iDrive. Confirm the region, map date, elevation and offline road date. If interrupted, retry the same region before using guidance. Older UK files remain supported. Phone routes use the provider’s driving side per manoeuvre. Local directions follow the road file.

Check access, road signs and charging status independently. Offline data does not supply traffic or guarantee live charger availability.

### How elevation works

Wayline samples a roughly 90 m surface grid. With training enabled a fresh BMW location lets the head unit separate hill energy from the car’s normal use at that speed and temperature. It can do this in the background when Manager grants **Service**, **Files**, **Car data** and **Diagnostics**. The saved efficiency profile contains aggregate values. The layer does not add a journey log.

On the free map and in Training, **Estimated slope** uses the terrain in your direction of travel. It disappears at a stop or without enough data. For an offline route, Wayline checks the terrain along the planned road. It estimates climb energy and limits downhill recovery. Surface heights include trees and buildings. Bridges, tunnels and steep cuttings can give misleading heights. A modelled range is an estimate. Keep a reserve and check the car’s own displays.

### Terms for the data

Map, places, routing network and charger databases © [OpenStreetMap contributors](https://www.openstreetmap.org/copyright), extracted via Geofabrik and transformed by Wayline. The downloadable machine-readable databases are available under the [Open Database Licence 1.0](https://opendatacommons.org/licenses/odbl/1-0/). [Processing code](https://github.com/wjcloudy/Wayline-NBT/tree/main/tools/maps) and [build instructions](https://github.com/wjcloudy/Wayline-NBT/blob/main/docs/Maps.md) describe the modifications. Preserve these notices if you redistribute the files.

The UK ZIP includes a separate, approximate GB postcode index from [OS Code-Point Open](https://www.ordnancesurvey.co.uk/products/code-point-open), 19 October 2026, converted to geographic coordinates under the [Open Government Licence v3.0](https://www.nationalarchives.gov.uk/doc/open-government-licence/version/3/).

Contains Ordnance Survey data © Crown copyright and database right 2026.

Contains Royal Mail data © Royal Mail copyright and database right 2026.

Contains National Statistics data © Crown copyright and database right 2026.

### Offline elevation

This independent elevation layer is derived from the Copernicus GLO-90 digital surface model distributed on AWS.
https://registry.opendata.aws/copernicus-dem/

produced using Copernicus WorldDEM™-90 © DLR e.V. 2010-2014 and © Airbus Defence and Space GmbH 2014-2018 provided under COPERNICUS by the European Union and ESA; all rights reserved.

The organisations in charge of the Copernicus programme by law or by delegation do not incur any liability for any use of the Copernicus WorldDEM™-90.

Redistribution is subject to the GLO-90 licence, including Article 6. Pass these notices and obligations on with every copy. No endorsement is implied.
https://dataspace.copernicus.eu/sites/default/files/media/files/2025-06/copernicus_contributing_mission_data_access_v2_cop_dem_licenses.pdf#page=19
