# CelestieMan MOD

A community homebrew management environment for PlayStation 3.

CelestieMan MOD is being developed as an original application with its own interface, a configurable content library, a homebrew package catalogue, a shell and system utilities.

## Current development

The portable C++ core currently includes:

- Persistent configuration and configurable storage paths.
- Directory-based library discovery with per-entry metadata.
- Local package manifest parsing and catalogue validation.
- SHA-256 verification of homebrew package payloads.
- Safe package staging into /dev_hdd0/packages on PS3 (the XMB Package Manager handles the actual installation); host builds use Inbox/ under the configured data root.
- A host-side diagnostic executable and navigable interface preview.
- A first Ubuntu remote-agent service with authenticated, read-only system diagnostics.

Package records are intended for homebrew applications that the user is authorized to install. The package manager verifies each payload against the manifest SHA-256 before staging it. It does not silently install PKGs; the user completes installation through the PS3 XMB Package Manager.

## Remote Ubuntu

Ubuntu runs on a separate computer or server. CelestieMan MOD on PS3 is designed to become its controller; it does not run Proot or Ubuntu locally on HEN.

The initial Ubuntu Agent is in remote/. It exposes authenticated API v1 endpoints for health, system information, storage, memory and uptime. The first version is read-only and does not provide an arbitrary remote shell or package installation. Deploy and security details are in docs/REMOTE_UBUNTU.md.

The server agent is implemented, but the PS3 HTTPS transport, certificate validation, credential storage and live UI connection are not implemented yet. Do not treat the remote connection as operational until those parts are built and tested.

## Storage layout

The default data root is /dev_hdd0/CelestieMan on the console. It can be overridden with CELESTIE_HOME for host-side testing.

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

## Build

    make host
    ./build/celestieman --help
    make ui

The PS3 toolchain integration is separate. Set up PSL1GHT/PS3DEV first; the current core has not yet been validated on physical hardware.

## Development

See docs/DEVELOPMENT.md and docs/REMOTE_UBUNTU.md.


## Gamer-first desktop

CelestieMan starts in its classic PC-style desktop environment. The primary navigation is
Game Center, Applications, Files, System and Settings. The management shell is an advanced
diagnostic tool and is not the normal player workflow.

Game Center reads local library folders and their `celestie.ini` metadata. It supports
selection and session favorites in the current model. Selecting an entry currently displays
its metadata/status; actual game launching still requires a verified PS3 title-launch adapter.
The host desktop renderer is a development preview, not the PS3 RSX frontend.


### Game Center: biblioteca ampliada

El navegador de juegos incorpora filtros locales (todos, favoritos, homebrew, herramientas y emuladores), orden por nombre/categoría/Title ID y una ficha de información para cada entrada. Los filtros usan el campo `category` de `celestie.ini`; las categorías reconocidas son `homebrew` o `game`, `tool` o `utility`, y `emulator`. Los favoritos continúan guardándose de forma persistente.

En la previsualización de escritorio: `c` cambia el filtro, `o` cambia el orden, `i` muestra u oculta la ficha y `*` alterna el favorito. El lanzamiento real sigue pendiente del adaptador específico de PS3; la ficha no afirma que un título se pueda ejecutar si no existe ese soporte.


## Automated GitHub releases

The release workflow is in `.github/workflows/release.yml`.

- Push a version tag such as `v0.1.0` to run the full build, tests and publish a GitHub Release automatically.
- Or use Actions → Automated release → Run workflow and optionally enter a version. Manual runs are published as prereleases.
- The release currently attaches a Linux x86_64 development archive and its SHA-256 checksum.

The Linux archive is not a PS3 installer. A PS3 PKG will only be attached after the native PSL1GHT application, console-specific adapters and a verified PKG build target exist. The workflow deliberately does not manufacture a placeholder PKG.


## Checking for updates

The development archive includes `check-updates.sh`. On Linux, run it from the extracted archive:

```sh
./check-updates.sh 0.1.0
```

Replace `0.1.0` with the installed release version. The checker queries the GitHub latest-release endpoint, compares semantic versions, downloads the matching Linux development archive and SHA-256 file, and verifies the checksum before listing the archive contents. It does not overwrite running or installed files.

This is currently a Linux host updater/checker only. PS3 in-app update checks and PKG patch installation require the native PS3 HTTPS/download implementation and signed/verified PS3 PKG releases; those are not claimed to work yet.


## Native PlayStation 3 build

A separate PSL1GHT application now lives in `ps3/`. It has a real GameOS process entry point, registers the system exit callback, initializes DualShock pad input and exits cleanly on the CROSS button or XMB exit event.

With a PS3DEV/PSL1GHT toolchain installed and its environment configured:

```sh
make ps3
make ps3-pkg
```

The package target uses PSL1GHT's own `ppu_rules` and package tools. The expected output is `ps3/celestieman.pkg`.

**Current limitation:** this first native target is a launch/input bootstrap, not the finished CelestieMan desktop. It does not yet render the RSX desktop, show the mascot, scan the game library or launch games. The package must not be presented as a finished usable release until those components are implemented and tested on PS3 hardware. The host preview and this native target are separate programs.


### Automated native PS3 package build

The workflow `.github/workflows/ps3-package.yml` runs when files under `ps3/` change and can also be started manually from GitHub Actions. It uses the official `ps3dev/ps3dev` SDK distribution and builds PSL1GHT before invoking `make ps3-pkg`.

When the workflow succeeds, download **CelestieMan-MOD-PS3-PKG** from that run's Artifacts section. The artifact contains `celestieman.pkg` and its SHA-256 checksum. Artifacts are temporary CI outputs (14-day retention), not a published stable release.

The native program is still an early bootstrap: it registers the GameOS exit callback, initializes controller input and exits on CROSS. It is not yet the desktop interface and must not be mistaken for the complete gamer-facing application. Hardware testing is still required before calling it a usable release.


### Native RSX desktop

The PS3 target now has a first native RSX-rendered desktop instead of the blank launch loop. It initializes the display/framebuffers, draws a 2D desktop with a left navigation rail and status/footer areas, and reads DualShock input. The initial menu contains Game Center, Applications, File Manager, System Status, Settings and Advanced Terminal. D-pad Up/Down moves the selection, CROSS opens the selected section, CIRCLE returns to the home view, and START exits to the XMB.

This is the first graphical foundation, not the complete app: the sections currently share a common placeholder content panel. Game discovery, file operations, system metrics, terminal execution and real game launching still need their own implementations. Test the resulting PKG on a spare/test setup before relying on it.

## PS3 in-app updater and automatic releases

The native XMB application includes an UPDATE section. It queries the latest GitHub Release, compares its embedded build version, downloads the PS3 PKG and checksum, verifies SHA-256, and stages the verified package at `/dev_hdd0/packages/celestieman-update.pkg`. The user then completes installation through the PS3 XMB Package Manager; the updater does not replace a running executable or silently install packages.

Native builds embed a version in `ps3/include/version.h`. Main-branch builds use a development version. To publish a production update, push a semantic version tag such as `v0.2.0`. The Native PS3 package workflow builds that exact tag with version `0.2.0`; after a successful build, the release workflow automatically verifies the artifact checksum and publishes a GitHub Release containing `celestieman.pkg` and `celestieman.pkg.sha256`. The XMB updater reads those exact asset names.

A successful CI build and checksum verification do not prove the updater's HTTPS transport works on every PS3 network configuration. Test the update check, download, checksum verification and Package Manager installation on console hardware before treating an update as production-ready.
