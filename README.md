# Lunch Launcher

A keyboard launcher for Linux. Open it, type a few letters, choose a result.
The process exits when the menu closes. No background service.

**Planning stage.** The proposed commands below describe the first release.

| Command | Purpose |
| --- | --- |
| `lunch` | Find and open an installed application |
| `lunch --dmenu` | Filter lines from stdin and print the selection |
| `lunch power` | Lock, shut down, reboot or log out |

The first target is niri on Wayland. The first experiment is a Go menu
measured against Fuzzel on the same desktop.

[Design, milestones and benchmark plan](docs/plan.md)
