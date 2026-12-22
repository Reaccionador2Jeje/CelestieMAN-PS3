# CelestieMan MOD

A community homebrew management environment for PlayStation 3.

CelestieMan MOD is being developed as an original application with its own interface, a configurable content library, a homebrew package catalogue, a shell and system utilities.

## Current development

The first implementation milestone focuses on the portable C++ core:

- Persistent configuration and configurable storage paths.
- Directory-based library discovery with per-entry metadata.
- Local package manifest parsing and catalogue validation.\n- SHA-256 verification of homebrew package payloads.\n- Safe package staging into `/dev_hdd0/packages` on PS3 (the XMB Package Manager can then handle the actual installation); host builds use `Inbox/` under the configured data root.
- A host-side diagnostic executable for testing the core before console integration.

This milestone does not install commercial game images, bypass licences, or download copyrighted game content. Package records are intended for homebrew applications that the user is authorized to install. The package manager verifies each payload against the manifest SHA-256 before staging it. It does not execute or silently install PKGs: the user reviews the staged file and completes installation through the PS3 XMB Package Manager. Native UI, direct installation integration, and hardware testing remain future work.

## Storage layout

The default data root is `/dev_hdd0/CelestieMan` on the console. It can be overridden with `CELESTIE_HOME` for host-side testing.

```
/dev_hdd0/CelestieMan/
├── Library/
├── Packages/
├── Repositories/
├── Themes/
├── Covers/
├── Plugins/
├── Logs/
├── Config/
└── Cache/
```

## Build

Host diagnostic build:

```sh
make host
./build/celestieman --help
```

PS3 toolchain integration is a separate target. Set up PSL1GHT/PS3DEV first, then run `make ps3`. The current core has not yet been validated on physical hardware.

## Library metadata

Each library directory may contain a `celestie.ini` file:

```ini
name=My Homebrew
title_id=ABCD12345
category=homebrew
version=1.0
```

## Package manifest format

Package metadata uses a simple UTF-8 `.cpm` key/value format:

```ini
id=org.example.application
name=Example Homebrew
version=1.0.0
publisher=Example Publisher
type=homebrew
file=example.pkg
sha256=REPLACE_WITH_64_HEX_SHA256
```

Manifests are metadata only. Verify origin and contents before using any package.

## Development

See `docs/DEVELOPMENT.md` for module boundaries and the next milestones.
