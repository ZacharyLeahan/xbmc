// Run inference outside the UI thread. The Xbox serves all model and runtime files.
import {env, pipeline} from "/voice-v1/transformers.js";

env.allowRemoteModels = false;
env.localModelPath = "/voice-v1/";
env.backends.onnx.wasm.wasmPaths = "/voice-v1/";
env.backends.onnx.wasm.numThreads = 1;

// Cache Storage requires HTTPS. IndexedDB also works on the Xbox's LAN HTTP origin.
function requestResult(request) {
  return new Promise((resolve, reject) => {
    request.onsuccess = () => resolve(request.result);
    request.onerror = () => reject(request.error);
  });
}
let database = Promise.resolve(null);
if (self.indexedDB) {
  const open = indexedDB.open("kodi-play-voice-v1", 1);
  open.onupgradeneeded = () => open.result.createObjectStore("weights");
  database = requestResult(open).catch(() => null);
}
const weights = {
  "/voice-v1/flan/onnx/encoder_model_quantized.onnx":35759127,
  "/voice-v1/flan/onnx/decoder_model_merged_quantized.onnx":59339331
};
let currentId, received = 0;
async function fetchPart(url, expected) {
  const response = await fetch(url);
  if (!response.ok) throw Error("Model file unavailable");
  const part = new Uint8Array(await response.arrayBuffer());
  if (part.length !== expected) throw Error("Incomplete model file");
  return part;
}
env.useBrowserCache = false;
env.useCustomCache = true;
env.customCache = {
  async match(key) {
    if (!Object.hasOwn(weights, key)) return;
    const db = await database;
    const cached = db && await requestResult(db.transaction("weights").objectStore("weights").get(key)).catch(() => null);
    if (cached?.byteLength === weights[key]) return new Response(cached);
    const bytes = new Uint8Array(weights[key]);
    const size = 2 * 1024 * 1024;
    for (let offset = 0; offset < bytes.length; offset += size) {
      const url = key.replace(/\.onnx$/, "." + String(offset / size).padStart(3, "0"));
      const expected = Math.min(size, bytes.length - offset);
      const part = await fetchPart(url, expected).catch(() => fetchPart(url, expected));
      bytes.set(part, offset);
      received += part.length;
      self.postMessage({id:currentId, megabytes:Math.floor(received / 1000000)});
    }
    if (db) {
      try {
        const store = db.transaction("weights", "readwrite").objectStore("weights");
        await requestResult(store.put(bytes.buffer, key));
      } catch {} // Private browsing and full storage still allow this search.
    }
    return new Response(bytes);
  },
  async put() {} // Only the two large weight files need a persistent copy.
};

let load;
self.onmessage = async ({data:{id, text}}) => {
  try {
    currentId = id;
    if (!load) received = 0;
    load ||= pipeline("text2text-generation", "flan").catch(error => {load = null; throw error;});
    const model = await load;
    self.postMessage({id, working:true});
    const [result] = await model("Extract the game title or franchise from the request. Request: " +
      text + " Title:", {max_new_tokens:32, do_sample:false});
    const title = result.generated_text.trim().replace(/[.!?]+$/, "");
    const normalized = s => s.toLowerCase().replace(/[^\p{L}\p{N}]/gu,"");
    if (!normalized(title) || !normalized(text).includes(normalized(title)))
      throw Error("Try saying just the game title.");
    self.postMessage({id, title});
  } catch (error) {
    self.postMessage({id, error:error.message === "Try saying just the game title." ?
      error.message : "The phone could not load the voice model. You can still search by title."});
  }
};
