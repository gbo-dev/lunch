"""Build one Linux release archive on the target architecture."""
import hashlib
import json
import os
from pathlib import Path
import re
import shutil
import subprocess as sp
import sys
import tempfile
import xml.etree.ElementTree as ET

ROOT = Path(__file__).resolve().parents[2]
DIST = ROOT / "dist"
RESVG = "0.51.0"
SOURCE_SHA256 = "234bf9455fd378575d82e378cd776d3c08b9e9acf7e21f941c79ad2e069eec49"


def output(*args, cwd=ROOT):
    return sp.check_output(args, cwd=cwd, text=True).strip()


def source(work):
    cache = DIST / ".cache"
    cache.mkdir(exist_ok=True)
    archive = cache / f"resvg-{RESVG}.tar.xz"
    if not archive.exists():
        url = f"https://github.com/linebender/resvg/releases/download/v{RESVG}/{archive.name}"
        sp.run(["curl", "-fsSL", url, "-o", work / archive.name], check=True)
        (work / archive.name).replace(archive)
    if hashlib.sha256(archive.read_bytes()).hexdigest() != SOURCE_SHA256:
        sys.exit(f"Unexpected resvg archive checksum: {archive}")
    src = work / "resvg"
    src.mkdir()
    sp.run(["tar", "-xf", archive, "--strip-components=1", "-C", src], check=True)
    return src


def source_notices(folder, out):
    # Some notices (including NeuQuant in color_quant) only appear in source.
    notices = set()
    for path in folder.rglob("*.rs"):
        text = path.read_text()
        for block in re.findall(r"/\*.*?\*/|(?:^\s*//[^\n]*\n)+", text, re.S | re.M):
            if re.search(r"copyright\s+(?:\(c\)|©|\d)", block, re.I):
                notices.add(block.strip())
    if notices:
        (out / "source-notices.txt").write_text("\n\n".join(sorted(notices)) + "\n")


def rust_notices(src, target, dest):
    tree = output("cargo", "tree", "--frozen", "-p", "resvg-capi", "--target", target,
                  "-e", "normal,build", "--prefix", "none", "--format", "{p}", cwd=src)
    names = {" ".join(line.split()[:2]) for line in tree.splitlines()}
    packages = json.loads(output("cargo", "metadata", "--frozen", "--format-version", "1",
                                 cwd=src))["packages"]
    selected = {f"{p['name']} v{p['version']}": p for p in packages}
    inventory = "".join(f"{key}  {selected[key]['license']}\n" for key in sorted(names))
    if inventory != Path(__file__).with_name("crates.txt").read_text():
        sys.exit("Rust dependencies changed. Review licenses before updating crates.txt.")
    (dest / "crates.txt").write_text(inventory)
    for key in names:
        pkg = selected[key]
        folder = Path(pkg["manifest_path"]).parent
        files = [p for p in folder.iterdir() if p.is_file() and
                 p.name.upper().startswith(("LICENSE", "COPYING", "NOTICE", "COPYRIGHT", "AUTHORS"))]
        if not any(p.name.upper().startswith(("LICENSE", "COPYING")) for p in files):
            sys.exit(f"Missing license for {key}")
        out = dest / "crates" / f"{pkg['name']}-{pkg['version']}"
        out.mkdir(parents=True)
        source_notices(folder, out)
        for file in files:
            shutil.copyfile(file, out / file.name)
    shutil.copyfile(src / "AUTHORS", dest / "resvg-authors.txt")
    rust = Path(output("rustc", "--print", "sysroot")) / "share/doc/rust"
    shutil.copyfile(rust / "COPYRIGHT-library.html", dest / "COPYRIGHT-library.html")
    shutil.copytree(rust / "licenses", dest / "licenses")
    for license_id in ("MIT", "Apache-2.0", "Unicode-3.0"):
        if not (dest / "licenses" / (license_id + ".txt")).is_file():
            sys.exit(f"Missing Rust license text for {license_id}")


