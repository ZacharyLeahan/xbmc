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
if (!self.caches && self.indexedDB) {
  const open = indexedDB.open("kodi-play-voice-v1", 1);
  open.onupgradeneeded = () => open.result.createObjectStore("weights");
  const database = requestResult(open).catch(() => null);
  env.useCustomCache = true;
  env.customCache = {
    async match(key) {
      const db = await database;
      if (!db) return;
      const bytes = await requestResult(db.transaction("weights").objectStore("weights").get(key));
      if (bytes) return new Response(bytes);
    },
    async put(key, response) {
      const db = await database;
      if (!db) return;
      const bytes = await response.arrayBuffer();
      const tx = db.transaction("weights", "readwrite");
      await requestResult(tx.objectStore("weights").put(bytes, key));
    }
  };
}

let load;
self.onmessage = async ({data:{id, text}}) => {
  try {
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
