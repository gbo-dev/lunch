"""One private headless Sway output. Never send input to the user's display."""
import csv
import json
import os
from pathlib import Path
import random
import select
import shutil
import subprocess as sp
import sys
import tempfile
import time

out = Path(__file__).resolve().parent / "out"
launcher = out.parents[1] / "bin/lunch"
commands = {
    "fuzzel": ["fuzzel", "--config=/dev/null", "--dmenu", "--no-icons",
               "--font=sans-serif:pixelsize=16", "--lines=8", "--line-height=40",
               "--width=52", "--horizontal-pad=20", "--vertical-pad=6",
               "--border-width=0", "--match-mode=exact", "--no-sort", "--match-workers=1",
               "--delayed-filter-ms=0"],
    "lunch": [launcher, "--dmenu"],
}


def sample(name, fixture, mode):
    if fixture is not None:
        fixture.seek(0)
    start = time.monotonic_ns()
    proc = sp.Popen(commands[name], env=session, stdin=fixture, stdout=sp.PIPE)
    events = []

    def frame(after_key=False):
        pressed = None
        commit = None
        while select.select([sway.stdout], [], [], 2)[0]:
            line = sway.stdout.readline()
            if not line:
                raise RuntimeError("compositor stopped")
            pid, kind, ns = line.decode().split()
            if int(pid) != proc.pid:
                continue
            t = int(ns)
            events.append((kind, t))
            if kind == "K":
                if pressed is not None:
                    raise RuntimeError(("missed frame", name, events))
                pressed = t
            elif kind == "C" and commit is None and (pressed is not None or not after_key):
                commit = t
            elif kind == "P" and commit is not None:
                origin = pressed if after_key else start
                return (t - origin) / 1e6, (commit - origin) / 1e6
        raise RuntimeError((name, proc.poll(), events))

    def memory(file="smaps_rollup", field="Pss:"):
        lines = Path(f"/proc/{proc.pid}/{file}").read_text().splitlines()
        return next(int(s.split()[1]) for s in lines if s.startswith(field))

    def cpu():
        return sum(map(int, Path(f"/proc/{proc.pid}/stat").read_text().split()[13:15]))

    try:
        shown, committed = frame()
        result = dict(start=shown, commit=committed)
        if fixture is None or mode in ("memory", "idle"):
            time.sleep(.04)
        if mode in ("memory", "idle"):
            result["pss"] = memory()
        if fixture is None:
            sp.run(["wtype", "-k", "Escape"], env=session, check=True, timeout=3)
            proc.communicate(timeout=3)
            if proc.returncode != (0 if name == "fuzzel" else 1):
                raise RuntimeError((name, proc.returncode))
            return result
        if mode == "idle":
            before = cpu()
            time.sleep(10)
            result["ticks"] = cpu() - before
            result["redraw"] = int(bool(select.select([sway.stdout], [], [], 0)[0]))
        keys = ["wtype", "-d", "34", "ter", "-k", "BackSpace", "-s", "40", "-k", "Return"]
        with sp.Popen(keys, env=session) as kb:
            for i in range(4):
                result[f"key{i}"], result[f"draw{i}"] = frame(after_key=True)
            if mode == "memory":
                result["filtered"] = memory()
                result["peak"] = memory("status", "VmHWM:")
            choice = proc.communicate(timeout=2)[0]
            expected = b"Terminal 00008\n" if name == "lunch" else b"Notes 00006\n"
            if kb.wait() or choice != expected or proc.returncode:
                raise RuntimeError((name, choice, proc.returncode, events))
        if mode == "debug":
            print(name, choice, flush=True)
        return result
    finally:
        if proc.poll() is None:
            proc.kill()
            proc.wait()


