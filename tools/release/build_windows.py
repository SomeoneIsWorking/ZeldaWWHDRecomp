#!/usr/bin/env python3
# SPDX-License-Identifier: MPL-2.0
"""Build the Windows package on Linux: the Windows steps of .github/workflows/release.yml, cross-compiled.

    build_windows.py --version v1.0.0 [--work build/release-windows] [--out build/dist] [--jobs 8] [--keep-tree]

The runtime is built against placeholder game code with the llvm-mingw release that setup downloads on the player's
PC (tools/installer/toolchains.json), in its Linux edition: setup links these objects there. Then it is packaged
(package.py) and guarded (guard.py). Output: OUT/PACKAGE-VERSION-windows-x86_64.zip. The downloads stay in WORK; the build
tree and the unpacked package go once the package is made (ccache keeps the compiles), unless --keep-tree is given.
"""
import argparse
import json
import os
from pathlib import Path
import shutil
import sys

import product
from release_inputs import ROOT, cleared, fetched, package_folder, pinned, run, unpacked

TOOLCHAIN = "llvm-mingw-20260922"
# the same release's build for Linux
CROSS_FOLDER = TOOLCHAIN + "-ucrt-ubuntu-22.04-x86_64"
CROSS_URL = "https://github.com/mstorsjo/llvm-mingw/releases/download/20260922/" + CROSS_FOLDER + ".tar.xz"
CROSS_SHA256 = "bb7bb7654b33d5aa8712acb837c963b2e0c56352560c76105270a3268c665c21"
TRIPLE = "x86_64-w64-mingw32"
TARGETS = ("wwhd", "wwhd-setup", "wwhd-extract", "wwhd-rando", "wwhd-rando-data", "wwhd_yaz0")


def main():
    parser = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    parser.add_argument("--version", required=True)
    parser.add_argument("--work", type=Path, default=ROOT / "build/release-windows")
    parser.add_argument("--out", type=Path, default=ROOT / "build/dist")
    parser.add_argument("--jobs", type=int, default=os.cpu_count())
    parser.add_argument("--keep-tree", action="store_true", help="keep the build tree and the unpacked package")
    a = parser.parse_args()
    work = a.work.resolve()
    work.mkdir(parents=True, exist_ok=True)
    package = package_folder(a.out, f"{product.PACKAGE}-{a.version}-windows-x86_64")

    compiler = unpacked(work, CROSS_URL, CROSS_SHA256, CROSS_FOLDER)
    python_pin = json.loads((ROOT / "tools/installer/toolchains.json").read_text())["python"]["windows"]
    python = fetched(work, python_pin["url"], python_pin["sha256"])
    vulkan = unpacked(work, pinned("VULKAN_HEADERS_URL"), pinned("VULKAN_HEADERS_SHA256"),
                      "Vulkan-Headers-" + pinned("VULKAN_HEADERS_URL").rsplit("/v", 1)[1].removesuffix(".tar.gz"))
    loader = work / "libvulkan-1.a"
    run(compiler / "bin/llvm-dlltool", "-m", "i386:x86-64", "-d",
        fetched(work, pinned("VULKAN_DEF_URL"), pinned("VULKAN_DEF_SHA256")), "-l", loader)

    env = dict(os.environ, CCACHE_COMPILERTYPE="clang")
    launcher = ["-DCMAKE_C_COMPILER_LAUNCHER=ccache", "-DCMAKE_CXX_COMPILER_LAUNCHER=ccache"] if shutil.which("ccache") else []
    stub, tree = work / "gen-stub", work / "rel"
    run(sys.executable, "tools/recomp/stubgen.py", stub)
    tool = compiler / "bin" / TRIPLE
    run("cmake", "-S", ROOT, "-B", tree, "-G", "Ninja", "-DCMAKE_BUILD_TYPE=Release", f"-DWWHD_VERSION={a.version}",
        f"-DGEN_DIR={stub}", "-DCMAKE_SYSTEM_NAME=Windows", "-DCMAKE_SYSTEM_PROCESSOR=AMD64",
        f"-DCMAKE_C_COMPILER={tool}-clang", f"-DCMAKE_CXX_COMPILER={tool}-clang++", f"-DCMAKE_RC_COMPILER={tool}-windres",
        f"-DCMAKE_FIND_ROOT_PATH={compiler / TRIPLE}", "-DCMAKE_FIND_ROOT_PATH_MODE_PROGRAM=NEVER",
        "-DCMAKE_FIND_ROOT_PATH_MODE_LIBRARY=ONLY", "-DCMAKE_FIND_ROOT_PATH_MODE_INCLUDE=ONLY",
        "-DCMAKE_FIND_ROOT_PATH_MODE_PACKAGE=ONLY",
        "-DCMAKE_EXE_LINKER_FLAGS=-static", "-DWWHD_BUNDLED_DEPS=ON", "-DWWHD_SETUP_GUI=ON", "-DWWHD_RANDO=ON",
        f"-DVulkan_INCLUDE_DIR={vulkan / 'include'}", f"-DVulkan_LIBRARY={loader}", *launcher, env=env)
    run("ninja", "-C", tree, "-j", a.jobs, "-d", "keeprsp", *TARGETS, env=env)

    licences = {
        "SDL3 (zlib)": tree / "_deps/sdl3-src/LICENSE.txt",
        "libusb (LGPL-2.1-or-later)": tree / "_deps/libusb-src/COPYING",
        "Vulkan-Headers (Apache-2.0)": vulkan / "LICENSE.md",
        "glslang (BSD-3-Clause and others)": tree / "_deps/glslang-src/LICENSE.txt",
        "zlib (zlib)": tree / "_deps/zlib-src/LICENSE",
        "LZ4 (BSD-2-Clause)": tree / "_deps/lz4-src/lib/LICENSE",
        "LLVM libc++ (Apache-2.0 WITH LLVM-exception)": compiler / "LICENSE.TXT",
    }
    libusb_source = ("libusb (LGPL-2.1-or-later)=libusb 1.0.30, unmodified; source: "
                     "https://github.com/libusb/libusb/releases/download/v1.0.30/libusb-1.0.30.tar.bz2")
    run(sys.executable, "tools/release/package.py", "--build", tree, "--platform", "windows-x86_64", "--version", a.version,
        "--out", a.out.resolve(), "--toolchain", TOOLCHAIN, "--setup-gui", tree / "wwhd-setup.exe",
        "--windows-python", python, "--runtime-file", tree / "SDL3.dll", "--runtime-file", tree / "libusb-1.0.dll",
        "--license-source", libusb_source,
        *(x for name, path in licences.items() for x in ("--license", f"{name}={path}")), env=env)
    run(sys.executable, "tools/release/guard.py", package.with_name(package.name + ".zip"))
    if not a.keep_tree:
        cleared(work, package)
    print(package.with_name(package.name + ".zip"))


if __name__ == "__main__":
    main()
