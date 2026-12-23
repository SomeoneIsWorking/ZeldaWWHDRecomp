"""What the local release builds share: running steps, the pins, and downloads checked and unpacked once."""
import hashlib
from pathlib import Path
import re
import shutil
import subprocess
import sys
import tarfile
import urllib.request

ROOT = Path(__file__).resolve().parents[2]


def run(*command, env=None):
    print("+", " ".join(map(str, command)), flush=True)
    subprocess.run([str(c) for c in command], check=True, cwd=ROOT, env=env)


def pinned(name):
    """An `env:` value of the release workflow, which owns the pins."""
    text = (ROOT / ".github/workflows/release.yml").read_text()
    return re.search(rf"^  {name}: (\S+)$", text, re.M)[1]


def fetched(work, url, sha256):
    """The downloaded file, fetched and checked once."""
    archive = work / url.rsplit("/", 1)[1]
    if not archive.is_file():
        partial = archive.with_name(archive.name + ".part")
        with urllib.request.urlopen(url) as response, open(partial, "wb") as out:
            shutil.copyfileobj(response, out)
        partial.rename(archive)
    found = hashlib.sha256(archive.read_bytes()).hexdigest()
    if found != sha256:
        sys.exit(f"{archive}: SHA-256 {found}, expected {sha256}")
    return archive


def unpacked(work, url, sha256, folder):
    """The download's folder, fetched, checked and unpacked once."""
    target = work / folder
    if target.is_dir():
        return target
    archive = fetched(work, url, sha256)
    staging = work / (folder + ".part")
    with tarfile.open(archive) as tar:
        tar.extractall(staging, filter="data")
    (staging / folder).rename(target)
    staging.rmdir()
    return target


def cleared(work, package, keep=()):
    """After a finished build: only the downloads (and the names in `keep`) stay in WORK, and only the archives of the package."""
    for entry in work.iterdir():
        if entry.is_dir() and not entry.is_symlink() and entry.name not in keep:
            shutil.rmtree(entry)
    shutil.rmtree(package)


def package_folder(out, name):
    """The package's folder; an earlier one of the same version is never written over."""
    package = out.resolve() / name
    for old in (package, package.with_name(package.name + ".zip")):
        if old.exists():
            sys.exit(f"{old} is there already: remove it or give another --version")
    return package
