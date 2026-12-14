# Release archives

## Publish

Push to `main`, then run with an authenticated GitHub CLI.

```sh
just release 0.2.0
```

[GitHub Actions](../.github/workflows/package.yml) tests and packages Linux
amd64 on `ubuntu-latest` and arm64 on `ubuntu-26.04-arm`. Each archive uses
a native runner because the packaging script targets the host architecture.
Once both archives pass verification, it
tags the tested commit and publishes both archives, their SHA-256 files
and generated release notes.

Both `0.2.0` and `v0.2.0` create `v0.2.0`. Existing tags are rejected.
A suffix such as `-rc.1` marks the release as a prerelease.

For a trial, run the workflow from GitHub Actions with publishing unchecked.

## Local build

Build on each target architecture (Linux amd64 or arm64). Use the
[build dependencies](install.md#build-dependencies) plus just, Python 3,
curl, tar with xz and gzip, sha256sum, readelf and Rust 1.89+ with Cargo
and the standard library copyright documentation. The release build
supplies its own resvg header and statically links the pinned resvg C API.
See [runtime requirements](install.md#runtime-requirements) for the shared libraries.

```sh
just package v0.1.0
cd dist
sha256sum -c lunch-v0.1.0-linux-amd64.tar.gz.sha256
```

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

## Tooling

GoReleaser is deliberately deferred. Two native builds need only tar and
sha256sum for packaging. Revisit it if more formats justify the extra tooling
or if [native cgo build support](https://goreleaser.com/resources/limitations/cgo/)
changes.
