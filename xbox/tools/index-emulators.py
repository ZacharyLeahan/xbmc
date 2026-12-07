"""Index installed Xbox emulator media over FTP. Write a tab-separated Omega profile catalog."""
import argparse
from collections import Counter
from ftplib import FTP, error_perm
import hashlib
import getpass
import io
import zipfile
import os
from pathlib import Path, PureWindowsPath
import re

SYSTEMS = {
    "A26":"Atari 2600", "A52":"Atari 5200", "A78":"Atari 7800", "AMI":"Amiga",
    "AMS":"Amstrad", "AST":"Atari ST", "AXL":"Atari XL", "C64":"Commodore 64",
    "COL":"ColecoVision", "DOX":"DOS", "GB":"Gameboy", "GBA":"Gameboy Advance",
    "GBC":"Gameboy Color", "GG":"Game Gear", "INT":"Intellivision", "LYNX":"Atari Lynx",
    "MDRIVE":"Megadrive", "MDRIVE32X":"Megadrive 32X", "MDRIVECD":"Mega CD",
    "MSX":"MSX", "N64":"Nintendo 64", "NEO":"NeoGeo Pocket", "PCE":"PC Engine",
    "PCD":"PC Engine CD", "PSX":"Playstation", "SG":"Sega SG-1000", "SMS":"Master System",
    "SNES":"Super Nintendo", "SPE":"Spectrum", "V20":"Vic 20", "VB":"VirtualBoy",
    "WON":"WonderSwan", "X68":"X68000",
}
DISPLAY = {"Gameboy Advance":"Game Boy Advance", "Gameboy":"Game Boy", "Gameboy Color":"Game Boy Color",
           "Megadrive":"Sega Genesis", "Megadrive 32X":"Sega 32X", "Playstation":"PlayStation"}
STANDALONE = [("gbaroms","Game Boy Advance",{".gba",".zip"}),
              ("sgenroms","Sega Genesis",{".md",".gen",".smd",".zip"}),
              ("psxcds","PlayStation",{".cue",".iso",".chd",".pbp"})]
ROM_FOLDERS = ("roms","RomsOldCore","roms16BitConsoles","romsConsoles","romsConsoles/Gameboys",
               "romsConsoles/OldComputers","romsConsoles/OldConsoles","romsConsoles/Playstation")
# Verified game.txt launchers and the catalog formats exercised with each build.
DIRECT_CORES = {
    "MEGADRIVEcore.xbe": (
        "6941c2b46811475cb6d703cac70d0699dccc464eec5e33a4c8c78d77247847e2",
        [("Sega Genesis", ".md", "relative"), ("Sega 32X", ".zip", "id")],
    ),
    "SMScore.xbe": (
        "7ff25d6aa393f2a211dcad294f6fa0887bc1afa4bd5df262c9df448248441d38",
        [("Master System", ".zip", "id")],
    ),
}

def dos(path):
    return path[1]+":"+path[2:].replace("/","\\")

def disc_payload(ftp, names, platform, rom, launcher, core_cache):
    media = PureWindowsPath(rom)
    folder = "/" + media.drive[0] + "/" + "/".join(media.parts[1:-1])
    tracks = folder + "/" + media.stem
    core, extension, expected = (
        ("MEGADRIVEcore.xbe", ".iso", DIRECT_CORES["MEGADRIVEcore.xbe"][0])
        if platform == "Mega CD" else
        ("PCEcore.xbe", ".cue", "a495c454921671eebf6632fed1dc76fde3ec26e2c20a1cb65eb1c22beff11607"))
    files = {name.lower(): name for name in names(tracks)}
    matches = [name for name in files.values() if name.lower().endswith(extension)]
    if len(matches) != 1:
        return None
    payload = dos(tracks + "/" + matches[0])
    if len(payload.encode("utf-8")) >= 99:
        return None
    ftp.cwd(folder)
    ftp.voidcmd("TYPE I")
    try:
        size = ftp.size(media.name)
    except error_perm:
        return None
    if size is None or size > 44:
        return None
    if size:
        marker = io.BytesIO()
        ftp.retrbinary("RETR " + media.name, marker.write)
        try:
            with zipfile.ZipFile(marker) as archive:
                if archive.infolist():
                    return None
        except zipfile.BadZipFile:
            return None
    if extension == ".cue":
        sheet = io.BytesIO()
        ftp.cwd(tracks)
        ftp.retrbinary("RETR " + matches[0], sheet.write)
        refs = re.findall(r'^\s*FILE\s+(?:"([^"]+)"|(\S+))\s+', sheet.getvalue().decode("utf-8-sig", "replace"),
                          flags=re.I | re.M)
        if not refs or any((a or b).lower() not in files for a, b in refs):
            return None
    base = PureWindowsPath(launcher).parent
    exe = str(base / core)
    if exe not in core_cache:
        directory = "/" + base.drive[0] + "/" + "/".join(base.parts[1:])
        core_cache[exe] = False
        if core.lower() in {n.lower() for n in names(directory)}:
            digest = hashlib.sha256()
            ftp.cwd(directory)
            ftp.retrbinary("RETR " + core, digest.update, 131072)
            core_cache[exe] = digest.hexdigest() == expected
    return (payload, exe, "pointer") if core_cache[exe] else None


