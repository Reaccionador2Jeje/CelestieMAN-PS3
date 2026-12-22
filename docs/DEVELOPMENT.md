# Development notes

## Module boundaries

- \`core/config\`: default paths and storage initialization.
- \`library/game_library\`: directory discovery and \`celestie.ini\` metadata.
- \`packages/manifest\`: strict parser for the small \`.cpm\` manifest format.
- \`packages/catalog\`: local manifest discovery and package-file presence checks.
- \`packages/package_manager\`: streaming SHA-256 verification and safe staging into the install inbox.
- \`runtime/linux_runtime\`: isolated local root filesystem, path confinement, built-in command applets and host-side runtime tests.
- \`ui\`: page model, menu navigation, and renderer abstraction; the current console renderer is a host-side preview, not the PS3 RSX frontend.
- \`main\`: host diagnostic shell and \`--linux\` runtime preview used to exercise the core.

## Linux Runtime scope

The first native runtime milestone is a local userspace hosted inside the CelestieMan homebrew process. It creates \`Linux/rootfs\` below the CelestieMan data directory and initializes a small Linux-like directory tree. Its shell provides built-in applets for navigation and basic text-file operations.

This is **not a Linux kernel, a virtual machine, Proot, or a general Linux ELF loader**. It does not yet execute Debian/Ubuntu binaries, load arbitrary PPU ELF files, provide a Linux syscall ABI, or expose root privileges. Commands run inside the runtime's confined root directory; symbolic links are rejected to prevent escaping that root.

The current POSIX filesystem backend is compiled and tested on the host. The PS3 build still needs a dedicated GameOS filesystem adapter using the supported PSL1GHT/LV2 APIs, controller-driven terminal input, and an RSX desktop renderer. Until those pieces are implemented and tested on a real console, the runtime must not be described as running on PS3 hardware.

## Trust boundaries

A catalogue entry is untrusted metadata until its publisher and package bytes are verified. The current implementation checks required fields, restricts package type to \`homebrew\`, validates the SHA-256 field syntax, and prevents manifest filenames from escaping the package directory. The package manager calculates and compares the digest before staging; it does not silently install PKG files.

The runtime filesystem rejects symlinks and normalizes virtual paths before mapping them below its root. It intentionally omits privilege escalation, arbitrary shell execution, recursive deletion, device access and package installation.

The online repository client must use an explicit repository allowlist, HTTPS, digest verification, publisher signatures, compatibility checks and a user confirmation step.

## Build and tests

- \`make host\`: build the management CLI and native runtime preview.
- \`make ui\`: build the host-side menu preview.
- \`make runtime-test\`: test rootfs initialization, command parsing, file operations and path confinement.
- \`make remote-test\`: test the portable remote protocol state machine.

## Next milestones

1. Implement the GameOS filesystem adapter against the exact PSL1GHT headers and verify it with the PS3 toolchain.
2. Add a controller-driven terminal input layer for the DualShock.
3. Implement the desktop shell with RSX rendering, window/panel navigation and built-in file manager.
4. Add a documented native applet ABI and package format before attempting any third-party program support.
5. Investigate a Linux-compatible executable loader only after the syscall and ABI boundary is designed; do not label the current built-in shell as general Linux binary compatibility.
6. Add PS3 toolchain CI and hardware testing as separate gates from host tests.


## Gamer-first desktop milestone

The desktop opens as the default application. Its main navigation presents Game Center,
Applications, Files, System and Settings. Game Center reads the existing local game library,
shows title IDs when available, and supports in-session favorites. A selected game is not
launched yet: safe launching requires a separate PS3-specific adapter and compatibility checks.

The terminal is now an advanced tool, not the primary interface. The host preview accepts
`g` for Game Center, `a` for Applications, `f` for Files, `t` for the diagnostic terminal,
`w/s` for navigation, Enter to select, `b` to go back, and `h` to return to the desktop.

The current canvas is still a renderer abstraction with a console preview. It is not yet an
RSX implementation, and the DualShock controls are not wired to the model on PS3 hardware.
