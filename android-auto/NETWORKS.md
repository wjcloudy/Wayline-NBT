# Charger directory and network names

The phone, Android Auto and trip planner share the same directory. Wayline uses its own two-letter labels. The operator names in `networks.json` identify the networks. They belong to their respective owners. No operator logos or website favicons are bundled.

## What ships in this build

| Data | Source, date and processing |
|---|---|
| `ccs.jsonl` | © [OpenStreetMap contributors](https://www.openstreetmap.org/copyright), [ODbL 1.0](https://opendatacommons.org/licenses/odbl/1-0/). UK CCS2 sites from Overpass on 31 December 2026. Includes public or permissive CCS sites and sites without an access tag. Individual stall markers at some sites are grouped. |
| `us.jsonl` | © OpenStreetMap contributors, ODbL 1.0. US CCS1 sites from Overpass on 31 December 2026. Socket tagging is incomplete. This list does not imply support for NACS or the availability of an adapter. |
| `services.json` | © OpenStreetMap contributors, ODbL 1.0. Wayline matches charger coordinates to UK and French motorway service polygons from 24 December 2026. The index of service names is an OSM derivative. |
| `fr.jsonl` and `irve-ports.json` | French Ministry of Transport and [IRVE contributors](https://www.data.gouv.fr/datasets/base-nationale-des-points-de-recharge-pour-vehicules-electriques-en-france-irve), retrieved 31 December 2026. [Licence Ouverte 2.0](https://www.etalab.gouv.fr/licence-ouverte-open-licence/). Wayline groups CCS points by site, removes duplicate records and keeps French public connector IDs separately for checking availability. Some records need an access check. |

The machine-readable indexes are available [in the source tree](https://github.com/wjcloudy/Wayline-NBT/tree/main/android-auto/app/src/main/assets). [Regional road and charger packs](https://github.com/wjcloudy/Wayline-NBT/releases/tag/maps-20261231-r2) are separate OSM derivatives. None of these databases is a live report of free stalls.

## Online checks

- [IONITY](https://www.ionity.eu/network) and [Electra](https://stations.go-electra.com/fr) publish station maps. The phone checks them when the app opens, at most once a day after success. A failed check can retry after an hour. Route scans and the browser use the local copy. Some map-only sites still require an access check.
- For a trip, the phone compares [Niek’s public-access list](https://github.com/Niek/tesla-superchargers) with [Supercharge.info](https://supercharge.info/). It downloads the two directories without sending a route or vehicle ID. It keeps only matching UK or French sites that report CCS2, an open bank and access for other EVs. A successful update replaces old matches. The phone discards unverified results after seven days. Before the first successful check, these sites are unavailable. Check the Tesla app for eligibility, live stalls and charging prices.
- With price checks enabled, [GRIDSERVE](https://www.gridserve.com/) receives requests for the public list of location pages and selected station pages. Wayline checks coordinates and rejects conflicting rates. [eborn](https://eborn.fr/tarifs/) publishes French rates by power band. Prices can change.
- Site directories and prices obtained at runtime remain subject to each provider’s terms. This repository does not distribute those snapshots. The usual network metadata, including your IP address, is visible to the relevant service. See the [data flow guide](https://github.com/wjcloudy/Wayline-NBT/blob/main/docs/AndroidAuto.md) for navigation, traffic and optional services.

## Refresh the charger lists

In GitHub open **Actions → Rebuild charger directories → Run workflow**. The [workflow](https://github.com/wjcloudy/Wayline-NBT/actions/workflows/chargers.yml) downloads UK and US stations from Overpass and the public French IRVE register. It validates record counts, bounds, access tags and checksums, then produces a **Wayline-chargers** artifact. It does not push a commit or publish a release.

- **On iDrive** unzip the artifact. In NBT Manager open **Wayline → Files** and add the file for your country from the iDrive folder. Keep the filename `ccs-uk.wlc`, `ccs-us.wlc` or `ccs-fr.wlc`. Reopen Wayline. The selected result shows the source and date. A directory older than the bundled one is rejected. Remove an override in Manager to restore the supplied edition. These files leave the maps and routing data in place.
- **For the next APK** review the files in the phone folder, update the five matching data files in `android-auto/app/src/main/assets` together, review the credits and run both test suites before release. The same checked-in data compiles into the NBT package. The directory workflow does not change anyone’s installed APK.

The [current snapshot](https://github.com/wjcloudy/Wayline-NBT/blob/main/android-auto/app/src/main/assets/charger-editions.json) contains 828 UK, 5,300 US and 13,716 French phone records. The native list leaves out 583 French entries that need an access check. Wayline combines the fast lists with the local map where available. Sites with similar pins may be grouped. Check the connector, access and live status before relying on a stop.

To make the same artifact locally from fresh public data, run

```sh
python3 -B tools/maps/charge_directory.py --refresh --output build/charge-pack
python3 -B tests/charge_directory.py build/charge-pack
```

The source queries select `amenity=charging_station` with `socket:type2_combo` in GB or `socket:type1_combo` in the US. For a repeatable offline build supply captured public responses named `uk.json`, `us.json` and `FR.csv` with `--from-files /path/to/exports --retrieved YYYY-MM-DD` instead of `--refresh`. Keep raw inputs out of Git. [The optional service-area matcher](https://github.com/wjcloudy/Wayline-NBT/blob/main/tools/maps/phone_chargers.py) reads UK and French service polygons separately.
