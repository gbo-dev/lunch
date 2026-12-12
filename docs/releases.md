# Release archives

## GitHub Actions

Push your changes to `main`, then use the authenticated GitHub CLI to start
[Package Linux archives](../.github/workflows/package.yml).

```sh
just release v0.1.0
# Or without just
gh workflow run package.yml --ref main -f version=v0.1.0
```

Both `0.1.0` and `v0.1.0` produce archives named `lunch-v0.1.0-linux-<arch>.tar.gz`.
Each Ubuntu 26.04 runner tests a native build and verifies the extracted archive.
Download the amd64 and arm64 artifacts from the run within seven days.
The workflow creates no tags or releases.

## Local build

Build on each target architecture (Linux amd64 or arm64). Use the
[build dependencies](install.md#build-dependencies) plus just, Python 3,
curl, tar with xz and gzip, sha256sum, readelf and Rust 1.89+ with Cargo
and the standard library copyright documentation. The release build
supplies its own resvg header and statically links the pinned resvg C API.
Other native libraries and the `gio` command come from the target system.

```sh
just package v0.1.0
cd dist
sha256sum -c lunch-v0.1.0-linux-amd64.tar.gz.sha256
```

Upload each `.tar.gz` and its matching `.tar.gz.sha256` file together.
The command only builds local assets. A checksum detects corruption.
It does not authenticate the publisher.

## Licensing

[MIT](../LICENSE) covers Lunch's original code. Keep
[third-party notices](../THIRD_PARTY_NOTICES) and the generated `notices/`
directory with each binary. Screenshots, wallpapers and app icons are
excluded from the release archives.

Before updating dependencies, review the Go modules, the
[Rust inventory](../scripts/release/crates.txt), source notices and toolchain
licenses for both targets. The packaging script checks the pinned source
digest and rejects changes to the expected Go modules and Rust inventory.
Review the extracted archive before publication.

## Tooling

GoReleaser is deliberately deferred. Two native builds need only tar and
sha256sum for packaging. Revisit it if more formats justify the extra tooling
or if [native cgo build support](https://goreleaser.com/resources/limitations/cgo/)
changes.
