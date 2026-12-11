"use strict";
const byId = id => document.getElementById(id);
const collections = {recent:"Recently played",all:"All games",get:"Get games"};
const icons = {games:"games",movies:"movies",pictures:"pictures",favorites:"favourites",addons:"addons",weather:"weather"};
let sections = [], active, collection, folders = [], generation = 0, requestId = 0, launching = false;
const gamePages = new Map();
let searchTitles = [], mcpReady;
const mcpVersion = "2025-11-25";

async function mcp(method, params, notification = false) {
  const message = {jsonrpc:"2.0", method, params};
  if (!notification) message.id = ++requestId;
  const response = await fetch("/mcp", {
    method:"POST", headers:{"Content-Type":"application/json", Accept:"application/json, text/event-stream",
      "MCP-Protocol-Version":mcpVersion}, body:JSON.stringify(message)
  });
  if (response.status === 404) throw Error("Enable Allow LAN MCP dashboard access in Xbox Settings → Services → Control.");
  if (!response.ok) throw Error("Could not connect to Xbox game search.");
  if (notification) return;
  const reply = await response.json();
  if (reply.error) throw Error(reply.error.message);
  return reply.result;
}

async function connectMcp() {
  const hello = await mcp("initialize", {protocolVersion:mcpVersion, capabilities:{},
    clientInfo:{name:"kodi-play",version:"1"}});
  if (hello.protocolVersion !== mcpVersion) throw Error("This Xbox uses a different MCP version.");
  await mcp("notifications/initialized", {}, true);
}

async function searchPage(offset) {
  if (!mcpReady) mcpReady = connectMcp().catch(error => {mcpReady = undefined; throw error;});
  const title = searchTitles;
  await mcpReady;
  if (collection !== "search" || searchTitles !== title) return {items:[],total:0};
  const result = await mcp("tools/call", {name:"games",arguments:{action:"show_results",
    filters:{title}, offset, limit:24}});
  if (result.isError) throw Error(result.content[0].text);
  const {games, total} = result.structuredContent;
  return {total,items:games.map(game => ({id:game.game_id,label:game.title,art:game.art}))};
}

function findGames(title) {
  title = title.trim();
  if (!title || title.length > 100) return;
  title = title.replace(/\bspider[ -]?man\b/ig, "Spider-Man");
  searchTitles = [...new Set([title, title.replace(/[- ]/g,""), title.replace(/ /g,"-"), title.replace(/-/g," ")])];
  byId("finder").close();
  if (location.hash === "#home/games/search") render(); else navigate("games","search");
}