def compare_apps():
    """Only Escape is sent on the installed applications path."""
    from statistics import median

    # Always benchmark the full app list, even if the user prefers compact mode.
    session["XDG_CONFIG_HOME"] = runtime
    commands["lunch"] = [launcher]
    commands["fuzzel"] = ["fuzzel", "--config=/dev/null", "--icon-theme=hicolor",
                          "--cache=" + runtime + "/history", "--font=sans-serif:pixelsize=16",
                          "--lines=8", "--line-height=40", "--width=52",
                          "--horizontal-pad=20", "--vertical-pad=6", "--border-width=0"]
    rng = random.Random(5)
    results = {"lunch": [], "fuzzel": []}
    with (out / "apps.csv").open("w") as f:
        writer = csv.DictWriter(f, fieldnames=["name", "mode", "start", "commit", "pss"])
        writer.writeheader()
        for mode, count in (("warmup", 2), ("time", 100), ("memory", 10)):
            for _ in range(count):
                for name in rng.sample(list(results), 2):
                    time.sleep(rng.random() * .017)
                    result = sample(name, None, mode)
                    writer.writerow(dict(name=name, mode=mode, **result))
                    if mode != "warmup":
                        results[name].append(result)
    metrics = {}
    for name, samples in results.items():
        starts = sorted(r["start"] for r in samples if "pss" not in r)
        commits = sorted(r["commit"] for r in samples if "pss" not in r)
        rest = median(r["pss"] for r in samples if "pss" in r) / 1024
        print(f"{name} startup p50/p95 {median(starts):.2f}/{starts[94]:.2f} ms, "
              f"commit p95 {commits[94]:.2f} ms, resting PSS {rest:.2f} MiB")
        metrics[name] = (starts[94], commits[94], rest)
    start, commit, rest = metrics["lunch"]
    baseline, _, memory = metrics["fuzzel"]
    checks = {"startup commit": commit <= 32, "presentation": start <= baseline + 1000 / 60,
              "memory": rest <= memory + 2}
    failed = [label for label, passed in checks.items() if not passed]
    print("App budgets", "missed " + ", ".join(failed) if failed else "pass")


