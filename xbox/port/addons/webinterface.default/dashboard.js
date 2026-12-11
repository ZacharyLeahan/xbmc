"use strict";
const byId = id => document.getElementById(id);
const collections = {recent:"Recently played",all:"All games",get:"Get games"};
const icons = {games:"games",movies:"movies",pictures:"pictures",favorites:"favourites",addons:"addons",weather:"weather"};
let sections = [], active, collection, folders = [], generation = 0, requestId = 0, launching = false;

async function rpc(method, params = {}, signal) {
  const response = await fetch("/jsonrpc", {method:"POST", signal, headers:{"Content-Type":"application/json"},
    body:JSON.stringify({jsonrpc:"2.0", id:++requestId, method, params})});
  if (!response.ok) throw Error("Kodi could not be reached.");
  const data = await response.json();
  if (data.error) throw Error(data.error.code === -32101 ? "Close the dialog on the Xbox first." : "Kodi could not complete that request.");
  return data.result;
}
function button(text, click) {
  const b = document.createElement("button");
  b.textContent = text; b.addEventListener("click", click); return b;
}
function link(text, href) {
  const a=document.createElement("a"); a.href=href; a.textContent=text; return a;
}
function status(text) {
  byId("status").textContent=text; byId("status").hidden=!text;
}
function errorMessage(e) { return e.message || "Could not connect to Kodi."; }
function remote() {
  if (!byId("controller").open) byId("controller").showModal();
}
function navigate(section, list="recent") {
  location.hash="home/"+section+(section==="games" && list!=="recent" ? "/"+list : "");
}
function card(title, artwork, fallback, badge, action, href) {
  const tile = href ? link("",href) : button("",action);
  tile.className="card";
  const frame=document.createElement("span"); frame.className="art";
  const img=new Image(); img.alt=""; img.loading="lazy";
  const icon=()=>{img.onerror=null;img.className="placeholder";img.src="/skin-icon/"+fallback;};
  if (artwork) {img.onerror=icon;img.src="/image/"+encodeURIComponent(artwork);} else icon();
  frame.append(img); tile.append(frame);
  const label=document.createElement("span");label.className="caption";label.textContent=title;tile.append(label);
  if (badge) {const tag=document.createElement("span");tag.className="badge";tag.textContent=badge;tile.append(tag);}
  return tile;
}
async function play(item) {
  if (launching) return;
  launching = true;
  const view = generation;
  const controller = new AbortController();
  const timeout = setTimeout(() => controller.abort(), 10000);
  status("Opening " + item.label + " on the Xbox\u2026");
  try {
    await rpc("Xbox.PlayHomeGame", {collection, id:item.id}, controller.signal);
    if (generation === view) status("Launch requested. Check the TV.");
  } catch (error) {
    if (generation === view) {
      const disconnected = controller.signal.aborted || error instanceof TypeError;
      status(disconnected ? "Kodi is offline or did not reply. Check the TV to see if the game opened." : errorMessage(error));
    }
  } finally {
    clearTimeout(timeout);
    launching = false;
  }
}
async function page(offset, version) {
  const movies=active==="movies";
  const pictures=active==="pictures";
  const response= pictures ? await rpc("Xbox.HomePictures",{folders,offset}) : movies ?
    await rpc("VideoLibrary.GetMovies",{limits:{start:offset,end:offset+24},sort:{method:"title",order:"ascending"}}) :
    await rpc("Xbox.HomeGames",{collection,offset});
  if (version!==generation) return;
  const rows=movies?response.movies:response.items;
  const total=movies?response.limits.total:response.total;
  for (const row of rows) {
    if (pictures) {
      const tile=card(row.label,row.art,"pictures",row.folder?"Folder":"",()=>{
        if (row.folder) location.hash="home/pictures/"+[...folders,row.id].join("/");
        else {byId("photoImage").src="/image/"+row.art;byId("photoImage").alt=row.label;byId("photo").showModal();}
      });
      byId("grid").append(tile);
      continue;
    }
    byId("grid").append(movies ? card(row.label,row.thumbnail,"movies","",null,"/chorus.html#movie/"+row.movieid) :
      card(row.label,row.art,"games",row.badge,()=>play(row)));
  }
  status(total ? "" : pictures ? (folders.length?"This folder has no pictures.":"No picture sources are configured on this Xbox.") : movies ? "Your movie library is empty." : collection==="recent" ?
    "Games you play on this Xbox will appear here." : collection==="get" ?
    "No more games available to install." : "Your game library is empty.");
  byId("actions").replaceChildren();
  if (offset+rows.length<total && rows.length) {
    const more=button("Show more",async()=>{
      more.disabled=true;
      try {await page(offset+rows.length,version);} catch(e){if (version===generation){status(errorMessage(e));more.disabled=false;}}
    });
    byId("actions").append(more);
  }
  if (pictures && folders.length)
    byId("actions").append(button("Up one folder",()=>{location.hash=["home","pictures",...folders.slice(0,-1)].join("/");}));
  if (movies) byId("actions").append(link("Movie library in Chorus2","/chorus.html#movies"));
}
async function render() {
  const version=++generation;
  const [,section,...parts]=location.hash.slice(1).split("/");
  const list=parts[0];folders=section==="pictures"?parts:[];
  const selected=sections.find(s=>s.id===section) || sections[0];
  if (!selected) {status("No Home sections are enabled in Kodi.");return;}
  active=selected.id;collection=Object.prototype.hasOwnProperty.call(collections,list)?list:"recent";
  document.title=selected.label+" \u00b7 Kodi";
  byId("title").textContent=selected.label;
  byId("heading").textContent=active==="games"?collections[collection]:active==="movies"?"Movies":"";
  for (const b of document.querySelector("nav").children) {
    if (b.dataset.id===active) b.setAttribute("aria-current","page"); else b.removeAttribute("aria-current");
  }
  byId("collections").hidden=active!=="games";
  for (const tab of byId("collections").children) tab.setAttribute("aria-pressed",String(tab.dataset.list===collection));
  byId("grid").replaceChildren(); byId("actions").replaceChildren();
  if (active==="games" || active==="movies" || active==="pictures") {
    status("Loading your library\u2026");
    try {await page(0,version);} catch(e){if(version===generation){status(errorMessage(e));byId("actions").append(button("Try again",render));}}
  } else if (active==="favorites") {
    status("Loading favourites\u2026");
    try {
      const rows=await rpc("Xbox.HomeFavourites");
      if (version!==generation) return;
      status(rows.length?"":"You haven\u2019t added any favourites on this Xbox yet.");
      for (const row of rows) byId("grid").append(card(row.label,row.art,"favourites","",async()=>{
        try {await rpc("Xbox.HomeFavourites",{open:row.id});status("Opened on the Xbox.");}
        catch(e){status(errorMessage(e));}
      }));
    } catch(e){if(version===generation){status(errorMessage(e));byId("actions").append(button("Try again",render));}}
  } else {
    status("");
    byId("actions").append(button("Open "+selected.label+" on Xbox",async()=>{
      try {await rpc("Xbox.OpenHomeSection",{id:selected.id});remote();} catch(e){status(errorMessage(e));}
    }));
  }
}
async function start() {
  if (location.hash && !/^#home(?:\/|$)/.test(location.hash)) {
    location.replace("/chorus.html"+location.hash);return;
  }
  try {
    sections=await rpc("Xbox.HomeSections");
    const nav=document.querySelector("nav");nav.replaceChildren();
    for (const section of sections) {
      const b=button(section.label,()=>navigate(section.id));b.dataset.id=section.id;
      const icon=new Image();icon.alt="";icon.src="/skin-icon/"+(icons[section.id]||"programs");
      b.prepend(icon);nav.append(b);
    }
    byId("collections").replaceChildren();
    for (const [id,label] of Object.entries(collections)) {
      const tab=button(label,()=>navigate("games",id));tab.dataset.list=id;byId("collections").append(tab);
    }
    await render();
  } catch(e){status(errorMessage(e));byId("actions").replaceChildren(button("Try again",start));}
}
byId("closePhoto").onclick=()=>byId("photo").close();
window.addEventListener("pageshow",event=>{if(event.persisted) start();});
document.addEventListener("visibilitychange",()=>{if (!document.hidden && sections.length && active==="games") render();});
byId("remote").onclick=remote;
byId("close").onclick=()=>byId("controller").close();
byId("controller").addEventListener("click",async event=>{
  const key=event.target.dataset.key;if(!key)return;
  try {await rpc("Input."+key);byId("remoteStatus").textContent="Use these controls to navigate on the TV.";}
  catch(e){byId("remoteStatus").textContent=errorMessage(e);}
});
window.addEventListener("hashchange",()=>{
  if (location.hash && !/^#home(?:\/|$)/.test(location.hash)) location.replace("/chorus.html"+location.hash);
  else if (sections.length) render();
});
start();