def notices(src, target, dest):
    dest.mkdir(parents=True)
    rust_notices(src, target, dest)
    go_license = Path(output("go", "env", "GOROOT")) / "LICENSE"
    if not go_license.exists():
        go_license = Path("/usr/share/licenses/go/LICENSE")
    shutil.copyfile(go_license, dest / "Go-LICENSE")
    modules = output("go", "list", "-deps", "-f",
                     "{{with .Module}}{{if not .Main}}{{.Path}} {{.Version}}{{end}}{{end}}",
                     "./cmd/lunch").splitlines()
    if set(filter(None, modules)) != {"go.yaml.in/yaml/v3 v3.0.5"}:
        sys.exit("Go dependencies changed. Review third-party notices.")
    yaml = Path(output("go", "list", "-f", "{{.Dir}}", "go.yaml.in/yaml/v3"))
    for name in ("NOTICE", "LICENSE"):
        shutil.copyfile(yaml / name, dest / f"go-yaml-{name}")
    shutil.copyfile(Path(__file__).with_name("LGPL-2.1.txt"), dest / "LGPL-2.1.txt")
    core = Path(output("pkg-config", "--variable=pkgdatadir", "wayland-scanner")) / "wayland.xml"
    protocols = Path(output("pkg-config", "--variable=pkgdatadir", "wayland-protocols"))
    for xml in [core, ROOT / "bench/layer.xml", protocols / "stable/xdg-shell/xdg-shell.xml",
                protocols / "stable/viewporter/viewporter.xml",
                protocols / "staging/fractional-scale/fractional-scale-v1.xml"]:
        notice = ET.parse(xml).findtext("copyright")
        if not notice:
            sys.exit(f"Missing protocol notice in {xml}")
        (dest / f"{xml.stem}.txt").write_text(notice.strip() + "\n")


def package(version):
    version = "v" + version.removeprefix("v")
    if not re.fullmatch(r"v[0-9]+\.[0-9]+\.[0-9]+(?:-[a-zA-Z0-9.-]+)?", version):
        sys.exit("Expected a version like v0.1.0 or v0.1.0-rc.1")
    arch = output("go", "env", "GOHOSTARCH")
    target = {"amd64": "x86_64", "arm64": "aarch64"}[arch] + "-unknown-linux-gnu"
    name = f"lunch-{version}-linux-{arch}"
    DIST.mkdir(exist_ok=True)
    with tempfile.TemporaryDirectory(dir=DIST) as temp:
        work = Path(temp)
        src = source(work)
        stage = work / name
        notices(src, target, stage / "notices")
        shutil.copyfile(ROOT / "LICENSE", stage / "LICENSE")
        shutil.copyfile(ROOT / "THIRD_PARTY_NOTICES", stage / "THIRD_PARTY_NOTICES")
        sp.run(["cargo", "build", "--frozen", "--release", "--target", target,
                "--target-dir", work / "target", "-p", "resvg-capi"], cwd=src, check=True)
        # Expose only the archive to -lresvg, even if a shared copy exists on the host.
        shutil.copyfile(work / "target" / target / "release/libresvg.a", work / "libresvg.a")
        shutil.copyfile(src / "crates/c-api/resvg.h", src / "resvg.h")
        env = dict(os.environ, GOOS="linux", GOARCH=arch, CGO_ENABLED="1",
                   CGO_CFLAGS=f'-O2 "-I{work}"', CGO_LDFLAGS=f'"-L{work}" -ldl -lpthread')
        sp.run(["go", "test", "./..."], env=env, cwd=ROOT, check=True)
        binary = stage / "lunch"
        sp.run(["go", "build", "-trimpath", "-ldflags=-s -w", "-o", binary, "./cmd/lunch"],
               env=env, cwd=ROOT, check=True)
        if "libresvg.so" in output("readelf", "-d", binary):
            sys.exit("Unexpected dynamic resvg dependency")
        sp.run([binary, "--help"], check=True)
        archive = name + ".tar.gz"
        sp.run(["tar", "-czf", archive, name], cwd=work, check=True)
        checksum = archive + ".sha256"
        (work / checksum).write_text(output("sha256sum", archive, cwd=work) + "\n")
        for file in (archive, checksum):
            (work / file).replace(DIST / file)
            print(DIST / file)


if __name__ == "__main__":
    package(sys.argv[1])