def smoke():
    session["XDG_CONFIG_HOME"] = runtime
    session["XDG_STATE_HOME"] = runtime + "/state"
    session["XDG_CACHE_HOME"] = runtime + "/cache"

    def wait_for_file(path):
        for _ in range(100):
            if path.exists():
                return
            time.sleep(.01)
        raise RuntimeError(f"activation did not create {path.name}")

    def check(args, keys, expected=b"", status=0, data=b"", event="P", **env):
        with sp.Popen([launcher, *args], env=dict(session, **env), stdin=sp.PIPE,
                      stdout=sp.PIPE) as proc:
            proc.stdin.write(data)
            proc.stdin.close()
            try:
                while select.select([sway.stdout], [], [], 3)[0]:
                    line = sway.stdout.readline()
                    if line.startswith(f"{proc.pid} {event} ".encode()):
                        break
                else:
                    raise RuntimeError(("no window", proc.poll(), args))
                if callable(keys):
                    keys()
                elif keys is None:
                    sp.run([launcher, *args], env=dict(session, **env), check=True, timeout=3)
                else:
                    sp.run(["wtype", *keys], env=session, check=True, timeout=3)
                code = proc.wait(timeout=3)
                result = proc.stdout.read()
                if (code, result) != (status, expected):
                    raise RuntimeError((args, keys, code, result, expected))
            finally:
                if proc.poll() is None:
                    proc.kill()

    enter = ["-k", "Return"]
    cancel = ["-k", "Escape"]
    down = ["-k", "Down"]
    check(["--dmenu"], ["ale", "-k", "Left", "-k", "Left", "pp", *enter], b"Apple\n",
          data=b"Grape\nApple\n")
    check(["--dmenu"], ["zz", *enter, *cancel], status=1, data=b"A\n")
    check(["--dmenu"], cancel, status=1)
    # A burst at the list boundary must leave the next navigation key intact.
    check(["--dmenu"], ["-k", "Up"] * 150 + down + enter,
          b"Beta\n", data=b"Alpha\nBeta\n")
    for key in (["w"], ["-k", "BackSpace"]):
        check(["--dmenu"], ["red blue", "-M", "ctrl", *key, "-m", "ctrl", *enter],
              b"Red apple\n", data=b"Orange\nRed apple\n")
    check(["--dmenu"], ["red blue", "-M", "ctrl", "-k", "Left", "-M", "shift",
                        "-k", "Right", "-m", "shift", "-m", "ctrl", "apple", *enter],
          b"Red apple\n", data=b"Orange\nRed apple\n")
    check(["--dmenu"], ["blue apple", "-k", "Home", "-M", "ctrl", "-k", "Delete",
                        "-m", "ctrl", *enter], b"Red apple\n", data=b"Orange\nRed apple\n")
    select_all = ["-M", "ctrl", "a", "-m", "ctrl"]
    check(["--dmenu"], ["old", *select_all, "new", *enter], b"New\n", data=b"Old\nNew\n")
    check(["--dmenu"], ["xyz", *select_all, "-k", "BackSpace", *enter],
          b"First\n", data=b"First\nSecond\n")
    check(["--dmenu"], [*down, *enter], "Blåbär 🍇\n".encode(),
          data="Orange\nBlåbär 🍇".encode())
    if shutil.which("wl-copy"):
        sp.run(["wl-copy", "--paste-once", "--type", "text/plain;charset=utf-8"], env=session,
               input="Blå\n".encode() + b"x" * 20000, check=True, timeout=3)
        check(["--dmenu"], ["x", "-M", "ctrl", "av", "-m", "ctrl", *enter],
              "Blåbär\n".encode(), data="Orange\nBlåbär\n".encode())
    next_row = ["-M", "ctrl", "n", "-m", "ctrl"]
    prev_row = ["-M", "ctrl", "p", "-m", "ctrl"]
    check(["--dmenu"], [*next_row, *next_row, *prev_row, *enter],
          b"Beta\n", data=b"Alpha\nBeta\nGamma\n")
    check([], None, status=1)
    check([], cancel, status=1)
    root = Path(runtime)
    apps = root / "applications"
    apps.mkdir()
    target = root / "launched app"
    (apps / "sample.desktop").write_text(
        f'[Desktop Entry]\nType=Application\nName=Sample\nKeywords=fruit;\nExec=/usr/bin/touch "{target}" %U\n')
    (apps / "hidden.desktop").write_text(
        '[Desktop Entry]\nType=Application\nName=Fruit\nNoDisplay=true\nExec=/usr/bin/false\n')
    (apps / "alpha.desktop").write_text(
        '[Desktop Entry]\nType=Application\nName=Alpha\nIcon=lunch-missing-fixture\nExec=/usr/bin/true\n')
    isolated = dict(XDG_DATA_HOME=runtime, XDG_DATA_DIRS=runtime,
                    DBUS_SESSION_BUS_ADDRESS="unix:path=/nonexistent")
    history = root / "state/lunch/usage.json"
    assert not history.exists()
    # Launch an absolute Exec with no gio command on PATH.
    check([], ["fruit", *enter], PATH=runtime, **isolated)
    wait_for_file(target)
    check([], enter, **isolated)
    stats = json.loads(history.read_text())
    assert list(stats) == ["sample.desktop"] and stats["sample.desktop"]["score"] > 1.9
    previous = history.read_bytes()
    # An invalid working directory makes the launch fail after discovery.
    (apps / "broken.desktop").write_text(
        f'[Desktop Entry]\nType=Application\nName=Broken\nExec=/usr/bin/true\nPath={root}/missing\n')
    check([], ["broken", *enter], status=2, **isolated)
    assert history.read_bytes() == previous

    # Lower-priority copies must not override a user desktop entry.
    system = root / "system"
    (system / "applications").mkdir(parents=True)
    (system / "applications/sample.desktop").write_text(
        '[Desktop Entry]\nType=Application\nName=Sample\nExec=/usr/bin/false\n')
    isolated["XDG_DATA_DIRS"] = str(system)
    isolated["XDG_STATE_HOME"] = str(root / "activation-state")
    target.unlink()
    check([], ["sample", *enter], **isolated)
    wait_for_file(target)

    # Let GIO choose a terminal on an isolated PATH.
    terminal = root / "xterm"
    terminal.write_text('#!/bin/sh\n/usr/bin/grep ^THP_enabled: /proc/self/status > "$XDG_DATA_HOME/pages"\nprintf "%s\\n" "$@" > "$XDG_DATA_HOME/terminal-args"\n')
    terminal.chmod(0o700)
    (apps / "console.desktop").write_text(
        '[Desktop Entry]\nType=Application\nName=Console\nTerminal=true\nExec=/usr/bin/true example\n')
    check([], ["console", *enter], PATH=runtime, **isolated)
    wait_for_file(root / "terminal-args")
    policy = [line for line in Path("/proc/self/status").read_text().splitlines()
              if line.startswith("THP_enabled:")]
    assert (root / "pages").read_text().splitlines() == policy
    assert (root / "terminal-args").read_text().splitlines()[-2:] == ["/usr/bin/true", "example"]

    if shutil.which("dbus-daemon") and shutil.which("dbus-test-tool"):
        # A private bus activates the service only if GIO uses D-Bus.
        service = "org.example.LunchFixture"
        services = root / "dbus-1/services"
        services.mkdir(parents=True)
        echo = root / "echo-service"
        echo.write_text(f"#!/bin/sh\ntouch {root}/activated\nexec dbus-test-tool echo --name={service}\n")
        echo.chmod(0o700)
        (services / f"{service}.service").write_text(
            f"[D-BUS Service]\nName={service}\nExec={echo}\n")
        (apps / f"{service}.desktop").write_text(
            "[Desktop Entry]\nType=Application\nName=BusFixture\nDBusActivatable=true\nExec=/usr/bin/false\n")
        with sp.Popen(["dbus-daemon", "--session", "--nofork", "--print-address=1"],
                      env=dict(session, **isolated), stdout=sp.PIPE, text=True) as bus:
            try:
                address = bus.stdout.readline().strip()
                assert address
                check([], ["busfixture", *enter], **dict(isolated, DBUS_SESSION_BUS_ADDRESS=address))
                wait_for_file(root / "activated")
            finally:
                bus.terminate()
    del isolated["XDG_STATE_HOME"]

    # No real power commands or user configuration in the test session.
    (root / "lunch").mkdir(exist_ok=True)
    config_path = root / "lunch/config.yaml"
    for invalid, message in (("layout: {rows: 0}", "layout.rows"),
                             ("icon_theme: /tmp", "icon_theme"),
                             ('theme: {accent: "#GGGGGG"}', "line 1")):
        config_path.write_text(invalid)
        result = sp.run([launcher, "--dmenu"], input=b"", env=session, stderr=sp.PIPE, timeout=3)
        assert result.returncode == 2 and str(config_path) in result.stderr.decode() and message in result.stderr.decode()
    # Send the first key on buffer commit, without waiting for presentation.
    config_path.write_text("compact: true\nicons: false\n")
    check([], ["a", *enter], event="C", **dict(isolated, XDG_STATE_HOME=str(root / "early")))
    assert list(json.loads((root / "early/lunch/usage.json").read_text())) == ["alpha.desktop"]
    config_path.write_text("layout: {width: 320, padding: 32, rows: 16, radius: 24}\n")
    check([], [*down, *cancel], status=1, **isolated)
    long_label = b"a" * 1023 + "🍇".encode()
    check(["--dmenu"], enter, long_label + b"\n", data=long_label)
    power = {"lock": ["swaylock"], "reboot": ["reboot"], "shutdown": ["poweroff"],
             "logout": ["niri", "msg", "action", "quit"]}
    for family in (".System", "Lunch Missing Font 4729", "DejaVu Sans"):
        config_path.write_text(f"font: {family}\n")
        check(["--dmenu"], enter, b"First\n", data=b"First\n")
    original = 'compact: true\nbackground: {list: {style: Violet}}\ntheme:\n  background: "#eeeeee"\npower:\n' + "".join(
        f"  {key}: {json.dumps(args)}\n" for key, args in power.items())
    (root / "lunch/themes.yaml").write_text('- name: Ocean\n  background: "#123456"\n')
    config_path.write_text("layout: {width: 320, rows: 2, padding: 6, radius: 0}\n")
    check(["--dmenu"], ["-k", "Page_Down", *enter], b"Three\n",
          data=b"One\nTwo\nThree\nFour\n")
    config_path.write_text(original)
    check([], [*enter, "alpha", *select_all, "-k", "BackSpace", *enter, *cancel],
          status=1, **isolated)
    check(["--dmenu"], enter, b"First\n", data=b"First\nSecond\n")
    saved = root / "state/lunch/theme.yaml"
    themes = ["change theme", *enter]
    check([], [*themes, *down, *cancel, *cancel], status=1, **isolated)
    assert not saved.exists()
    check([], [*themes, "pine", *enter], **isolated)
    assert saved.read_text().splitlines()[-1] == "selected: Pine"
    check([], [*themes, *down, *cancel, *enter, *enter], **isolated)
    assert saved.read_text().splitlines()[-1] == "selected: Pine"
    check([], [*themes, "ocean", *enter], **isolated)
    assert saved.read_text().splitlines()[-1] == "selected: Ocean"
    check([], [*themes, "configured", *enter], **isolated)
    assert saved.read_text().splitlines()[-1] == "selected: Configured"
    assert config_path.read_text() == original
    for cmd in ("swaylock", "poweroff", "reboot", "niri", "systemctl"):
        script = root / cmd
        script.write_text('#!/bin/sh\nprintf "%s\\n" "${0##*/}" "$@"\n')
        script.chmod(0o700)
    check(["power"], None, status=1, PATH=runtime)
    for query, args in power.items():
        action = ("\n".join(args) + "\n").encode()
        keys = [query, *enter]
        if query != "lock":
            check(["power"], keys + enter, status=1, PATH=runtime)
            keys += down + enter
        check(["power"], keys, action, PATH=runtime)
    # Installed session tools must not enable unconfigured actions.
    config_path.write_text("{}\n")
    env = dict(PATH=runtime, NIRI_SOCKET="test")
    for query in ("lock", "logout"):
        check(["power"], [query, *enter, *down, *enter, *cancel], status=1, **env)
    for query, arg in (("shutdown", "poweroff"), ("reboot", "reboot")):
        check(["power"], [query, *enter, *down, *enter],
              f"systemctl\n{arg}\n".encode(), **env)
    config_path.write_text("power:\n  reboot: []\n")
    check(["power"], ["reboot", *enter, *down, *enter, *cancel], status=1, **env)
    assert history.read_bytes() == previous
    config_path.write_text(original)
    check([], [*next_row, *enter], **isolated)
    assert list(json.loads(history.read_text())) == ["sample.desktop"]
    # At 125% the default panel starts at (172, 52). Row centers are
    # 154 and 202. Only send pointer events to this private display.
    import pointer
    config_path.write_text("{}\n")
    with pointer.connect(root / session["WAYLAND_DISPLAY"]) as sock:
        mouse = pointer.Pointer(sock)
        rows = b"One\nTwo\nThree\n"

        def finish():
            time.sleep(.04)
            sp.run(["wtype", *enter], env=session, check=True, timeout=3)

        def click_row(index):
            mouse.move(500, 154 + 48 * index)
            mouse.click()

        def click_second():
            click_row(1)

        def type_keys(*keys):
            sp.run(["wtype", *keys], env=session, check=True, timeout=3)
            time.sleep(.06)

        def open_theme():
            type_keys("change theme")
            click_row(0)
            time.sleep(.06)

        def save_theme():
            open_theme()
            click_row(2)

        def cancel_theme():
            open_theme()
            mouse.move(500, 250)
            time.sleep(.04)
            type_keys(*cancel)
            click_row(0)  # restored search still contains Change Theme
            time.sleep(.06)
            outside()

        def confirm_power(index):
            click_row(index)
            time.sleep(.5)
            click_second()

        def cancel_power():
            click_second()
            time.sleep(.06)
            click_row(0)

        def hover_power():
            click_second()
            time.sleep(.5)
            hover_second()

        def one_row_power():
            # The two-row surface is centered vertically at y=288.
            mouse.move(500, 298)
            mouse.click()
            time.sleep(.5)
            mouse.move(500, 346)
            mouse.click()

        def hover_second():
            mouse.move(500, 154)
            mouse.move(500, 202)
            finish()

        def wheel():
            mouse.move(500, 90)
            mouse.down()
            finish()

        def outside():
            mouse.move(20, 20)
            mouse.click()

        def ignored_click():
            click_second()
            finish()

        check(["--dmenu"], ignored_click, b"One\n", data=rows)
        config_path.write_text("mouse: true\n")
        for action in (click_second, hover_second):
            check(["--dmenu"], action, b"Two\n", data=rows)
        check(["--dmenu"], wheel, b"One\n", data=rows)
        check(["--dmenu"], outside, status=1, data=rows)

        def double_click():
            click_second()
            time.sleep(.1)
            mouse.click()
            finish()

        # The second row is Shutdown in the menu and in its confirmation.
        config_path.write_text("mouse: true\n" + original)
        check([], cancel_theme, status=1, **isolated)
        assert saved.read_text().splitlines()[-1] == "selected: Configured"
        check([], save_theme, **isolated)
        assert saved.read_text().splitlines()[-1] == "selected: Midnight"
        check(["power"], double_click, status=1, PATH=runtime)
        check(["power"], cancel_power, status=1, PATH=runtime)
        check(["power"], hover_power, status=1, PATH=runtime)
        for row, name in enumerate(("lock", "shutdown", "reboot", "logout")):
            args = power[name]
            action = ("\n".join(args) + "\n").encode()
            check(["power"], lambda: confirm_power(row) if row else click_row(0),
                  action, PATH=runtime)
        config_path.write_text("mouse: true\nlayout: {rows: 1}\n")
        check(["power"], one_row_power, b"systemctl\npoweroff\n", PATH=runtime)
        config_path.write_text("mouse: true\n")
        target.unlink()
        check([], lambda: click_row(0), **isolated)
        wait_for_file(target)
    print("Picker, mouse, compact mode, toggle, ranking, application, theme and stubbed power checks passed")


