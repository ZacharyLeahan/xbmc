#!/usr/bin/env python3
# SPDX-License-Identifier: GPL-2.0-or-later
"""Build the XSSH transport as a static library for Kodi's XODK toolchain."""
import argparse
import concurrent.futures
import os
from pathlib import Path
import re
import shutil
import subprocess


def build(xssh, sdk, source, output):
    output.mkdir(parents=True, exist_ok=True)
    ssh = xssh / "third_party/libssh2"
    tls = xssh / "third_party/mbedtls"
    makefile = (xssh / "Makefile").read_text().replace("\\\n", " ")
    inputs = []
    for group, folder in (("SSH_C", ssh / "src"), ("TLS_C", tls / "library")):
        names = re.search(rf"^{group}\s*=\s*(.+)$", makefile, re.MULTILINE)
        if not names:
            raise ValueError(f"Missing {group} in XSSH Makefile")
        inputs.extend((group, folder / (name + ".c")) for name in names[1].split())

    clang = os.environ.get("CC", "clang")
    includes = [xssh / "include", ssh / "include", ssh / "src", tls / "include",
                tls / "library", sdk / "include", sdk / "include/stdlib",
                sdk / "include/stdlib/c", source / "src", source / "src/runtime/win32/include"]
    flags = ["--target=i686-pc-windows-gnu", "-march=pentium3", "-mstackrealign",
             "-femulated-tls", "-fms-extensions", "-U__MINGW32__", "-U__MINGW64__",
             "-U_WIN32", "-nostdlibinc", "-DXODK=1", "-D_XBOX=1", "-DHAVE_CONFIG_H",
             "-DLIBSSH2_MBEDTLS", "-DMBEDTLS_GENPRIME", '-DMBEDTLS_CONFIG_FILE="mbedtls_config_xbox.h"', "-O2",
             "-include", str(Path(__file__).with_name("iovec.h"))]
    for directory in includes:
        flags.extend(["-I", str(directory)])

    def compile_file(entry):
        group, path = entry
        target = output / f"{group}-{path.stem}.o"
        subprocess.run([clang, *flags, "-c", path, "-o", target], check=True)
        return target

    with concurrent.futures.ThreadPoolExecutor(max_workers=min(12, os.cpu_count() or 1)) as pool:
        objects = list(pool.map(compile_file, inputs))

    identity = output / "Identity.o"
    subprocess.run([clang, *flags, "-nostdinc++", "-isystem", sdk / "include/stdlib/c++/v1",
                    "-c", Path(__file__).with_name("Identity.cpp"), "-o", identity], check=True)
    objects.append(identity)

    # XODK also embeds Mbed TLS, built with a different configuration. Keep the
    # private crypto globals and all libssh2 references to them in one namespace.
    crypto_objects = [path for path in objects if path.name.startswith("TLS_C-")]
    symbols = subprocess.check_output(["llvm-nm", "-g", "--defined-only", *crypto_objects], text=True)
    names = set(re.findall(r"^[0-9a-fA-F]+ [BDRTS] (_\S+)$", symbols, re.MULTILINE))
    if not names:
        raise RuntimeError("Could not identify private Mbed TLS symbols")
    mapping = output / "crypto-symbols.txt"
    mapping.write_text("".join(f"{name} _kodi_ssh{name}\n" for name in sorted(names)))
    isolated = []
    for path in objects:
        target = path.with_suffix(".isolated.o")
        subprocess.run(["llvm-objcopy", "--redefine-syms=" + str(mapping), path, target], check=True)
        isolated.append(target)
    archive = output / "libkodi-xssh.a"
    temporary = archive.with_suffix(".new.a")
    temporary.unlink(missing_ok=True)
    subprocess.run(["llvm-ar", "rcs", temporary, *isolated], check=True)
    temporary.replace(archive)
    shutil.copyfile(ssh / "include/libssh2.h", output / "libssh2.h")
    print(archive)


if __name__ == "__main__":
    parser = argparse.ArgumentParser(description=__doc__)
    for name in ("xssh", "sdk", "source", "output"):
        parser.add_argument("--" + name, required=True, type=Path)
    build(**vars(parser.parse_args()))
