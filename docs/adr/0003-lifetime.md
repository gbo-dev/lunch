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
