"""Assemble a GitHub draft in CI, then verify and sign its contents locally."""
import argparse
import hashlib
import json
import os
from pathlib import Path
import shutil

from package import build, pack, read_archive

targets = ["windows-x86_64", "windows-arm64", "linux-x86_64", "linux-arm64"]


def checksum(file):
    return hashlib.sha256(file.read_bytes()).hexdigest()


def reuse_inputs(previous, source, public, serial):
    """Reconstruct inputs from a signed release, discarding the old resources."""
    from cryptography.hazmat.primitives.asymmetric.ed25519 import Ed25519PublicKey
    raw = (previous/"manifest.json").read_bytes()
    Ed25519PublicKey.from_public_bytes(bytes.fromhex(public)).verify(
        (previous/"manifest.json.sig").read_bytes(), raw)
    old = json.loads(raw)
    if old["schema"] != 2 or old["serial"] >= serial:
        raise ValueError("Expected an earlier schema 2 release")
    inputs = []
    for target in targets:
        win = target.startswith("windows")
        label = target.replace("x86_64", "x64")
        archive = previous/("qla-"+label+(".zip" if win else ".tar.gz"))
        manual = read_archive(archive)
        launcher = previous/("qla-launcher-"+label+(".exe" if win else ""))
        parts = old["platforms"][target]
        verified = {}
        for component in ("engine", "vm", "renderers", "dependencies", "launcher"):
            for name, info in parts[component]["files"].items():
                data = launcher.read_bytes() if component=="launcher" else manual[name]
                if hashlib.sha256(data).hexdigest() != info["sha256"]:
                    raise ValueError("Invalid previous file: "+name)
                if component!="launcher":
                    verified[name] = data
        for extra in ("COPYING.txt", "README.txt", "q3a/Copy pak0-pak8 here.txt"):
            if extra in manual:
                verified[extra] = manual[extra]
        path = source/f"verified-{target}.zip"
        path.write_bytes(pack(verified))
        inputs.append((target,path,launcher))
    return inputs


def prepare(source, out, version, serial, repo, previous=None):
    inputs = []
    for target in targets:
        win = target.startswith("windows")
        archive = source / ("qla-" + version + "-" + target + (".zip" if win else ".tar.gz"))
        launcher = source / ("qla-launcher-" + target + (".exe" if win else ""))
        inputs.append((target, archive, launcher))
    if previous:
        inputs = reuse_inputs(previous, source, os.environ["QLA_PUBLIC_KEY"], serial)
    # Use one checkout for the shared PK3, independent of OS checkout line endings.
    content = Path(__file__).resolve().parents[2]/"content"/"pak01"
    resources = out.parent/"shared.pk3"
    resources.write_bytes(pack({p.relative_to(content).as_posix():p.read_bytes()
                                for p in content.rglob("*") if p.is_file()}))
    manifest = build(version, serial, inputs, out, None, resources, reuse_vm=bool(previous))
    if previous:
        old = json.loads((previous/"manifest.json").read_bytes())
        for target in targets:
            for part in ("engine", "vm", "renderers", "dependencies", "launcher"):
                if old["platforms"][target][part]["files"] != manifest["platforms"][target][part]["files"]:
                    raise ValueError("Resource-only release changed "+part)
    for arch in ("x86_64", "arm64"):
        shutil.copyfile(source/f"qla-{version}-macos-{arch}.zip",
                        out/f"qla-macos-{arch.replace('x86_64', 'x64')}.zip")
    prefix = f"https://github.com/{repo}/releases/download/v{version}/"

    def link(label, name):
        if not (out/name).is_file():
            raise ValueError(name)
        return f"[{label}]({prefix}{name})"

    # Pin artwork to the build commit so it also resolves before the tag exists.
    revision = os.getenv("GITHUB_SHA") or f"v{version}"
    artwork = f"https://raw.githubusercontent.com/{repo}/{revision}/docs/release"

    def button(image, label, name, width):
        if not (out/name).is_file() or not (Path(__file__).resolve().parents[2]/"docs/release"/image).is_file():
            raise ValueError(f"Missing download or artwork for {name}")
        return (f'<a href="{prefix}{name}">'
                f'<img src="{artwork}/{image}" width="{width}" alt="{label}"></a>')

    notes = ['<p align="center">',
             button("launcher.svg", "Download Quake Live Arena Launcher · Windows x64 ZIP", "qla-launcher-win64.zip", 374),
             '<br>Automatic installation and updates for Windows x64.',
             '</p>', '', '## Manual downloads', '', '<table>']
    for system, title, ext in [("windows","Windows","zip"), ("linux","Linux","tar.gz"), ("macos","macOS","zip")]:
        buttons = [button(f"{arch}.svg", f"{title} {label} · {ext}", f"qla-{system}-{arch}.{ext}", 94)
                   for arch, label in [("x64","x64"), ("arm64","ARM64")]]
        notes.append(f'<tr><th align="left">{title}</th><td>{" &nbsp; ".join(buttons)}</td></tr>')
    notes += ["</table>", "", "<details>", "<summary>Individual components</summary>", "",
              link("Shared resources · pak01.pk3", "pak01.pk3"), "",
              "| Platform | Architecture | Downloads |", "|---|---|---|"]
    for target, parts in manifest["platforms"].items():
        system, arch = target.split("-")
        links = [link(label, parts[name]["asset"]) for name, label in
                 [("engine","Engine"), ("vm","VM"), ("renderers","Renderers"),
                  ("dependencies","SDL3"), ("launcher","Launcher")]]
        notes.append(f"| {system.title()} | {'x64' if arch=='x86_64' else 'ARM64'} | {' · '.join(links)} |")
    notes += ["", "</details>", "", f"[SHA-256 checksums]({prefix}SHA256SUMS.txt)", ""]
    (out.parent/"release-notes.md").write_text("\n".join(notes), encoding="utf8")


