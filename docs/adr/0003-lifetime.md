---
status: accepted
---

# Keep the launcher short-lived

Start a fresh process for each invocation. Repeating an app or power command
signals the open picker through a per-user, per-display, per-menu Linux
abstract Unix socket. The kernel releases it on exit. This avoids a resident
service and stale PID files at the cost of repeating discovery on open.

Usage is durable user state. Store a decaying score and last activation time
per desktop entry ID in XDG state. This survives app renames and cache
clears without keeping a log of queries or individual launches.

## Memory and thumbnails

Lunch requests small pages for its own short-lived allocations on Linux.
On hosts with transparent huge pages enabled, sparsely touched allocations
can otherwise cost several MiB. Lunch restores the inherited setting before
launching an application or power command.

Oversized PNGs can dominate startup because decoding and downsampling scale
with the source pixel count. Cache the exact premultiplied pixels at the
requested size. A fixed set of slots bounds disk use without a directory
scan or cleanup process. Collisions cost a fresh decode. A checksum covers
source metadata, path, size and pixels so stale or corrupt entries are misses.
