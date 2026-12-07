"""Build the optional profile Database/RomDescriptions.db from a LaunchBox Metadata.zip and Omega catalog."""
import argparse
import csv
import re
import sqlite3
import xml.etree.ElementTree as ET
import zipfile
from collections import defaultdict
from pathlib import Path, PureWindowsPath

PLATFORMS = {
    "Arcade": "Arcade", "Nintendo Entertainment System": "Nintendo (NES)",
    "Super Nintendo Entertainment System": "Super Nintendo", "Nintendo 64": "Nintendo 64",
    "Nintendo Game Boy": "Game Boy", "Nintendo Game Boy Color": "Game Boy Color",
    "Nintendo Game Boy Advance": "Game Boy Advance", "Sega Genesis": "Sega Genesis",
    "Sega 32X": "Sega 32X", "Sega CD": "Mega CD", "Sega Master System": "Master System",
    "SNK Neo Geo Pocket": "NeoGeo Pocket", "SNK Neo Geo Pocket Color": "NeoGeo Pocket",
    "NEC TurboGrafx-16": "PC Engine", "NEC TurboGrafx-CD": "PC Engine CD",
    "Sony Playstation": "PlayStation", "Commodore 64": "Commodore 64",
    "Commodore Amiga": "Amiga", "Sinclair ZX Spectrum": "Spectrum", "Microsoft MSX": "MSX",
    "Atari 2600": "Atari 2600", "Atari ST": "Atari ST", "Atari 8-bit": "Atari XL",
    "MS-DOS": "DOS", "Amstrad CPC": "Amstrad", "Sharp X68000": "X68000",
    "ColecoVision": "ColecoVision",
}
BUILTIN = {"Nintendo (NES)", "Nintendo 64", "Super Nintendo"}

def key(name):
    return re.sub("[^a-z0-9]", "", name.lower(), flags=re.ASCII)

def aliases(name):
    yield key(name)
    # Dump and arcade catalogs append region and revision labels in parentheses.
    plain = re.sub(r"(?:\s*\([^()]*\)|\s*\[[^\]]*\])+$", "", name).strip()
    yield key(plain)
    if plain.endswith(", The"):
        yield key("The " + plain[:-5])

def records(stream, tags):
    events = ET.iterparse(stream, events=("start", "end"))
    _, root = next(events)
    for event, node in events:
        if event == "end" and node in root:
            if node.tag in tags:
                yield node
            root.remove(node)

def build(metadata, catalog, output, openvgdb=None):
    with catalog.open(encoding="utf-8") as f:
        rows = list(csv.reader(f, delimiter="\t"))
    games, names, alternates = {}, defaultdict(set), []
    articles = defaultdict(set)
    def note_article(platform, title, identity):
        if title.lower().startswith("the "):
            articles[platform, key(title[4:])].add(identity)
    machine = {}
    with zipfile.ZipFile(metadata) as archive:
        with archive.open("Mame.xml") as stream:
            for node in records(stream, {"MameFile"}):
                machine[node.findtext("FileName")] = node.findtext("Name") or ""
        with archive.open("Metadata.xml") as stream:
            for node in records(stream, {"Game", "GameAlternateName"}):
                gid = node.findtext("DatabaseID")
                if node.tag == "GameAlternateName":
                    alternates.append((gid, node.findtext("AlternateName") or ""))
                    continue
                platform = PLATFORMS.get(node.findtext("Platform"))
                body = (node.findtext("Overview") or "").strip()
                if platform and body:
                    games[gid] = (platform, body)
                    names[platform, key(node.findtext("Name"))].add(gid)
                    note_article(platform, node.findtext("Name"), gid)
        for gid, name in alternates:
            if gid in games and name:
                names[games[gid][0], key(name)].add(gid)
                note_article(games[gid][0], name, gid)

    if openvgdb:
        systems = {"NES":"Nintendo (NES)", "SNES":"Super Nintendo", "N64":"Nintendo 64",
                   "GBA":"Game Boy Advance", "GBC":"Game Boy Color", "GB":"Game Boy",
                   "MD":"Sega Genesis", "SMS":"Master System", "PSX":"PlayStation",
                   "NGPC":"NeoGeo Pocket", "NGP":"NeoGeo Pocket", "32X":"Sega 32X",
                   "SCD":"Mega CD", "PCE":"PC Engine", "PCECD":"PC Engine CD",
                   "2600":"Atari 2600", "MSX":"MSX", "ColecoVision":"ColecoVision"}
        fallback = defaultdict(set)
        with sqlite3.connect(openvgdb.resolve().as_uri()+"?mode=ro", uri=True) as source:
            for short, title, filename, body in source.execute(
                    "SELECT TEMPsystemShortName,releaseTitleName,romFileName,releaseDescription "
                    "FROM RELEASES JOIN ROMs USING(romID) WHERE length(trim(releaseDescription))>0"):
                platform = systems.get(short)
                if not platform or not title:
                    continue
                identity = platform, key(title)
                for alias in (key(title), *aliases(PureWindowsPath(filename or "").stem)):
                    if alias and (platform, alias) not in names:
                        fallback[platform, alias].add(identity)
                games.setdefault(identity, (platform, body))
        for alias, identities in fallback.items():
            if len(identities) == 1:
                names[alias] = identities
    # Some Xbox catalogs drop the English article when they sort the label.
    # Preserve exact titles and use an article-free alias only when unambiguous.
    names.update({alias:ids for alias,ids in articles.items() if len(ids)==1 and alias not in names})
    result = {p+"/"+k:next(iter(ids)) for (p,k),ids in names.items() if p in BUILTIN and len(ids)==1}
    matched = 0
    for platform, title, rom, *_ in rows:
        candidates = list(aliases(title))
        if platform == "Arcade":
            candidates.extend(aliases(machine.get(PureWindowsPath(rom).stem.lower(), "")))
        for candidate in candidates:
            ids = names.get((platform, candidate))
            if candidate and ids and len(ids)==1:
                result[platform+"/"+key(title)] = next(iter(ids))
                matched += 1
                break
    tmp = output.with_suffix(".tmp")
    with sqlite3.connect(tmp) as db:
        db.executescript("DROP TABLE IF EXISTS names; DROP TABLE IF EXISTS descriptions; CREATE TABLE descriptions(id INTEGER PRIMARY KEY, body TEXT); CREATE TABLE names(name TEXT PRIMARY KEY,id INTEGER NOT NULL) WITHOUT ROWID;")
        ids = {game:i for i,game in enumerate(dict.fromkeys(result.values()), 1)}
        db.executemany("INSERT INTO descriptions VALUES (?,?)", ((i,games[game][1]) for game,i in ids.items()))
        db.executemany("INSERT INTO names VALUES (?,?)", ((name,ids[game]) for name,game in result.items()))
    db.close()
    tmp.replace(output)
    print(f"{matched}/{len(rows)} imported rows matched; {len(result)} platform/title keys including built-in libraries.")

if __name__ == "__main__":
    parser = argparse.ArgumentParser(description=__doc__)
    for name in ("metadata", "catalog", "output"):
        parser.add_argument(name, type=Path)
    parser.add_argument("--openvgdb", type=Path, help="Optional OpenVGDB SQLite database for additional cartridge names")
    args = parser.parse_args()
    build(args.metadata, args.catalog, args.output, args.openvgdb)
