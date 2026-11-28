"""Package only the files needed by the HoloCubic application release."""

from hashlib import sha256
from pathlib import Path
import re
from zipfile import ZIP_DEFLATED, ZipFile, ZipInfo


ROOT = Path(__file__).resolve().parents[1]
APP = ROOT / "device/pool"
OUTPUT = ROOT / "release"
PROGRAM = """
app.info clock.lua conch_auto.lua conch_gpt_api.lua conch_storage.lua conch-ack.wav
labels.lua lan.lua main.lua main.png voice.lua wake.bin wake.lua xiaozhi.lua
licenses/FONT-LICENSE.txt licenses/POPUP-FONT-LICENSE.txt licenses/QRCODE-LICENSE.txt
mcp/aquarium.lua mcp/local-agent.lua mcp/publish.lua mcp/reference.json
modules/pool.so modules/popup.bin
web/app.js web/catalog.js web/conch.css web/conch.js web/device.png web/food.png
web/index.html web/prop.png web/style.css web/tank-decor.js web/tech-icons.png
""".split()
PROGRAM += [f"web/fish{i:02d}.png" for i in range(1, 29)]
PROGRAM += [f"web/benthic-{species}-{mode}.png" for species in range(2) for mode in range(1, 4)]


def build_zip(name, files):
    target = OUTPUT / name
    staging = target.with_suffix(".zip.tmp")
    try:
        with ZipFile(staging, "w") as archive:
            for path, content in sorted(files.items()):
                entry = ZipInfo(path)
                entry.external_attr = 0o100644 << 16
                archive.writestr(entry, content, compress_type=ZIP_DEFLATED, compresslevel=9)
        with ZipFile(staging) as archive:
            if archive.testzip() is not None:
                raise RuntimeError(f"Archive integrity check failed: {name}")
        staging.replace(target)
    finally:
        staging.unlink(missing_ok=True)
    return target


def main():
    version = re.search(r"(?m)^version\s*=\s*(\d+\.\d+\.\d+)\s*$", (APP / "app.info").read_text("utf-8"))
    if version is None:
        raise ValueError("No application version in app.info")
    version = version.group(1)
    files = {f"pool/{name}": (APP / name).read_bytes() for name in PROGRAM}
    if not files["pool/modules/pool.so"].startswith(b"\x7fELF"):
        raise ValueError("Build the HoloCubic module before packaging")

    OUTPUT.mkdir(exist_ok=True)
    sd = build_zip("LegacyMemoryPool-SD.zip", files)
    release_files = {
        "START-HERE.html": ROOT / "device/release-guide.html",
        "AGENT-DEPLOY.md": ROOT / "docs/AGENT-DEPLOY.md",
        "INSTALL.md": ROOT / "docs/INSTALL.md",
        "LICENSE.txt": ROOT / "LICENSE",
    }
    for name in ("agent_bridge.py", "agent_bridge.html", "xiaozhi-service-1.4.1.patch", "xiaozhi-agent-1.4.1.patch"):
        release_files[f"extras/xiaozhi/{name}"] = ROOT / "device" / name
    files.update({name: path.read_bytes() for name, path in release_files.items()})
    bundle = build_zip(
        f"LegacyMemoryPool-HoloCubic-{version}.zip",
        {f"LegacyMemoryPool-{version}/{name}": data for name, data in files.items()},
    )
    checksums = "".join(f"{sha256(path.read_bytes()).hexdigest()}  {path.name}\n" for path in (bundle, sd))
    (OUTPUT / "SHA256SUMS.txt").write_text(checksums, encoding="ascii", newline="\n")
    print(checksums, end="")


if __name__ == "__main__":
    main()
