"""Exercise draft assembly and signing without network access or production keys."""
import hashlib
import json
from pathlib import Path
import shutil
import tempfile
from unittest.mock import patch

from cryptography.hazmat.primitives.asymmetric.ed25519 import Ed25519PrivateKey
from package import pack, read_archive
from release import prepare, finalize, targets

key = Ed25519PrivateKey.generate()
public = key.public_key().public_bytes_raw().hex()
with tempfile.TemporaryDirectory() as tmp:
    root = Path(tmp)
    out = root/"release"
    for target in targets:
        system, arch = target.split("-")
        windows = system == "windows"
        suffix = ".exe" if windows else "."+arch
        names = ["qla"+suffix, "qla-vulkan"+suffix, "SDL3.dll" if windows else "libSDL3.so.0"]
        names += [r+arch+(".dll" if windows else ".so") for r in ("opengl1","opengl2","vulkan")]
        files = {n:n.encode() for n in names}
        files["baseq3/iobin.pk3"] = pack({"ui":target.encode()})
        files["baseq3/pak01.pk3"] = pack({"test":b"assets"})
        if windows:
            (root/f"qla-1-{target}.zip").write_bytes(pack(files))
        else:
            import tarfile
            import io
            with tarfile.open(root/f"qla-1-{target}.tar.gz","w:gz") as archive:
                for n, data in files.items():
                    info = tarfile.TarInfo(n)
                    info.size = len(data)
                    archive.addfile(info, io.BytesIO(data))
        (root/("qla-launcher-"+target+(".exe" if windows else ""))).write_bytes(public.encode())
        (root/f"qla-1-macos-{arch}.zip").write_bytes(pack({"app":b"app"}))
    prepare(root,out,"1",9,"test/QLA")
    notes = (root/"release-notes.md").read_text(encoding="utf8")
    assert notes.count("<img ") == 7 and notes.count("<tr>") == 3
    assert notes.index("launcher.svg") < notes.index("Manual downloads") < notes.index("<details>")
    assert notes.index("</details>") < notes.index("SHA256SUMS.txt")
    for asset in out.iterdir():
        if asset.name != "manifest.json":
            assert f"/releases/download/v1/{asset.name}" in notes, asset.name
    checks = "".join(f"{hashlib.sha256(p.read_bytes()).hexdigest()}  {p.name}\n"
                     for p in sorted(out.iterdir(),key=lambda p:p.name))
    digest = hashlib.sha256(checks.encode()).hexdigest()
    from signing import create, decrypt, public_hex
    import os
    password = os.urandom(24).hex().encode()
    directory = root/"signing"
    temporary = create(directory,password)
    encrypted = (directory/"private.qla.enc").read_bytes()
    assert public_hex(temporary) == public_hex(decrypt(encrypted,password))
    for payload, secret in [(encrypted,b"wrong"), (encrypted[:-1]+bytes([encrypted[-1]^1]),password)]:
        try:
            decrypt(payload,secret)
            raise AssertionError("Invalid key accepted")
        except ValueError:
            pass
    try:
        finalize("1",out,public,"0"*64,lambda: None)
        raise AssertionError("Wrong digest accepted")
    except ValueError as exc:
        assert "differs" in str(exc)
    copied = root/"signed-by-ci"
    shutil.copytree(out, copied)
    from release import sign_prepared
    ci_sig, ci_sums = sign_prepared("1", copied, public, lambda: key)
    key.public_key().verify(ci_sig.read_bytes(), (copied/"manifest.json").read_bytes())
    assert "manifest.json.sig" in ci_sums.read_text()
    sig, sums = finalize("1",out,public,digest,lambda:key)
    key.public_key().verify(sig.read_bytes(),(out/"manifest.json").read_bytes())
    assert "manifest.json.sig" in sums.read_text()
    for arch in ("x86_64","arm64"):
        shutil.copy(root/f"qla-1-macos-{arch}.zip",root/f"qla-2-macos-{arch}.zip")
    with patch.dict("os.environ",QLA_PUBLIC_KEY=public):
        prepare(root,root/"next","2",10,"test/QLA",out)
        assert json.loads((root/"next/manifest.json").read_bytes())["platforms"]==json.loads((out/"manifest.json").read_bytes())["platforms"]
    print("PASS: verified binary reuse, six manual archives, shared resources, four component sets, draft verification, local signature, encrypted key roundtrip and tamper rejection")
