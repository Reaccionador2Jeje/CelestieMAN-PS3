# Development notes

## Module boundaries

- `core/config`: default paths and storage initialization.
- `library/game_library`: directory discovery and `celestie.ini` metadata.
- `packages/manifest`: strict parser for the small `.cpm` manifest format.
- `packages/catalog`: local manifest discovery and package-file presence checks.
- `main`: host diagnostic shell used to exercise the core.

## Trust boundaries

A catalogue entry is untrusted metadata until its publisher and package bytes are verified. The current implementation checks required fields, restricts package type to `homebrew`, validates the SHA-256 field syntax, and prevents manifest filenames from escaping the package directory. It does not yet calculate the digest or install PKG files.

The online repository client must use an explicit repository allowlist, HTTPS, digest verification, publisher signatures, compatibility checks and a user confirmation step.

## Next milestones

1. Add a tested SHA-256 implementation or a vetted library supported by the PS3 toolchain.
2. Add a signed repository index format and HTTPS transport.
3. Add a PS3 frontend using PSL1GHT input, video and RSX APIs.
4. Add console-side package handoff only after testing with a non-critical homebrew package.
5. Add unit tests and CI for host builds; keep PS3 toolchain builds separate.
