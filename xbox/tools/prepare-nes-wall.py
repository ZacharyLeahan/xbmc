"""Prepare separate wall and detail art from an audited NES installation list."""
import argparse
import csv
from ftplib import FTP
from getpass import getpass
from io import BytesIO
import os
from pathlib import Path
from PIL import Image

# CoinOPS uses compact ROM IDs. The installed Emustation set uses display titles.
TITLES = {
    "FamicomGrandPrixF1Race":"Famicom Grand Prix I - F1 Race",
    "FamicomGrandPrixII3DHotRally":"Famicom Grand Prix II - 3D Hot Rally",
    "GallForce":"Gall Force - Eternal Story", "RadRacer":"Rad Racer I",
    "BattleKidFortressofPeril":"Battle Kid", "DokiDokiPanic":"Dream World Doki Doki Panic!",
    "HudsonsAdventureIslandII":"Hudson's Adventure Island II",
    "NinjaGaidenII":"Ninja Gaiden II", "NinjaGaidenIII":"Ninja Gaiden III",
    "StartropicsIIZodasRevenge":"Startropics II - Zoda's Revenge",
    "TCIIThrillasSurfari":"T&C II - Thrilla's Surfari", "TCIWoodWaterRage":"T&C I - Wood & Water Rage",
    "TeenageMutantNinjaTurtlesII":"Teenage Mutant Ninja Turtles II",
    "TeenageMutantNinjaTurtlesIII":"Teenage Mutant Ninja Turtles III",
    "TerminatorIIJudgementDay":"Terminator II - Judgement Day",
}

def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("host")
    parser.add_argument("audit", type=Path)
    parser.add_argument("output", type=Path)
    parser.add_argument("--user", default="xbox")
    parser.add_argument("--boxart", default="/F/Apps/Xbmc-Emustation/emustation/media/nes/boxart")
    args = parser.parse_args()
    wall = args.output / "nes-wall"
    detail = args.output / "nes-covers"
    for folder in (wall,detail): folder.mkdir(parents=True,exist_ok=True)
    with args.audit.open(encoding="utf-8-sig") as source:
        paths = {}
        for row in csv.DictReader(source):
            stem = Path(row["ROM"]).stem
            if row["selected artwork"] or stem not in paths:
                paths[stem] = row["selected artwork"]
    with FTP(args.host,timeout=30) as ftp:
        ftp.login(args.user,os.environ.get("XBOX_FTP_PASSWORD") or getpass())
        for stem,original in paths.items():
            source = original
            if not source:
                title = TITLES.get(stem.removeprefix("NES_"))
                if not title:
                    print("Unmatched:",stem)
                    continue
                source = args.boxart+"/"+title+".jpg"
            data = BytesIO()
            ftp.retrbinary("RETR "+source,data.write,131072)
            data.seek(0)
            with Image.open(data) as artwork:
                rgba = artwork.convert("RGBA")
                image = Image.new("RGB",rgba.size,(20,32,37))
                image.paste(rgba,mask=rgba.getchannel("A"))
                if "/nes-covers/" not in source.lower():
                    full = image.copy()
                    full.thumbnail((320,440), Image.Resampling.LANCZOS)
                    full.save(detail/(stem+".jpg"),quality=90)
                image.thumbnail((216,160), Image.Resampling.LANCZOS)
                image.save(wall/(stem+".jpg"),quality=90)
if __name__ == "__main__":
    main()
