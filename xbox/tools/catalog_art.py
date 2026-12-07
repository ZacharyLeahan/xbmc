"""Resolve Xbox game artwork while indexing, using installed media packs."""
from collections import defaultdict
from ftplib import error_perm
from pathlib import PurePosixPath, PureWindowsPath
import re


SYSTEMS = {
    "Amiga":"amiga", "Amstrad":"amstradcpc", "Arcade":"mame fbl fba",
    "Atari 2600":"atari2600", "Atari ST":"atarist", "Atari XL":"atarixl atari800",
    "ColecoVision":"colecovision", "Commodore 64":"c64", "Game Boy":"gb",
    "Game Boy Advance":"gba", "Game Boy Color":"gbc", "Master System":"mastersystem",
    "Mega CD":"segacd", "MSX":"msx", "NeoGeo Pocket":"ngpc ngp", "Nintendo 64":"n64",
    "PC Engine":"pcengine tg16", "PC Engine CD":"pce-cd tg-cd", "PlayStation":"psx playstation",
    "Sega 32X":"sega32x", "Sega Genesis":"genesis megadrive", "Spectrum":"zxspectrum",
    "Nintendo (NES)":"nes", "Super Nintendo":"snes", "X68000":"x68000",
}


def title_key(title):
    title = re.sub(r"\s*[\[(](?:USA|Europe|World|Japan|U|E|J|Rev [0-9.]+)[\])]", "", title, flags=re.I)
    title = re.sub(r"\b(III|II|IV|I)\b", lambda m: str({"I":1,"II":2,"III":3,"IV":4}[m[0]]), title)
    return re.sub("[^a-z0-9]", "", title.lower().replace("&", "and"))


def resolve(ftp, rows, profile=None):
    """Return revised rows and reasons. Verify existing paths when a profile is supplied."""
    listings = {}
    def files(path):
        key = path.lower()
        if key not in listings:
            try:
                ftp.cwd(path)
                listings[key] = {n.lower(): n for n in ftp.nlst()}
            except error_perm as exc:
                if not str(exc).startswith(("550","553")): raise
                listings[key] = {}
        return listings[key]

    def dos(path):
        return path[1] + ":" + path[2:].replace("/", "\\")

    def exists(path):
        if path.startswith("special://profile/"):
            path = profile + "/" + path[len("special://profile/"):]
        elif len(path) > 2 and path[1] == ":":
            path = "/" + path[0] + path[2:].replace("\\","/")
        else:
            return False
        parent, name = path.rsplit("/",1)
        return name.lower() in files(parent)

    images = defaultdict(dict)
    ninja = defaultdict(dict)
    ninja_classics = defaultdict(list)
    for drive in ("F","E","G"):
        for app in files("/"+drive+"/Apps").values():
            if "emustation" not in app.lower(): continue
            media = f"/{drive}/Apps/{app}/emustation/media"
            systems = files(media)
            for platform, aliases in SYSTEMS.items():
                for alias in aliases.split():
                    if alias not in systems: continue
                    directory = media+"/"+systems[alias]+"/boxart"
                    for name in files(directory).values():
                        p = PurePosixPath(name)
                        if p.suffix.lower() in (".jpg",".jpeg",".png",".tbn"):
                            images[platform].setdefault(title_key(p.stem),dos(directory+"/"+name))
        for emu in files("/"+drive+"/Emulators").values():
            if "ninja" not in emu.lower(): continue
            directory = f"/{drive}/Emulators/{emu}/1stGames/-Console Systems"
            classic = f"/{drive}/Emulators/{emu}/1stGames/-  Console Classics"
            for name in files(classic).values():
                if "." not in name:
                    ninja_classics[title_key(name)].append(classic+"/"+name)
            for platform in files(directory).values():
                if platform not in SYSTEMS and platform != "NES": continue
                sub = directory+"/"+platform
                for name in files(sub).values():
                    if name.lower().endswith("bp"):
                        ninja["Nintendo (NES)" if platform=="NES" else platform][title_key(name[:-2])] = sub+"/"+name

    revised, reasons = [], []
    existing = defaultdict(set)
    for platform,title,rom,exe,mode,art,video in rows:
        if art and (profile is None or exists(art)):
            existing[platform,title_key(title)].add(art)
    for platform,title,rom,exe,mode,art,video in rows:
        key = title_key(title)
        if art and (profile is None or exists(art)):
            reason = "existing"
        else:
            reason = "broken path" if art else "missing"
            art = ""
            keys = [title_key(PureWindowsPath(rom).stem), key]
            stem = PureWindowsPath(rom).stem
            if "_" in stem and stem.split("_",1)[0].upper() in ("AMI","AMS","C64","SPE","SNES","MDRIVE","GBA","MSX","PSX"):
                keys.append(title_key(stem.split("_",1)[1]))
            for k in keys:
                if k in images[platform]:
                    art,reason = images[platform][k],"installed box art"
                    break
                if len(existing[platform,k]) == 1:
                    art,reason = next(iter(existing[platform,k])),"same title and system"
                    break
                directory = ninja[platform].get(k)
                if directory and "title.png" in files(directory):
                    art,reason = dos(directory+"/"+files(directory)["title.png"]),"installed Ninja title art"
                    break
            if not art:
                tags = {"Amiga":"amiga", "Amstrad":"amstrad", "Sega Genesis":"mdrive",
                        "Nintendo (NES)":"nes", "Super Nintendo":"snes", "Game Boy Advance":"gba", "PlayStation":"psx",
                        "Nintendo 64":"n64", "PC Engine":"pce", "Spectrum":"spe", "Commodore 64":"c64",
                        "Mega CD":"mdrivecd", "Master System":"sms", "Sega 32X":"mdrive32x"}
                for directory in ninja_classics.get(key, []):
                    contents = files(directory)
                    if tags.get(platform, "?")+".txt" in contents and "title.png" in contents:
                        art,reason = dos(directory+"/"+contents["title.png"]),"installed Ninja title art"
                        break
        revised.append((platform,title,rom,exe,mode,art,video))
        reasons.append(reason)
    return revised,reasons
