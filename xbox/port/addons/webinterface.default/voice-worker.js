// Run inference outside the UI thread. The Xbox serves all model and runtime files.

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
async function readAsset(key) {
  const db = await database;
  return db && requestResult(db.transaction("weights").objectStore("weights").get(key)).catch(() => null);
}
async function saveAsset(key, bytes) {
  const db = await database;
  if (!db) return;
  try {
    await requestResult(db.transaction("weights", "readwrite").objectStore("weights").put(bytes, key));
  } catch {} // Full or temporary storage still allows inference in this session.
}
async function asset(key) {
  const cached = await readAsset(key);
  if (cached) return cached;
  let bytes;
  if (Object.hasOwn(weights, key)) {
    const buffer = new Uint8Array(weights[key]);
    const size = 2 * 1024 * 1024;
    for (let offset = 0; offset < buffer.length; offset += size) {
      const url = key.replace(/\.onnx$/, "." + String(offset / size).padStart(3, "0"));
      const expected = Math.min(size, buffer.length - offset);
      const part = await fetchPart(url, expected).catch(() => fetchPart(url, expected));
      buffer.set(part, offset);
      received += part.length;
      self.postMessage({id:currentId, megabytes:Math.floor(received / 1000000)});
    }
    bytes = buffer.buffer;
  } else {
    const response = await fetch(key);
    if (!response.ok) throw Error("Model file unavailable");
    bytes = await response.arrayBuffer();
  }
  await saveAsset(key, bytes);
  return bytes;
}

async function loadModel() {
  const base = "/voice-v1/";
  // Minimal WebAssembly function using v128. Pick the same single-thread runtime
  // that ONNX will instantiate, so we only transfer one binary to the phone.
  const simd = WebAssembly.validate(new Uint8Array([
    0,97,115,109,1,0,0,0,1,5,1,96,0,1,123,3,2,1,0,10,10,1,8,0,65,0,253,15,253,98,11
  ]));
  const wasm = simd ? "ort-wasm-simd.wasm" : "ort-wasm.wasm";
  const [script, binary] = await Promise.all([asset(base + "transformers.js"), asset(base + wasm)]);
  const scriptUrl = URL.createObjectURL(new Blob([script], {type:"application/javascript"}));
  const wasmUrl = URL.createObjectURL(new Blob([binary], {type:"application/wasm"}));
  try {
    const {env, pipeline} = await import(scriptUrl);
    env.allowRemoteModels = false;
    env.localModelPath = base;
    Object.assign(env.backends.onnx.wasm, {numThreads:1, simd, wasmPaths:{[wasm]:wasmUrl}});
    env.useBrowserCache = false;
    env.useCustomCache = true;
    env.customCache = {
      async match(key) {
        if (key.startsWith(base + "flan/")) return new Response(await asset(key));
      },
      async put() {} // asset() persists each local file as it arrives.
    };
    return await pipeline("text2text-generation", "flan");
  } finally {
    URL.revokeObjectURL(scriptUrl);
    URL.revokeObjectURL(wasmUrl);
  }
}

let load;
self.onmessage = async ({data:{id, text}}) => {
  try {
    currentId = id;
    if (!load) received = 0;
    load ||= loadModel().catch(error => {load = null; throw error;});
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