def scan(ftp, emustation_root=None, emulator_root=None, rom_root=None):
    listings = {}
    def names(path):
        if path not in listings:
            try:
                ftp.cwd(path)
                listings[path] = ftp.nlst()
            except error_perm as exc:
                if not str(exc).startswith(("550","553")): raise
                listings[path] = []
        return listings[path]
    def assets(path, extensions):
        return {Path(n).stem.casefold():dos(path+"/"+n) for n in names(path) if Path(n).suffix.lower() in extensions}
    rows = []
    pocket_archives = []
    pocket_cores = []
    direct_routes = {}
    for drive in ("E","F","G"):
        root = "/"+drive+"/Emulators"
        for folder in names(root):
            base = root+"/"+folder
            contents = {n.lower() for n in names(base)}
            if "default.xbe" not in contents: continue
            exe = dos(base+"/default.xbe")
            for core, (expected, routes) in DIRECT_CORES.items():
                if core.lower() not in contents or routes[0] in direct_routes:
                    continue
                digest = hashlib.sha256()
                ftp.cwd(base)
                ftp.retrbinary("RETR "+core, digest.update, 131072)
                if digest.hexdigest() == expected:
                    for route in routes:
                        direct_routes[route] = dos(base+"/"+core)
            if folder.lower().startswith("mameoxtras") and "mameox.xbe" in contents:
                # Indices belong to the exact core. MAMEoX sorts its compiled
                # GameDriver table by description before processing LAUNCH_RUN_GAME.
                digest = hashlib.sha256()
                ftp.cwd(base)
                ftp.retrbinary("RETR MAMEoX.xbe", digest.update, 131072)
                if digest.hexdigest() == "1b25e5cebe05aa2ecbf6e2667c286d8cf69f0758412410f6997675ca40dd7fbf":
                    drivers = Path(__file__).with_name("mameoxtras-2026-drivers.txt").read_text().splitlines()
                    by_name = {name:i for i,name in enumerate(drivers)}
                    for filename in names(base+"/roms"):
                        stem = Path(filename).stem.lower()
                        if filename.lower().endswith(".zip") and stem in by_name:
                            rows.append(("Arcade", stem, dos(base+"/roms/"+filename), dos(base+"/MAMEoX.xbe"),
                                         "mame2026:"+str(by_name[stem]), "", ""))
            for core in ("NeoPop.xbe", "defaultNEOPOCKET.xbe"):
                if core.lower() in contents: pocket_cores.append(dos(base+"/"+core))
            if "games" in contents and "readme-xbox.txt" in contents:
                for name in names(base+"/games"):
                    if name.lower().endswith(".zip"): pocket_archives.append((base+"/games", name))
            def emit(platform,label,path,mode,art,video,launcher=None):
                row = (platform,label,dos(path),launcher or exe,mode,art,video)
                if not any(any(c in v for c in "\t\r\n") for v in row): rows.append(row)
            for sub,platform,exts in STANDALONE:
                if sub not in contents: continue
                covers = assets(base+"/media/artwork/box front",{".png",".jpg"})
                videos = assets(base+"/media/movies",{".xmv",".wmv",".mp4",".avi"})
                for n in names(base+"/"+sub):
                    p=Path(n)
                    if p.suffix.lower() not in exts: continue
                    key=p.stem.casefold()
                    title=re.sub(r" (?:\((?:U|USA|E|Europe|Japan|USA Europe|M\d+|V[\d.]+)\)|\[[^]]+\])","",p.stem)
                    emit(platform,title,base+"/"+sub+"/"+n,"relative",covers.get(key,""),videos.get(key,""))
            if "nescore.xbe" not in contents and "ninja" not in folder.lower(): continue
            covers = assets(base+"/marquees",{".png",".jpg"}) if "marquees" in contents else {}
            arcade_videos=assets(base+"/videos",{".xmv",".mp4"})
            system_videos={}
            for sub in ROM_FOLDERS:
                for n in names(base+"/"+sub):
                    if not n.lower().endswith(".zip"): continue
                    stem=n[:-4];key=stem.casefold()
                    prefix,sep,title=stem.partition("_")
                    system=SYSTEMS.get(prefix.upper())
                    if system:
                        if system not in system_videos:
                            system_videos[system]=assets(base+"/videos/"+system,{".xmv",".mp4"})
                        video=system_videos[system].get(key) or arcade_videos.get(key,"")
                        title=re.sub(r"(?<=[a-z0-9])(?=[A-Z])"," ",title)
                        # CoinOPS' arcade ID handoff cannot start this ST disk.
                        # Its bundled Atari ST core accepts a ROM path via game.txt.
                        if system == "Atari ST" and "atarist.xbe" in contents:
                            emit(system, title, base+"/"+sub+"/"+n, "pointer",
                                 covers.get(key,""), video, dos(base+"/AtariST.xbe"))
                        else:
                            emit(DISPLAY.get(system,system),title,base+"/"+sub+"/"+n,"id",covers.get(key,""),video)
                    elif sub in ("roms","RomsOldCore") and key in arcade_videos and not sep:
                        emit("Arcade",stem,base+"/"+sub+"/"+n,"id",covers.get(key,""),arcade_videos[key])
    if pocket_cores:
        for folder, name in pocket_archives:
            ftp.cwd(folder)
            archive = io.BytesIO()
            ftp.retrbinary("RETR "+name, archive.write, 131072)
            try:
                with zipfile.ZipFile(archive) as z:
                    carts = [Path(n) for n in z.namelist() if Path(n).suffix.lower() in (".ngp",".ngc",".npc")]
            except zipfile.BadZipFile:
                continue
            if len(carts) == 1:
                rows.append(("NeoGeo Pocket", carts[0].stem, dos(folder+"/"+name),
                             pocket_cores[0], "pointer", "", ""))
    # Disc markers in these CoinOPS distributions are empty ZIPs. Use a single
    # unambiguous descriptor and the tested core in that same installation.
    disc_cores = {}
    catalog = []
    for platform, title, rom, launcher, mode, art, video in rows:
        if title.lower().startswith("[bios]"):
            continue
        route = (platform, PureWindowsPath(rom).suffix.lower(), mode)
        if route in direct_routes and len(rom.encode("utf-8")) < 99:
            launcher, mode = direct_routes[route], "pointer"
        if mode == "id" and platform in ("Mega CD", "PC Engine CD"):
            resolved = disc_payload(ftp, names, platform, rom, launcher, disc_cores)
            if resolved:
                rom, launcher, mode = resolved
        catalog.append((platform, title, rom, launcher, mode, art, video))
    from emustation_library import import_lists
    roots = [emustation_root] if emustation_root else [
        f"/{drive}/Apps/{app}/emustation" for drive in ("E", "F", "G")
        for app in names(f"/{drive}/Apps") if app.casefold() == "xbmc-emustation"]
    for root in roots:
        for platform, title, rom, exe, mode in import_lists(ftp, names, root, emulator_root or root+"/emulators",
                                                      rom_root or root+"/roms"):
            catalog.append((platform, title, dos(rom), dos(exe), mode, "", ""))
    from catalog_art import resolve
    return resolve(ftp, catalog)[0]

def main():
    parser=argparse.ArgumentParser(description=__doc__)
    parser.add_argument("host");parser.add_argument("output",type=Path)
    parser.add_argument("--user",default="xbox")
    parser.add_argument("--emustation-root", help="Xbox FTP directory containing gamelists, roms and emulators")
    parser.add_argument("--emulator-root", help="Custom Emustation emulator directory")
    parser.add_argument("--rom-root", help="Custom Emustation ROM directory")
    args=parser.parse_args()
    with FTP(args.host,timeout=30) as ftp:
        ftp.login(args.user,os.environ.get("XBOX_FTP_PASSWORD") or getpass.getpass())
        rows=scan(ftp,args.emustation_root,args.emulator_root,args.rom_root)
    tmp=args.output.with_suffix(".tmp")
    tmp.write_text("".join("\t".join(r)+"\n" for r in rows),encoding="utf-8")
    tmp.replace(args.output)
    print(Counter(r[0] for r in rows))

if __name__=="__main__": main()