def sign_prepared(version, folder, public, unlock):
    folder = Path(folder).resolve(strict=True)
    names = {p.name for p in folder.iterdir()} - {"manifest.json.sig", "SHA256SUMS.txt"}
    checks = "".join(f"{checksum(folder / name)}  {name}\n" for name in sorted(names))
    return finalize(version, folder, public, hashlib.sha256(checks.encode()).hexdigest(), unlock)


def finalize(version, folder, public, digest, unlock):
    folder = folder.resolve(strict=True)
    if any(not p.is_file() or p.is_symlink() for p in folder.iterdir()):
        raise ValueError("Select the extracted draft folder containing only release files")
    names = {p.name for p in folder.iterdir()} - {"manifest.json.sig", "SHA256SUMS.txt"}
    checks = "".join(f"{checksum(folder/n)}  {n}\n" for n in sorted(names))
    if hashlib.sha256(checks.encode()).hexdigest() != digest:
        raise ValueError("Draft differs from reviewed CI output")
    raw = (folder/"manifest.json").read_bytes()
    manifest = json.loads(raw)
    if manifest["version"] != version or manifest["schema"] != 2 or set(manifest["platforms"]) != set(targets):
        raise ValueError("Unexpected release")
    expected = {"manifest.json", "qla-launcher-win64.zip", "qla-macos-x64.zip", "qla-macos-arm64.zip"}
    for target, parts in manifest["platforms"].items():
        if set(parts) != {"engine","renderers","dependencies","vm","launcher","assets"}:
            raise ValueError("Incomplete release")
        label = target.replace("x86_64", "x64")
        name = "qla-"+label+(".zip" if target.startswith("windows") else ".tar.gz")
        expected.add(name)
        manual = read_archive(folder/name)
        if set(manual) - {"COPYING.txt","README.txt","q3a/Copy pak0-pak8 here.txt"} != {
                n for part, item in parts.items() if part != "launcher" for n in item["files"]}:
            raise ValueError(name)
        for part, item in parts.items():
            asset = item["asset"]
            if asset not in names or Path(asset).name != asset or checksum(folder/asset) != item["sha256"]:
                raise ValueError(asset)
            if part == "launcher" and public.encode() not in (folder/asset).read_bytes():
                raise ValueError("Wrong public key embedded in "+asset)
            expected.add(asset)
            for path, meta in item["files"].items():
                data = (folder/asset).read_bytes() if part == "launcher" else manual[path]
                if hashlib.sha256(data).hexdigest() != meta["sha256"]:
                    raise ValueError(path)
    win = manifest["platforms"]["windows-x86_64"]["launcher"]["asset"]
    if read_archive(folder/"qla-launcher-win64.zip") != {"qla-launcher.exe": (folder/win).read_bytes()}:
        raise ValueError("Launcher ZIP mismatch")
    if names != expected:
        raise ValueError("Unexpected draft assets")
    key = unlock()
    if key.public_key().public_bytes_raw().hex() != public:
        raise ValueError("Signing key does not match the release public key")
    signature = key.sign(raw)
    key.public_key().verify(signature,raw)
    sig = folder/"manifest.json.sig"
    sums = folder/"SHA256SUMS.txt"
    if sig.exists() or sums.exists():
        raise ValueError("Signature or checksums already exist. Use a fresh draft folder.")
    with sig.open("xb") as file:
        file.write(signature)
    with sums.open("x", encoding="ascii", newline="\n") as file:
        file.write(checks+f"{checksum(sig)}  {sig.name}\n")
    return sig, sums


if __name__ == "__main__":
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--version", required=True)
    parser.add_argument("--repo", required=True)
    sub = parser.add_subparsers(dest="action", required=True)
    ci = sub.add_parser("prepare")
    ci.add_argument("--previous", type=Path)
    ci.add_argument("--source", type=Path, required=True)
    ci.add_argument("--out", type=Path, required=True)
    ci.add_argument("--serial", type=int, required=True)
    args = parser.parse_args()
    prepare(args.source, args.out, args.version, args.serial, args.repo, args.previous)