def run():
    repeat = int(sys.argv[1]) if len(sys.argv) > 1 else 100
    if repeat < 1:
        raise ValueError("use a positive run count")
    rng = random.Random(5)
    fields = ["rows", "name", "mode", "start", "commit", *[f"key{i}" for i in range(4)],
              *[f"draw{i}" for i in range(4)], "pss", "filtered", "peak", "ticks", "redraw"]
    target = out / ("lunch.csv" if repeat >= 100 else "lunch-trial.csv")
    partial = target.with_suffix(".partial.csv")
    with partial.open("w") as f:
        writer = csv.DictWriter(f, fieldnames=fields)
        writer.writeheader()
        for size in (1000, 100, 10000):
            with tempfile.TemporaryFile() as fixture:
                sp.run(["just", "fixture", str(size)], stdout=fixture, check=True)
                phases = [("warmup", 2), ("time", repeat), ("memory", 10)]
                if size == 1000 and repeat >= 100:
                    phases.append(("idle", 1))
                if repeat == 1:
                    phases = [("debug", 1)]
                for mode, count in phases:
                    for _ in range(count):
                        for name in rng.sample(list(commands), len(commands)):
                            time.sleep(rng.random() * .017)
                            result = sample(name, fixture, mode)
                            writer.writerow(dict(rows=size, name=name, mode=mode, **result))
                        f.flush()
                    print(size, mode, "done", flush=True)
    partial.replace(target)
    if repeat > 1:
        sp.run([sys.executable, out.parent / "report.py", target], check=True)


