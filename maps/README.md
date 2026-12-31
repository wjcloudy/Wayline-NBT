# Wayline offline maps · December 2026

These are Wayline data files for **Wayline NBT 0.5.11 or later** and **Wayline Auto 0.84 or later**. They do not update BMW navigation. Each row is a separate region. Only one region is active at a time. Use phone guidance for a border crossing. Map data ends at the extract boundary and there is no offline stitching between packs.

| Region | Coverage from Geofabrik | Source date | Road side | ZIP | Routing file |
|---|---|---|---|---:|---:|
| UK | [United Kingdom](https://download.geofabrik.de/europe/united-kingdom.html) | 27 Dec 2026 | Left | 333 MB | 905 MB |
| IE | [Ireland and Northern Ireland](https://download.geofabrik.de/europe/ireland-and-northern-ireland.html) | 30 Dec 2026 | Left | 55 MB | 160 MB |
| LU | [Luxembourg](https://download.geofabrik.de/europe/luxembourg.html) | 30 Dec 2026 | Right | 7 MB | 8 MB |
| BE | [Belgium](https://download.geofabrik.de/europe/belgium.html) | 30 Dec 2026 | Right | 65 MB | 138 MB |
| FN | [Nord-Pas-de-Calais, France](https://download.geofabrik.de/europe/france/nord-pas-de-calais.html) | 30 Dec 2026 | Right | 17 MB | 65 MB |

### Install while parked

1. In Wayline Auto choose **Offline maps → Choose map files**. Select the ZIP and optional matching WLG from Files or Drive. Use **Install on this phone** for the phone and Android Auto. For the car, pair Wayline separately from the NBT Manager app, check space, then choose **Send to iDrive**. Keep the page open and the car awake. To download with the app, choose **Download a map instead**. Wayline Auto 0.85 can fetch public map files without a GitHub account.
2. For manual installation, pick the matching **ZIP** for roads, places and charging sites and **WLG** for optional offline routing. A UK pack also contains GB postcodes. Keep the archive intact. When importing the standalone WLG through Manager's Files page, first rename the downloaded WLG to `uk.wlg` even for other countries. Wayline Auto does this automatically. The filenames inside the ZIP are fixed Manager slots.
3. Check **OPTION → Map files** on iDrive. Confirm the region, map date and offline road date. If interrupted, retry the same region before using guidance. Older UK files remain supported. Phone routes use the provider’s driving side per manoeuvre. Local directions follow the road file.

Check access, road signs and charging status independently. Offline data does not supply traffic or guarantee live charger availability.

### Terms for the data

Map, places, routing network and charger databases © [OpenStreetMap contributors](https://www.openstreetmap.org/copyright), extracted via Geofabrik and transformed by Wayline. The downloadable machine-readable databases are available under the [Open Database Licence 1.0](https://opendatacommons.org/licenses/odbl/1-0/). [Processing code](https://github.com/wjcloudy/Wayline-NBT/tree/main/tools/maps) and [build instructions](https://github.com/wjcloudy/Wayline-NBT/blob/main/docs/Maps.md) describe the modifications. Preserve these notices if you redistribute the files.

The UK ZIP includes a separate, approximate GB postcode index from [OS Code-Point Open](https://www.ordnancesurvey.co.uk/products/code-point-open), 19 October 2026, converted to geographic coordinates under the [Open Government Licence v3.0](https://www.nationalarchives.gov.uk/doc/open-government-licence/version/3/).

Contains Ordnance Survey data © Crown copyright and database right 2026.

Contains Royal Mail data © Royal Mail copyright and database right 2026.

Contains National Statistics data © Crown copyright and database right 2026.
