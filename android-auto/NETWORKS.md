# Charger directory and network names

The phone, Android Auto and trip planner share the same directory. Wayline uses its own two-letter labels. The operator names in `networks.json` identify the networks. They belong to their respective owners. No operator logos or website favicons are bundled.

## What ships in this build

| Data | Source, date and processing |
|---|---|
| `ccs.jsonl` | © [OpenStreetMap contributors](https://www.openstreetmap.org/copyright), [ODbL 1.0](https://opendatacommons.org/licenses/odbl/1-0/). UK area from Overpass on 19 December 2026. Includes public or permissive CCS sites and sites without an access tag. Individual stall markers at some sites are grouped. |
| `services.json` | © OpenStreetMap contributors, ODbL 1.0. Wayline matches charger coordinates to UK and French motorway service polygons from 24 December 2026. The index of service names is an OSM derivative. |
| `fr.jsonl` and `irve-ports.json` | French Ministry of Transport and [IRVE contributors](https://www.data.gouv.fr/datasets/base-nationale-des-points-de-recharge-pour-vehicules-electriques-en-france-irve), 13 December 2026, retrieved 19 December 2026. [Licence Ouverte 2.0](https://www.etalab.gouv.fr/licence-ouverte-open-licence/). Wayline groups CCS points by site, removes duplicate records and keeps French public connector IDs separately for checking availability. Some records need an access check. |

The machine-readable indexes are available [in the source tree](https://github.com/wjcloudy/Wayline-NBT/tree/main/android-auto/app/src/main/assets). [Regional road and charger packs](https://github.com/wjcloudy/Wayline-NBT/releases/tag/maps-20261231) are separate OSM derivatives. None of these databases is a live report of free stalls.

## Online checks

- [IONITY](https://www.ionity.eu/network) and [Electra](https://stations.go-electra.com/fr) publish station maps. The phone checks them when the app opens, at most once a day after success. A failed check can retry after an hour. Route scans and the browser use the local copy. Some map-only sites still require an access check.
- For a trip, the phone compares [Niek’s public-access list](https://github.com/Niek/tesla-superchargers) with [Supercharge.info](https://supercharge.info/). It downloads the two directories without sending a route or vehicle ID. It keeps only matching UK or French sites that report CCS2, an open bank and access for other EVs. A successful update replaces old matches. The phone discards unverified results after seven days. Before the first successful check, these sites are unavailable. Check the Tesla app for eligibility, live stalls and charging prices.
- With price checks enabled, [GRIDSERVE](https://www.gridserve.com/) receives requests for the public list of location pages and selected station pages. Wayline checks coordinates and rejects conflicting rates. [eborn](https://eborn.fr/tarifs/) publishes French rates by power band. Prices can change.
- Site directories and prices obtained at runtime remain subject to each provider’s terms. This repository does not distribute those snapshots. The usual network metadata, including your IP address, is visible to the relevant service. See the [data flow guide](https://github.com/wjcloudy/Wayline-NBT/blob/main/docs/AndroidAuto.md) for navigation, traffic and optional services.

## Rebuild the open indexes

Download the [national IRVE CSV](https://www.data.gouv.fr/datasets/base-nationale-des-points-de-recharge-pour-vehicules-electriques-en-france-irve). Use Overpass JSON exports for charging stations with `socket:type2_combo` in the UK box `49.85,-8.3,60.95,1.91` and for `way[highway=services]` polygons in the UK and France. Export centres for stations and complete geometry for areas. Keep the unfiltered inputs out of Git.

```sh
python3 tools/maps/phone_chargers.py ccs.json france.csv areasGB19.json areasFR19.json
```

A newer snapshot changes the results. Update the dates, check access rules and review the output before distribution. The [generator](https://github.com/wjcloudy/Wayline-NBT/blob/main/tools/maps/phone_chargers.py) needs no operator directory or credentials.
