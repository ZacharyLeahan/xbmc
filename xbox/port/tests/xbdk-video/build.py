"""Build the standalone probe with a built NXDK and unpacked XBDK release packages."""
import argparse
from pathlib import Path
import subprocess


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--nxdk", required=True, type=Path)
    parser.add_argument("--xbdk-prefix", required=True, type=Path)
    parser.add_argument("--out", required=True, type=Path)
    args = parser.parse_args()
    here = Path(__file__).resolve().parent
    lib = args.nxdk.resolve() / "lib"
    prefix = args.xbdk_prefix.resolve()
    out = args.out.resolve()
    out.mkdir(parents=True, exist_ok=True)

    # Use the fork's exact decimal parser. This file is introduced in full by
    # the PDCLib overlay, so it can be staged without modifying either SDK.
    patch = (here.parents[1] / "tools/nxdk/patches/pdclib.patch").read_text()
    name = "functions/_PDCLIB/_PDCLIB_strtod.c"
    section = patch.split(f"+++ b/{name}\n", 1)[1].split("\ndiff --git ", 1)[0]
    body = section.split("\n", 1)[1].splitlines()
    if not body or any(not line.startswith("+") for line in body):
        raise ValueError("Expected the complete PDCLib parser addition")
    decimal = out / "kodi-strtod.c"
    decimal.write_text("".join(line[1:] + "\n" for line in body))

    flags = ["clang", "-target", "i386-pc-win32", "-march=pentium3", "-ffreestanding",
             "-nostdlib", "-fno-builtin", "-DNXDK", "-D__STDC__=1", "-U__STDC_NO_THREADS__",
             "-Wno-builtin-macro-redefined", "-O2", "-I", lib, "-I", lib / "xboxrt/libc_extensions",
             "-isystem", lib / "pdclib/include", "-I", lib / "pdclib/platform/xbox/include",
             "-I", lib / "winapi", "-I", lib / "xboxrt/vcruntime", "-I", prefix / "include"]
    objects = []
    for source, extra in [
        (here / "main.c", []), (here.parents[1] / "xbmc/platform/xbox/FFmpegMath.c", []),
        (decimal, ["-D_PDCLIB_fmtstrtod=strtod", "-include", "stdint.h"]),
        (prefix / "share/xbdk/sdk/lib/xboxrt/libc_extensions/stdlib_ext_.c",
         ["-Dstrtod=xbdk_unused_strtod"]),
    ]:
        obj = out / (source.stem + ".obj")
        subprocess.run([*flags, *extra, "-c", source, "-o", obj], check=True)
        objects.append(obj)
    exe = out / "probe.exe"
    ffmpeg = ["libavformat.lib", "libavcodec.lib", "libswresample.lib", "libavutil.lib"]
    runtime = ["libwinapi.lib", "xboxkrnl/libxboxkrnl.lib", "libxboxrt.lib", "libpdclib.lib",
               "libnxdk_hal.lib", "libnxdk.lib", "libnxdk_automount_d.lib"]
    subprocess.run(["lld-link", "/subsystem:windows", "/fixed", "/safeseh:no", "/base:0x10000",
                    "/stack:65536", "/merge:.edata=.edataxb", "/include:_automount_d_drive",
                    f"/out:{exe}", *objects, *(prefix / "lib" / n for n in ffmpeg),
                    *(lib / n for n in runtime)], check=True)
    cxbe = args.nxdk.resolve() / "tools/cxbe/cxbe"
    subprocess.run([cxbe, f"-OUT:{out / 'default.xbe'}", "-TITLE:Kodi FFmpeg probe", exe], check=True)


if __name__ == "__main__":
    main()