function firstGamePage(list) {
  const cached = gamePages.get(list);
  if (cached && Date.now() < cached.expires) return cached.request;
  const entry = {expires:Infinity};
  entry.request = rpc("Xbox.HomeGames", {collection:list, offset:0, includeAllPreview:list==="recent"}).then(result => {
    entry.expires = Date.now() + 60000;
    if (result.allPreview && gamePages.get(list) === entry)
      gamePages.set("all", {request:Promise.resolve(result.allPreview), expires:entry.expires});
    return result;
  }).catch(error => {
    if (gamePages.get(list) === entry) gamePages.delete(list);
    throw error;
  });
  gamePages.set(list, entry);
  return entry.request;
}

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
  gamePages.clear();
  const view = generation;
  const controller = new AbortController();
  const timeout = setTimeout(() => controller.abort(), 10000);
  status("Opening " + item.label + " on the Xbox\u2026");
  try {
    await rpc("Xbox.PlayHomeGame", {collection:collection==="search"?"all":collection, id:item.id}, controller.signal);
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
    collection === "search" ? await searchPage(offset) :
    offset === 0 && collection !== "get" ? await firstGamePage(collection) :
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
    "No more games available to install." : collection==="search" ? "No matching games on this Xbox." : "Your game library is empty.");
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
  if (active === "games" && collection === "recent" && !offset) {
    firstGamePage("all").then(result => {
      if (version !== generation) return;
      for (const row of result.items.slice(0, 4)) {
        if (row.art) new Image().src = "/image/" + encodeURIComponent(row.art);
      }
    }).catch(() => {}); // A tap retries a failed prefetch.
  }
}
async function render() {
  const version=++generation;
  const [,section,...parts]=location.hash.slice(1).split("/");
  const list=parts[0];folders=section==="pictures"?parts:[];
  const selected=sections.find(s=>s.id===section) || sections[0];
  if (!selected) {status("No Home sections are enabled in Kodi.");return;}
  active=selected.id;collection=Object.prototype.hasOwnProperty.call(collections,list)?list:"recent";
  if (active==="games" && list==="search" && searchTitles.length) collection="search";
  byId("findGames").hidden=active!=="games";
  document.title=selected.label+" \u00b7 Kodi";
  byId("title").textContent=selected.label;
  byId("heading").textContent=collection==="search"?searchTitles[0]:active==="games"?collections[collection]:active==="movies"?"Movies":"";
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
let voiceMode = false, voiceWorker, voiceId = 0, recognition;
const findInput = byId("findTitle");
const findSubmit = byId("findForm").querySelector("[type=submit]");
function cancelVoiceRequest() {
  ++voiceId;
  if (findSubmit.disabled && voiceWorker) {
    voiceWorker.terminate();
    voiceWorker = null;
  }
  findSubmit.disabled = false;
}
function setVoiceMode(enabled) {
  voiceMode = enabled;
  cancelVoiceRequest();
  byId("findLabel").textContent = enabled ? "What would you like to find?" : "Game title";
  findInput.placeholder = enabled ? "Show Spider-Man games" : "Spider-Man";
  byId("voice").textContent = enabled ? "Use game title" : "Voice search";
  byId("voiceHint").textContent = enabled ?
    "Tap the microphone on your keyboard, then Show games. First use loads a 100 MB model from your Xbox." : "";
}
function interpret(text) {
  const id = ++voiceId;
  findSubmit.disabled = true;
  byId("voiceHint").textContent = "Loading the model on this device…";
  const failed = message => {
    setVoiceMode(false);
    byId("voiceHint").textContent = message;
    findInput.focus();
  };
  try {
    const worker = voiceWorker ||= new Worker("/voice-worker.js", {type:"module"});
    worker.onerror = () => {
      if (worker !== voiceWorker) return;
      worker.terminate(); voiceWorker = null;
      if (id === voiceId) failed("Voice search is unavailable on this browser. Enter a game title.");
    };
    worker.onmessage = ({data}) => {
      if (data.id !== voiceId) return;
      if (data.megabytes !== undefined) byId("voiceHint").textContent = "Loading the model… " + data.megabytes + " MB received";
      else if (data.working) byId("voiceHint").textContent = "Finding the title…";
      else if (data.error) failed(data.error);
      else {
        findSubmit.disabled = false;
        findGames(data.title);
      }
    };
    worker.postMessage({id, text});
  } catch { failed("Voice search is unavailable on this browser. Enter a game title."); }
}
byId("findGames").onclick=()=>{
  setVoiceMode(false);
  byId("finder").showModal();
  byId("voice").click();
};
byId("closeFind").onclick=()=>byId("finder").close();
byId("finder").onclose=()=>{cancelVoiceRequest();recognition?.abort();};
byId("voice").onclick=()=>{
  recognition?.abort();
  setVoiceMode(!voiceMode);
  findInput.focus();
  if (!voiceMode) return;
  const Speech = window.SpeechRecognition || window.webkitSpeechRecognition;
  if (!Speech || !("processLocally" in Speech.prototype)) return;
  const speech = new Speech();
  recognition = speech;
  speech.processLocally = true;
  speech.lang = document.documentElement.lang;
  speech.onresult = event => {
    if (!voiceMode || !byId("finder").open || recognition !== speech) return;
    findInput.value = event.results[0][0].transcript;
    interpret(findInput.value);
  };
  speech.onend = () => {if (recognition === speech) recognition = null;};
  try {speech.start();} catch {recognition = null;}
};
byId("findForm").onsubmit=event=>{
  event.preventDefault();
  const text = findInput.value.trim();
  if (!text || findSubmit.disabled) return;
  if (voiceMode) interpret(text); else findGames(text);
};
window.addEventListener("pageshow",event=>{if(event.persisted) {gamePages.clear();start();}});
document.addEventListener("visibilitychange",()=>{
  if (!document.hidden && sections.length && active==="games" && collection!=="search") {gamePages.clear();render();}
});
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
