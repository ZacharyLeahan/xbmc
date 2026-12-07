from pathlib import Path
import argparse
import hashlib
import io
import json
import re
import urllib.parse
import urllib.request
from xml.etree import ElementTree
from concurrent.futures import ThreadPoolExecutor
from PIL import Image
parser = argparse.ArgumentParser(description="Prepare small Xbox cover images and enrich an emulator catalog. Requires Pillow.")
parser.add_argument("catalog", type=Path)
parser.add_argument("output_directory", type=Path)
args = parser.parse_args()
r = args.output_directory
cache = r / "art-index"
cache.mkdir(parents=True, exist_ok=True)
repos={'Game Boy Advance':'Nintendo_-_Game_Boy_Advance','Sega Genesis':'Sega_-_Mega_Drive_-_Genesis','PlayStation':'Sony_-_PlayStation','Arcade':'MAME','Super Nintendo':'Nintendo_-_Super_Nintendo_Entertainment_System','NeoGeo Pocket':'SNK_-_Neo_Geo_Pocket_Color','Master System':'Sega_-_Master_System_-_Mark_III','Game Boy':'Nintendo_-_Game_Boy','Game Boy Color':'Nintendo_-_Game_Boy_Color','PC Engine':'NEC_-_PC_Engine_-_TurboGrafx_16','Sega 32X':'Sega_-_32X','Atari 2600':'Atari_-_2600','Nintendo 64':'Nintendo_-_Nintendo_64'}
def key(s):
 s=s.lower().split(' (')[0].split(' [')[0].replace(', the','').removeprefix('the ').replace('&','and')
 return re.sub('[^a-z0-9]','',s)
# Cache public metadata alongside the output so subsequent runs only fetch missing files.
mame_file = cache / "mame-names.json"
if not mame_file.exists():
    url = "https://raw.githubusercontent.com/libretro/mame2003-plus-libretro/master/metadata/mame2003-plus.xml"
    with urllib.request.urlopen(url, timeout=60) as source:
        names = {node.get("name"):node.findtext("description") for _,node in ElementTree.iterparse(source)
                 if node.tag in ("game","machine") and node.findtext("description")}
    mame_file.write_text(json.dumps(names), encoding="utf-8")
for repo in set(repos.values()):
    target = cache / (repo+".json")
    if target.exists(): continue
    url = f"https://api.github.com/repos/libretro-thumbnails/{repo}/git/trees/master?recursive=1"
    with urllib.request.urlopen(url, timeout=60) as source:
        tree = json.load(source)["tree"]
    paths = [entry["path"] for entry in tree if entry["path"].startswith("Named_Boxarts/")
             and entry["path"].endswith(".png")]
    target.write_text(json.dumps(paths), encoding="utf-8")
mame=json.loads((r/'art-index/mame-names.json').read_text(encoding='utf-8'))
index={}
for system,repo in repos.items():
 idx={}
 for name in sorted(json.loads((r/'art-index'/(repo+'.json')).read_text(encoding='utf-8')),key=lambda n:('USA' not in n and 'World' not in n,len(n),n)):
  idx.setdefault(key(Path(name).stem),name)
 index[system]=idx
rows=[s.split('\t') for s in args.catalog.read_text(encoding='utf-8').splitlines()]
jobs={};clips={};assigned={}
for row in rows:
 system,title,rom,exe,mode,art,clip=row
 if system=='Arcade' and title in mame:row[1]=mame[title]
 k=key(row[1])
 if clip:clips.setdefault((system,k),clip)
 alias={"2-in-1 - Shark Tale & Shrek 2":"2 in 1 Game Pack - Shrek 2 + Shark Tale","2-in-1 - Spy Hunter & Super Sprint":"2 Games in One! - Spy Hunter + Super Sprint"}.get(row[1],row[1]) if system=="Game Boy Advance" else row[1]
 pic=index.get(system,{}).get(key(alias)) or (index.get(system,{}).get(title.lower()) if system=='Arcade' else None)
 if pic and not art:
  repo=repos[system];sig=hashlib.sha1((repo+'/'+pic).encode()).hexdigest()[:16]
  jobs[sig]=(repo,pic);assigned[id(row)]=sig;row[5]='special://profile/emulator-covers/'+sig[:2]+'/'+sig+'.jpg'
for row in rows:
 if not row[6]:row[6]=clips.get((row[0],key(row[1])),'')
def fetch(item):
 sig,(repo,pic)=item;folder=r/'emulator-covers'/sig[:2];folder.mkdir(parents=True,exist_ok=True)
 dest=folder/(sig+'.jpg')
 if dest.exists():return sig
 for attempt in range(2):
  try:
   url='https://raw.githubusercontent.com/libretro-thumbnails/'+repo+'/master/'+urllib.parse.quote(pic)
   with urllib.request.urlopen(url,timeout=12) as resp:data=resp.read()
   if len(data)<512 and not data.startswith(b'\x89PNG'):
    target=data.decode().strip()
    if '/' in target or not target.endswith('.png'):return
    with urllib.request.urlopen(url.rsplit('/',1)[0]+'/'+urllib.parse.quote(target),timeout=12) as resp:data=resp.read()
   im=Image.open(io.BytesIO(data)).convert('RGB');im.thumbnail((224,280));im.save(dest,quality=83);return sig
  except (OSError,ValueError,UnicodeError):pass
print('rows',len(rows),'cover downloads',len(jobs),flush=True)
with ThreadPoolExecutor(12) as workers:
 good=set(filter(None,workers.map(fetch,jobs.items())))
for row in rows:
 if id(row) in assigned and assigned[id(row)] not in good:row[5]=''
(r/'emulators.tmp').write_text(''.join('\t'.join(row)+'\n' for row in rows),encoding='utf-8')
(r/'emulators.tmp').replace(r/'emulators.tsv')
print('verified covers',len(good),'rows with covers',sum(bool(row[5]) for row in rows),'with clips',sum(bool(row[6]) for row in rows))
