"""Check the mac32 v0.1 guest libraries and prepare an isolated local layout."""
import hashlib
import os
import plistlib
import sys
from pathlib import Path
from zipfile import ZipFile

ROOT = Path(__file__).resolve().parent
MAC = ROOT / "mac32"
DIGEST = "66c3205ad100d76ee4db5fb1cc69ffe910bcd5a384bb0a3cab3ebeef05af3ef2"
LIBS = {
    "extest.dylib": "ddb2bab13ed3b6580a7afa7572dca8f0abc22fe0df61c172b3522f2bbaba6a00",
    "libmac32cxx.dylib": "4d51d40fd2bd6c3427d0ac17be8092a40309c86c1b2b0f8739d5d82b14c0e15f",
    "libmac32cxx2.dylib": "a84a1adb5651d69d7ed71ed107f6f0f12c9a79ce412c4e39e737e8149f422326",
    "libmac32ios.dylib": "39c09177251f4356739a86796ca878ca7ffbea06e2ba18f3b2b7719f6901c11d",
    "libmac32rt.dylib": "edc813d83bf7f5dde3e406cf5d8f3e7e8eecf01d8a678ef2849dd04b5d78c133",
    "selftest.dylib": "d52202e16224de6293f735de953964d04da3a41cde99332d3b0e8ca3c84bf243"
}

def check(condition, message):
    if not condition:
        raise SystemExit(message)

def mkdir(folder):
    check(not folder.is_symlink(), f"Refusing linked output directory {folder}")
    folder.mkdir(exist_ok=True)
    check(folder.is_dir(), f"Not a directory: {folder}")

def install(path, content, mode):
    check(not path.is_symlink(), f"Refusing linked file {path}")
    if path.exists():
        check(path.is_file() and path.read_bytes() == content, f"Unexpected existing file {path}")
    else:
        with path.open("xb") as output:
            output.write(content)
        path.chmod(mode)

def ensure_link(path, target):
    if os.path.lexists(path):
        check(path.is_symlink() and os.readlink(path) == target, f"Cannot use {path}")
    else:
        path.symlink_to(target)

def bundle(path, name, ident, agent):
    for folder in [path, path/"Contents", path/"Contents/MacOS"]:
        mkdir(folder)
    info = dict(CFBundleIdentifier=ident, CFBundleExecutable=name, CFBundleName=name,
                CFBundlePackageType="APPL", CFBundleShortVersionString="1.5",
                CFBundleVersion="15", LSUIElement=agent)
    install(path/"Contents/Info.plist", plistlib.dumps(info), 0o644)

def main():
    check(len(sys.argv) <= 2, "Usage: python3 -B prepare.py [path/to/mac32-0.1-macos.zip]")
    check(MAC.is_dir() and not MAC.is_symlink(), "Missing mac32 source directory")
    guest = MAC / "guest"
    archive = {}
    if len(sys.argv) == 2:
        source = Path(sys.argv[1]).expanduser()
        check(source.is_file(), "Supply a local mac32 v0.1 archive")
        check(hashlib.sha256(source.read_bytes()).hexdigest() == DIGEST, "Archive SHA-256 mismatch")
        with ZipFile(source) as z:
            archive = {n: z.read("mac32-0.1/Mac32.app/Contents/MacOS/guest/" + n) for n in LIBS}
    mkdir(guest)
    for name, expected in LIBS.items():
        f = guest / name
        if archive:
            check(hashlib.sha256(archive[name]).hexdigest() == expected, name)
            install(f, archive[name], 0o755)
        check(f.is_file() and not f.is_symlink() and hashlib.sha256(f.read_bytes()).hexdigest() == expected,
              "Need verified guest library " + name + ". Run prepare.py with the upstream ZIP.")
    for folder in [ROOT/"home", ROOT/"isolated-test", MAC/"build"]:
        mkdir(folder)
    bundle(MAC/"Mac32.app", "mac32", "org.themoviesmac.host", False)
    bundle(ROOT/"The Movies.app", "The Movies", "org.themoviesmac.launcher", True)
    ensure_link(MAC/"mac32", "Mac32.app/Contents/MacOS/mac32")
    ensure_link(ROOT/"isolated-test/data", "/Volumes/MoviesData/data")
    print("Verified six guest libraries. Ready to build.")

if __name__ == "__main__":
    main()
