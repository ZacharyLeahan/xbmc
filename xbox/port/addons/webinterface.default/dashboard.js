"use strict";
const byId = id => document.getElementById(id);
const collections = {recent:"Recently played",all:"All games",get:"Get games"};
const icons = {games:"games",movies:"movies",pictures:"pictures",favorites:"favourites",addons:"addons",weather:"weather"};
let sections = [], active, collection, folders = [], generation = 0, requestId = 0, launching = false;
const gamePages = new Map();
let searchTitles = [];

function queryGames(action, title, offset, limit) {
  return rpc("Xbox.Games", {action, filters:{title}, offset, limit});
}

async function searchPage(offset) {
  const {games, total} = await queryGames("show_results", searchTitles, offset, 24);
  return {total,items:games.map(game => ({id:game.game_id,label:game.title,art:game.art}))};
}

function titleVariants(text) {
  // Dictation often wraps a title in a short request and adds punctuation.
  const query = text.trim();
  const request = /^(?:show(?: me)?|find|search for)\s+(.+?)\s+games[.!?]?$/i.exec(query);
  const title = (request ? request[1] : query).replace(/\bspider[ -]?man\b/ig, "Spider-Man");
  return [...new Set([title, title.replace(/[- ]/g,""), title.replace(/ /g,"-"), title.replace(/-/g," ")])].filter(Boolean);
}

function findGames(title) {
  if (!title.trim()) return;
  searchTitles = titleVariants(title);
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
let launchNoticeTimer;
async function play(item, tile) {
  if (launching) return;
  launching = true;
  gamePages.clear();
  const notice = byId("launchNotice");
  const caption = tile.querySelector(".caption");
  clearTimeout(launchNoticeTimer);
  notice.textContent = "Opening " + item.label + " on your Xbox…";
  tile.setAttribute("aria-busy","true");
  caption.textContent = "Opening " + item.label + "…";
  const controller = new AbortController();
  const timeout = setTimeout(() => controller.abort(), 10000);
  try {
    await rpc("Xbox.PlayHomeGame", {collection:collection==="search"?"all":collection, id:item.id}, controller.signal);
    notice.textContent = "Opening " + item.label + " — check your TV.";
  } catch (error) {
    const disconnected = controller.signal.aborted || error instanceof TypeError;
    notice.textContent = disconnected ? "Kodi disconnected. Check your TV for " + item.label + "." : errorMessage(error);
  } finally {
    clearTimeout(timeout);
    tile.removeAttribute("aria-busy");
    caption.textContent = item.label;
    launchNoticeTimer = setTimeout(() => {notice.textContent = "";}, 10000);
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
      card(row.label,row.art,"games",row.badge,event=>play(row,event.currentTarget)));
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
const finder = byId("finder"), findInput = byId("findTitle");
let timer, revision = 0, searching = false, queued = false, recognition;

async function suggest() {
  if (searching) {queued = true; return;}
  const version = revision;
  searching = true;
  try {
    const {games, total} = await queryGames("search", titleVariants(findInput.value), 0, 8);
    if (version !== revision) return;
    byId("matchCount").textContent = total ? total + (total === 1 ? " match" : " matches") : "No matching games";
    byId("showMatches").disabled = !total;
    for (const title of new Set(games.map(game => game.title))) {
      const choice = button(title, () => {findInput.value = title; findGames(title);});
      choice.type = "button";
      byId("matches").append(choice);
    }
  } catch (error) {
    if (version === revision) byId("matchCount").textContent = errorMessage(error);
  } finally {
    searching = false;
    if (queued) {queued = false; suggest();}
  }
}

function updateSearch() {
  ++revision;
  clearTimeout(timer);
  queued = false;
  byId("matches").replaceChildren();
  const hasText = Boolean(findInput.value.trim());
  byId("showMatches").disabled = !hasText;
  byId("matchCount").textContent = hasText ? "Searching…" : "";
  if (hasText) timer = setTimeout(suggest, 220);
}
findInput.oninput = updateSearch;
byId("findGames").onclick = () => {
  findInput.value = collection === "search" ? searchTitles[0] : "";
  byId("voiceHint").textContent = "";
  finder.showModal();
  findInput.focus();
  updateSearch();
};
byId("closeFind").onclick = () => finder.close();
finder.onclose = () => {
  ++revision;
  clearTimeout(timer);
  queued = false;
  recognition?.abort();
  recognition = null;
};
byId("findForm").onsubmit = event => {
  event.preventDefault();
  if (!byId("showMatches").disabled) findGames(findInput.value);
};
byId("voice").onclick = () => {
  if (recognition) {recognition.stop(); return;}
  findInput.focus();
  const hint = byId("voiceHint");
  const keyboardHint = "Use the microphone on your keyboard to dictate a title.";
  hint.textContent = keyboardHint;
  const Speech = window.SpeechRecognition || window.webkitSpeechRecognition;
  if (!Speech || !("processLocally" in Speech.prototype)) return;
  try {
    const speech = new Speech();
    recognition = speech;
    speech.processLocally = true;
    speech.lang = document.documentElement.lang;
    speech.onstart = () => {hint.textContent = "Listening…";};
    speech.onresult = event => {
      if (!finder.open || recognition !== speech) return;
      findInput.value = event.results[0][0].transcript.slice(0, 100);
      hint.textContent = "";
      updateSearch();
    };
    speech.onerror = () => {hint.textContent = keyboardHint;};
    speech.onend = () => {
      if (recognition === speech) recognition = null;
      if (hint.textContent === "Listening…") hint.textContent = "";
    };
    speech.start();
  } catch {recognition = null;}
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
