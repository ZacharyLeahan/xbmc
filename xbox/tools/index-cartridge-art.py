"""Index alternate artwork for the separate NES, Snes9xbox and Surreal64 collections."""
import argparse
import os
import getpass
import re
from ftplib import FTP, error_perm
from pathlib import Path
from catalog_art import resolve


def cartridge_rows(ftp):
    rows = []
    def names(path):
        try:
            ftp.cwd(path)
            return ftp.nlst()
        except error_perm as exc:
            if not str(exc).startswith(("550","553")): raise
            return []
    def add(platform, title, folder, name):
        path = folder+"/"+name
        rows.append((platform,title,path[1]+":"+path[2:].replace("/","\\"),"","","",""))

    for drive in ("E","F","G"):
        root = f"/{drive}/Emulators"
        for emulator in names(root):
            base = root+"/"+emulator
            contents = {n.lower() for n in names(base)}
            if "snesroms" in contents:
                folder = base+"/snesroms"
                for name in names(folder):
                    if Path(name).suffix.lower() not in (".zip",".smc",".sfc",".swc",".fig"): continue
                    title = re.sub(r"\s*\((?:USA|World|Europe|France|Germany|Spain|Japan|Rev [0-9.]+|Beta(?: \d+)?|Proto|Sample)\)", "", Path(name).stem, flags=re.I)
                    add("Super Nintendo",title,folder,name)
            if "surreal.ini" in contents:
                data = bytearray()
                ftp.retrbinary("RETR "+base+"/Surreal.ini",data.extend)
                titles = {}
                for section in re.split(r"(?m)^\[",data.decode("cp1252", errors="replace")):
                    file = re.search(r"(?m)^Game Name=([^\r\n]+)",section)
                    label = re.search(r"(?m)^Alternate Title=([^\r\n]+)",section)
                    if file and label: titles[file[1].lower()] = label[1].split(" (")[0]
                folder = base+"/Roms"
                for name in names(folder):
                    if Path(name).suffix.lower() in (".n64",".z64",".v64",".zip"):
                        stem = Path(name).stem
                        add("Nintendo 64",titles.get(stem.lower(),stem.split(" (")[0]),folder,name)
            if "nescore.xbe" in contents:
                for sub in ("romsConsoles/NES","NES1stcore","NES2ndcore"):
                    folder = base+"/"+sub
                    for name in names(folder):
                        if name.upper().startswith("NES_") and Path(name).suffix.lower() in (".zip",".nes",".fds"):
                            title = re.sub("^NES_", "", Path(name).stem, flags=re.I)
                            add("Nintendo (NES)",title,folder,name)
    return rows


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("host")
    parser.add_argument("output", type=Path)
    parser.add_argument("--user",default="xbox")
    args = parser.parse_args()
    with FTP(args.host,timeout=30) as ftp:
        ftp.login(args.user,os.environ.get("XBOX_FTP_PASSWORD") or getpass.getpass())
        rows, _ = resolve(ftp,cartridge_rows(ftp))
    with args.output.open("w",encoding="utf-8",newline="") as f:
        for row in rows:
            if row[5]: f.write(row[2]+"\t"+row[5]+"\n")
    print(sum(bool(row[5]) for row in rows), "fallback paths for", len(rows),"cartridges")


if __name__ == "__main__":
    main()