with tempfile.TemporaryDirectory() as runtime:
    session = dict(os.environ, XDG_RUNTIME_DIR=runtime, WLR_BACKENDS="headless",
                   WLR_RENDERER="pixman", WLR_LIBINPUT_NO_DEVICES="1")
    for var in ["WAYLAND_DISPLAY", "WAYLAND_SOCKET", "SWAYSOCK", "DISPLAY", "GODEBUG"]:
        session.pop(var, None)
    config = Path(runtime) / "config"
    scale = "1.25" if sys.argv[1:] == ["smoke"] else "1"
    config.write_text(f"swaybg_command -\nxwayland disable\noutput HEADLESS-1 mode 1280x720@60Hz scale {scale}\n")
    # Use an unprivileged copy so tracing needs no file capabilities.
    binary = shutil.copy(shutil.which("sway"), runtime)
    sway = sp.Popen([binary, "-c", config], env=dict(session, LD_PRELOAD=str(out / "trace.so")),
                    stdout=sp.PIPE, bufsize=0)
    try:
        for _ in range(100):
            sockets = [p for p in Path(runtime).glob("wayland-*") if p.is_socket()]
            if sockets:
                break
            time.sleep(.02)
        else:
            raise RuntimeError("no private display")
        session["WAYLAND_DISPLAY"] = sockets[0].name
        # Keep keyboard capability advertised between input sequences.
        holder = sp.Popen(["wtype", "-s", "1800000", "-k", "Escape"], env=session)
        try:
            time.sleep(.1)
            if sys.argv[1:] == ["apps"]:
                compare_apps()
            elif sys.argv[1:] == ["smoke"]:
                smoke()
            else:
                run()
        finally:
            holder.terminate()
            holder.wait()
    finally:
        sway.terminate()
        sway.wait()
