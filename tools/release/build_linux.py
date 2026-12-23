#!/usr/bin/env python3
# SPDX-License-Identifier: MPL-2.0
"""Build the portable Linux package on this machine: the Linux steps of .github/workflows/release.yml.

    build_linux.py --version v0.6.2-devel.1a2b3c4d [--work build/release-linux] [--out build/dist] [--jobs 8]
                   [--decomp] [--zig DIR] [--keep-tree]

The runtime is built with the zig pinned in tools/installer/toolchains.json against placeholder game code, SDL3 in
an Ubuntu 22.04 container (ubuntu-build-image, podman), and both are packaged (package.py) and guarded (guard.py). Output: OUT/PACKAGE-VERSION-linux-ARCH.zip
and the .AppImage with its .zsync (appimage.py). The downloads and SDL3 stay in WORK; the build trees and the unpacked package go once
the package is made (ccache keeps the compiles), unless --keep-tree is given.
--decomp adds the parts of setup's decomp version (two more builds). --zig: an unpacked zig of the pinned version.
"""
import argparse
import json
import os
from pathlib import Path
import platform
import shutil
import sys

import product
from release_inputs import ROOT, cleared, package_folder, pinned, run, unpacked


# release-3.4.18 with one X11 change: the window's WM_NAME is a type every program can read (the AppImage catalog looks for it)
SDL_COMMIT = "19400c9fa93aba7027f39264f606e77ac3cd048b"
SDL_URL = f"https://github.com/SomeoneIsWorking/SDL/archive/{SDL_COMMIT}.tar.gz"
SDL_SHA256 = "17a4452643015756022b08bf1eb729da723ec61a5608ea0a9cceb72a06ac490d"
# the Ubuntu 22.04 image SDL3 is built in
BUILD_IMAGE_COMMIT = "10241a37115668287bee1f1382effe3ce22ec562"
BUILD_IMAGE_URL = f"https://github.com/SomeoneIsWorking/ubuntu-build-image/archive/{BUILD_IMAGE_COMMIT}.tar.gz"
BUILD_IMAGE_SHA256 = "fb64822c99ede6c917f0af0448160706821f8fae2168c91a063df15a52bd3339"


def compiler_wrappers(work, zig, target):
    folder = work / "zbin"
    folder.mkdir(exist_ok=True)
    for name, command in {"zcc": f"cc -target {target}", "zcxx": f"c++ -target {target}", "zar": "ar", "zranlib": "ranlib"}.items():
        script = f'#!/bin/sh\nexec "{zig / "zig"}" {command} "$@"\n'
        path = folder / name
        if not path.is_file() or path.read_text() != script:
            path.write_text(script)
            path.chmod(0o755)
    return folder


def build_sdl(work, source, prefix, jobs):
    """SDL3 against glibc 2.35, so the package starts on older systems too."""
    sys.path.insert(0, str(unpacked(work, BUILD_IMAGE_URL, BUILD_IMAGE_SHA256, f"ubuntu-build-image-{BUILD_IMAGE_COMMIT}")))
    import ubuntu_build_image
    image = ubuntu_build_image.ensure("podman")
    tree = work / "sdl3-build"
    steps = [["cmake", "-S", source, "-B", tree, "-G", "Ninja", "-DCMAKE_BUILD_TYPE=Release", "-DSDL_SHARED=ON",
              "-DSDL_STATIC=OFF", "-DSDL_TESTS=OFF", "-DSDL_EXAMPLES=OFF", f"-DCMAKE_INSTALL_PREFIX={prefix}",
              "-DCMAKE_INSTALL_LIBDIR=lib"],
             ["cmake", "--build", tree, "-j", jobs], ["cmake", "--install", tree]]
    for step in steps:
        run("podman", "run", "--rm", *ubuntu_build_image.run_options("podman"), "-v", f"{work}:{work}", image, *step)


