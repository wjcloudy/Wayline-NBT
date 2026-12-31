# What Wayline shares

The NBT app runs in NBT Manager on a compatible head unit. The Android companion has a separate pairing and separate storage. **Pairing does not switch on car data sharing.** Enable each optional link only on car Wi-Fi you trust.

## Inside the car

- With Manager permission, local car readings start automatically on a fresh speed signal. **Car readings → Off** is remembered. Learning uses speed, battery power and outside air temperature. When learning, Wayline can look up the current height from the offline map using BMW GPS or use the BMW altitude. The learning file stores aggregate distances, energy and fitted values without a list of locations. History, preferences, cached maps and routes may stay on iDrive after closing the screen.
- **Send car data** is off by default. While enabled, all paired phones with Companion access can read the EV and tyre page. It carries timestamps, readings and their ages. It omits the VIN, vehicle position and trip history. Requests are signed. The local response is unencrypted.
- There is no two-hour cut-off for fresh readings. Switch off **Send car data** or stop the service to end sharing. Minimising the viewer can leave the service running. Loss of permission, a sleeping car or Manager stopping the service interrupts collection. The service does not automatically resume sharing on a new session.
- In the companion select **Car link → Car readings → Read from iDrive**. **Keep widget live** starts a foreground service with a persistent notification. Stale values disappear. A map transfer can temporarily occupy the connection. After the transfer the widget retries. A loss of contact for 45 seconds while polling ends the background link. A sender that explicitly expires a legacy session still controls that session.

## Phone, navigation and map downloads

- Pairing uses an Android Keystore key specific to Wayline. **Scan car QR code** uses the camera on the phone. It reads Wi-Fi credentials locally and passes them to Android for a connection request. Wayline does not log the code or store the password. Camera, precise location and, on newer phones, Nearby devices are requested for this step. Manual Wi-Fi setup skips the camera. Identifying car Wi-Fi can require precise location permission. The background widget does not request GPS fixes. Navigation can use location. Forgetting a car stops the link. Remove that pairing from NBT Manager too.
- Searching for a place and calculating routes can send search terms or trip coordinates to Android’s geocoder and OSRM. Tile, traffic, weather, elevation and availability queries can disclose an area, route points or charger IDs. Handing a trip to Google Maps shares its destination. See [Android Auto](AndroidAuto.md), [charger sources](../android-auto/NETWORKS.md) and [map details](Maps.md).
- Sending trips to iDrive shares the selected destination, route and planning data. Starting phone navigation for iDrive can send BMW GPS and destination requests to the phone. Music sharing separately sends track and playback information. Disable each link or stop it from its notification when finished.
- Public map downloads contact GitHub over HTTPS for the catalogue and selected files. No repository token is needed. The app verifies the signature and file digests. Choosing a saved file works offline. A previous private build may have saved a token on the phone. **Offline maps → Download a map instead → Remove old GitHub token** clears that local copy when present. Revoke the token on GitHub separately.

## Reports and contributions

Never include a real VIN, registration, phone identifier, Wi-Fi details, precise personal location, trace, pairing code, key or screenshot of a real trip in an issue or pull request. Reproduce the problem in the simulator and describe the app version, screen, action, expected result and what happened. Crop or recreate anything that includes a notification or account name.

The published examples use the London–Oxford replay, public roads and landmarks, charger and postcode databases, invented readings and synthetic device addresses. The [data notices](../NOTICE.md) document their sources. The Desktop Head Unit gallery can be generated locally. Real phone captures are excluded.

## Publication checks

Stage the intended files first. Run from the repository root using Python 3 and Git.

```sh
python3 -B tools/ci/public_check.py --history
gitleaks git --redact=100 --no-banner --log-opts="--all --full-history" .
```

The first check reads the staged files. With `--history` it also covers reachable Git objects and commit metadata, including data deleted before the tip of a branch. It checks common personal paths, VINs, private keys, image metadata, prohibited files, licences and local guide links. It flags changes to opaque binaries, map packs and location or device literals. Some drawing coordinates also match the pattern.

Compare `--report` with [current fingerprints](../tools/ci/public-data.json) and `--history --report` with [earlier fingerprints](../tools/ci/public-history.json). The reports contain paths and hashes. Inspect the underlying changes before approving a new entry. If a previously reviewed fixture is replaced, keep its old fingerprint in the history list. Stage the lists before rechecking. A file deleted from a branch can still be read from an earlier commit.

Review every new image visually, check binary sources and inspect release downloads separately. These tests do not recognise all sensitive data or verify permissions to redistribute a file. A CI job runs after a push, so do these checks locally before sharing. If a secret was committed, revoke it first and follow [GitHub’s removal guidance](https://docs.github.com/en/authentication/keeping-your-account-and-data-secure/removing-sensitive-data-from-a-repository).
