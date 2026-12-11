# Lunch design

## First decision

Prototype in Go. Keep search, selection and process control in ordinary Go
and confine native code to the display and text boundary. The open question
is how much of the startup and memory budget remains after drawing real text.
Measure that before committing to a language or building the app catalogue.

Start on Linux with niri. Use a keyboard-focused
[layer surface](https://wayland.app/protocols/wlr-layer-shell-unstable-v1),
shared-memory buffers, xkbcommon and Pango/Cairo. Try generated Wayland
bindings behind a small C bridge. Batch drawing calls per frame and redraw
only when input, scale or contents change. Avoid a polling loop. Exit cleanly
on compositor close or loss of focus. Defer X11 and other shell backends.

## What opening it should feel like

One quiet panel slightly above centre on the active display. Start at 560
logical pixels wide, clamped to the output, with a 52 px search field,
a hairline divider and up to eight 40 px rows. Keep the top edge fixed
as the list shrinks. Use the system sans font, a solid surface, a subtle
border and one rounded selection highlight. No entrance animation, persistent
shortcut bar or category headings. Keep an empty query useful.

Show a small icon and name for applications. Reserve secondary text for
ambiguous names. Plain lists get the full width without an empty icon gutter.
Keep the caret visible, support composed characters and test fractional scale,
long names, emoji fallback and high contrast. Show a single quiet empty state.
Never activate a stale selection when all matches disappear.

## Build in this order

1. **Ship a measurable picker prototype.** Read a finite list from stdin.
   Type to filter, move with arrows, Enter to accept, Escape to cancel.
   Prefer exact, prefix, word-start and then subsequence matches, with
   input order breaking ties. Preserve duplicate rows by their input index.
   Print the original selected line plus newline and exit 0. Cancel with
   status 1 and no stdout. Report errors on stderr with status 2. Run the
   benchmark below before adding application discovery.
2. **Make it a daily launcher.** Discover applications in XDG precedence
   order using the [Desktop Entry Specification](https://specifications.freedesktop.org/desktop-entry/latest/).
   Cover desktop IDs, user overrides, hidden entries, desktop visibility,
   TryExec, localised names and keywords. Evaluate GIO for discovery and
   activation against the measured budget. Test quoted arguments, field
   codes, terminal apps and D-Bus activation. Never feed Exec to a shell.
   Resolve icons only for visible rows. Start with a fresh scan. Add a
   disposable on-disk index only if profiling warrants it, testing additions,
   edits, removals and locale changes between invocations.
3. **Reuse the picker for power.** Offer Lock, Shutdown, Reboot and Logout
   in that order. Bind each to a fixed action ID. Lock immediately via the
   configured session locker. Require a second choice for the other three,
   defaulting to Cancel. Use session-aware logout on niri and normal logind
   requests for power operations. Respect inhibitors, surface failures and
   keep unavailable actions disabled. Test with recording stubs.
4. **Prove extension support with a script.** Pipe font family names from
   fontconfig through the picker. Try an emoji list next. If a script needs
   to separate a display label from a value, consider an index output flag.
   Keep external commands opt-in and off the normal application startup path.

## Small reusable pieces

Each source owns its data and the meaning of selection. The picker takes
rows with a stable ID, label and optional search terms, detail and icon.
It returns an ID or cancellation. Keep the query, ordered matches, selected
index and scroll offset together. The renderer needs only the search field,
visible rows and selection. Extract more primitives when another view needs
them. No plugin ABI, widget framework or background indexer in the first pass.

## Performance gate

Use Blacktower on niri with a fixed refresh rate, scale, font, row count and
identical input. Record builds, versions and configuration. Compare release
binaries with Fuzzel in dmenu mode, icons off, using the same prebuilt files
of 100, 1,000 and 10,000 rows. Then compare the actual app menus separately
with matching icon settings. Check the first key typed immediately on open
survives and produces the right selection.

| Measure | Method | Initial target |
| --- | --- | --- |
| Startup | Parent timestamp just before spawn to first presented, populated frame | Warm p95 within one refresh interval of Fuzzel |
| Filtering | Key event to presented frame with updated matches | Warm p95 within two refresh intervals at 1,000 rows |
| Memory | Sample /proc/PID/smaps_rollup at rest and after filtering, record peak RSS separately | Resting PSS within 2 MiB of Fuzzel |
| Idle | Check CPU time over 10 seconds open, then inspect processes after dismissal | No periodic redraws or surviving launcher process |

Alternate runs for 100 warm samples each. Report median and p95. Record
first launches after login separately, alternating which binary runs first
across sessions. Do not flush system caches. Use the same compositor trace
for both clients where possible, or instrument both with
[presentation feedback](https://wayland.app/protocols/presentation-time)
on the same clock. Label first buffer commit as a proxy if presentation
timing is unavailable. Run memory sampling separately from timing.

These are provisional thresholds, not results. Aim to match or beat Fuzzel.
If the picker misses, compare an empty process, a blank surface and a
populated menu. Investigate font setup, native libraries and allocations.
Try the same thin picker in Zig if Go runtime overhead accounts for the gap.
