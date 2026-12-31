# Preparing a Wayline submission

**Public beta.** Check the [submission queue](https://github.com/NBTFoundry/community-apps/pulls?q=is%3Apr+Wayline) for the current status. Use the current [submission instructions](https://github.com/NBTFoundry/community-apps#submit-an-application) and [icon rules](https://github.com/NBTFoundry/community-apps/blob/main/docs/app-icons.md) again before publishing. Pin an exact, reviewed commit for each submission.

## What would ship

- The app ID is `wayline`. It targets NBT EVO QNX 6.5 ARMv7 little-endian, Bridge 1.26. An x86 NBT release has not been validated. Use category `tool`.
- The community workflow supplies the SDK and toolchain. `make module` uses `NBT_SDK_DIR` to build `build/wayline.so` and `build/resources`. The SDK 0.29.2 pin is `eacb0088501d7a9792f8f5a72b4c65ac287cda1c`. Python 3 with NumPy and Pillow, Lato and the checked-in assets suffice for this target. No model source, private map key, APK, UK downloads, Manager checkout or publisher key is required.
- `release/package.args` contains permissions, settings and `--icon release/icon.png`. The 256 × 256 RGBA icon and its editable [SVG](../release/icon.svg) live here. Read [permission for the icon](../release/ICON-LICENSE.md), the [limited licence](../LICENSE.md), [third-party notices](../NOTICE.md) and [0.5.14 notes](../release/notes/0.5.14.md).
- Only the unsigned NBT module and its resources enter the community build. The Android app, maps, private signing key and credentials are outside its published payload. NBTFoundry signs the accepted app. Its package signature and community version sequence differ from the developer packages here. [Manager checks the signing key](https://github.com/NBTFoundry/manager/blob/main/PROTOCOL.md). A community release cannot update a separately signed developer installation in place. Preserve app data before changing publisher.

## Permission review

| Manager capability | Why Wayline requests it |
|---|---|
| Show, Controller, Runner | Display the app, take iDrive input and run inside Manager |
| Status, number keys, live settings | Manager integration and optional shortcuts and settings |
| Car data | Read available road and indicated speeds, position, altitude, destination, brake contact, outside and cabin temperature, heat and climate settings |
| Diagnostics | Read selected i3 signals and perform manual parked fault reads. No actuator commands, coding or clearing codes |
| Service | Local polling and learning when minimised, subject to permission and a fresh heartbeat |
| Files | Optional vehicle maps, charging sites and route files. Maximum 1,024 MiB per file and 1,536 MiB total |
| Companion | Routes, search, music metadata and opt-in EV output. All paired Companion clients can see enabled output |

Local reads default on after Manager approval and fresh speed. An explicit Off persists. Phone sharing defaults off. Only the Manager bridges are used by the native app. The Android code has separate network clients. Review any new scan warnings together with the source. For example, Java event listeners and route forks are not native car access. The Android link connects over a paired Wi-Fi Manager session. The desktop simulator and transport tests do not run in the app.

## Local rehearsal

1. Audit the complete tracked tree and history. Run the [publication checks](Privacy.md), review any new media and confirm the terms in [NOTICE](../NOTICE.md). Verify the map credits and availability of machine-readable derivatives. A successful build cannot certify rights.
2. In an isolated checkout with the community SDK and toolchain, run the exact `build` command generated below. Check SDK ancestry, the module ABI, resource paths, icon readability and installed size. Recheck [the Manager limits](https://github.com/NBTFoundry/manager) before increasing resources. Rehearse with temporary test keys only.
3. Use an inspected local checkout of [community-apps](https://github.com/NBTFoundry/community-apps) and a fresh copy of [the reserved application list](https://github.com/NBTFoundry/NBTFoundry.github.io/blob/main/apps.json). Commit any changes first. Then run from this repository.

```sh
python3 -B -I tools/community.py --commit HEAD \
  --community build/community-apps --reserved build/regional/apps.json
```

The script writes `build/community-submission/apps/wayline.json`, `matrix.json` and `review.md`. Review the pinned source SHA, SDK, licence and every warning. It uses the official entry checker and source scanner and checks that the SDK is on upstream main. The script neither pushes nor signs. Without the two optional review paths it only generates a draft.

4. After rights and release approval, rerun the checks on that exact public commit and prepare a pull request adding **only** `apps/wayline.json` to community-apps. Include a description of read-only access, privacy defaults, parked testing, compatibility and limitations. Do not upload credentials, packages or artwork to the catalogue repository. For an update, raise the version, write the new car-facing release note and regenerate the commit pin.