def main():
    parser = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    parser.add_argument("--version", required=True)
    parser.add_argument("--work", type=Path, default=ROOT / "build/release-linux")
    parser.add_argument("--out", type=Path, default=ROOT / "build/dist")
    parser.add_argument("--jobs", type=int, default=os.cpu_count())
    parser.add_argument("--decomp", action="store_true")
    parser.add_argument("--zig", type=Path)
    parser.add_argument("--keep-tree", action="store_true", help="keep the build trees and the unpacked package")
    a = parser.parse_args()
    work = a.work.resolve()
    work.mkdir(parents=True, exist_ok=True)
    arch = platform.machine()

    toolchain = "zig-0.16.0" if arch == "x86_64" else f"zig-0.16.0-{arch}"
    pin = json.loads((ROOT / "tools/installer/toolchains.json").read_text())["toolchains"][toolchain]
    zig = a.zig.resolve() if a.zig else unpacked(work, pin["url"], pin["sha256"], pin["dir"])
    wrappers = compiler_wrappers(work, zig, pin["target"])
    vulkan = unpacked(work, pinned("VULKAN_HEADERS_URL"), pinned("VULKAN_HEADERS_SHA256"),
                      "Vulkan-Headers-" + pinned("VULKAN_HEADERS_URL").rsplit("/v", 1)[1].removesuffix(".tar.gz"))
    sdl = unpacked(work, SDL_URL, SDL_SHA256, f"SDL-{SDL_COMMIT}")

    env = dict(os.environ, ZIG_GLOBAL_CACHE_DIR=str(work / "zig-cache"), CCACHE_COMPILERTYPE="clang")
    launcher = ["-DCMAKE_C_COMPILER_LAUNCHER=ccache", "-DCMAKE_CXX_COMPILER_LAUNCHER=ccache"] if shutil.which("ccache") else []
    prefix = work / "sdl3"
    if not (prefix / "lib/libSDL3.so.0").exists():
        build_sdl(work, sdl, prefix, a.jobs)

    loader = next(p for p in (Path(f"/usr/lib/{arch}-linux-gnu/libvulkan.so.1"), Path("/usr/lib64/libvulkan.so.1")) if p.exists())

    def build(tree, stub, *options, targets=()):
        run("cmake", "-S", ROOT, "-B", tree, "-G", "Ninja", "-DCMAKE_BUILD_TYPE=Release", f"-DWWHD_VERSION={a.version}",
            f"-DWWHD_COMMIT={os.environ.get('WWHD_COMMIT', '')}",  # (a source folder without git names it here)
            f"-DGEN_DIR={stub}", f"-DCMAKE_C_COMPILER={wrappers / 'zcc'}", f"-DCMAKE_CXX_COMPILER={wrappers / 'zcxx'}",
            f"-DCMAKE_AR={wrappers / 'zar'}", f"-DCMAKE_RANLIB={wrappers / 'zranlib'}", "-DWWHD_BUNDLED_DEPS=ON",
            # zig 0.16 crashes on the linker's --dependency-file
            "-DCMAKE_C_LINKER_DEPFILE_SUPPORTED=OFF", "-DCMAKE_CXX_LINKER_DEPFILE_SUPPORTED=OFF",
            f"-DCMAKE_PREFIX_PATH={prefix}", f"-DVulkan_INCLUDE_DIR={vulkan / 'include'}", f"-DVulkan_LIBRARY={loader}",
            *launcher, *options, env=env)
        run("cmake", "--build", tree, "-j", a.jobs, *(("--target", *targets) if targets else ()), env=env)

    stub, tree = work / "gen-stub", work / "rel"
    run(sys.executable, "tools/recomp/stubgen.py", stub)
    build(tree, stub, "-DWWHD_SETUP_GUI=ON", "-DWWHD_RANDO=ON", targets=("wwhd", "wwhd-setup", "wwhd-extract", "wwhd-rando", "wwhd-rando-data", "wwhd_yaz0"))

    parts = []
    if a.decomp:
        run("git", "submodule", "update", "--init", "decomp")
        none, stub = work / "no-decomp-units.txt", work / "gen-stub-decomp"
        none.write_text("")
        run(sys.executable, "tools/recomp/stubgen.py", stub, "--decomp-hooks", none)
        for name, fast in (("decomp", "OFF"), ("decomp-fast", "ON")):
            build(work / f"rel-{name}", stub, "-DWWHD_DECOMP=ON", "-DWWHD_DECOMP_RUNTIME_ONLY=ON", f"-DWWHD_DECOMP_FAST={fast}",
                  targets=("wwhd",))
            parts += [f"--{name}-build", work / f"rel-{name}"]

    package = package_folder(a.out, f"{product.PACKAGE}-{a.version}-linux-{arch}")
    licences = {
        "SDL3 (zlib)": sdl / "LICENSE.txt",
        "Vulkan-Headers (Apache-2.0)": vulkan / "LICENSE.md",
        "glslang (BSD-3-Clause and others)": tree / "_deps/glslang-src/LICENSE.txt",
        "zlib (zlib)": tree / "_deps/zlib-src/LICENSE",
        "LZ4 (BSD-2-Clause)": tree / "_deps/lz4-src/lib/LICENSE",
        "LLVM libc++ (Apache-2.0 WITH LLVM-exception)": zig / "lib/libcxx/LICENSE.TXT",
    }
    run(sys.executable, "tools/release/package.py", "--build", tree, "--platform", f"linux-{arch}", "--version", a.version,
        "--out", a.out.resolve(), "--toolchain", toolchain, "--setup-gui", tree / "wwhd-setup", *parts,
        "--runtime-file", prefix / "lib/libSDL3.so.0", "--linkonly-lib", loader,
        *(x for name, path in licences.items() for x in ("--license", f"{name}={path}")), env=env)
    run(sys.executable, "tools/release/guard.py", package.with_name(package.name + ".zip"))
    run(sys.executable, "tools/release/appimage.py", package, "--out", a.out.resolve())
    if not a.keep_tree:
        cleared(work, package, keep=("sdl3",))
    print(package.with_name(package.name + ".zip"))


if __name__ == "__main__":
    main()
