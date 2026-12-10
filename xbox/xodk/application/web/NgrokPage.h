// SPDX-License-Identifier: GPL-2.0-or-later
#pragma once
constexpr char NGROK_SETUP_HTML[] = R"HTML(<!doctype html>
<html lang="en"><meta charset="utf-8"><meta name="viewport" content="width=device-width,initial-scale=1">
<title>Remote access · Kodi</title>
<style>
*{box-sizing:border-box}body{margin:0;background:#101c24;color:#edf5f7;font:17px/1.5 system-ui,sans-serif}main{max-width:36rem;margin:auto;padding:2rem 1.25rem 5rem}h1{font-size:2rem}h2{font-size:1.25rem;margin:1.5rem 0 .5rem}
a{color:#80dbfc}label{display:block}input,textarea,button{font:inherit;border-radius:.45rem;padding:.65rem .8rem}input,textarea{width:100%;background:#182b36;color:white;border:1px solid #67818e;margin:.35rem 0}textarea{height:5rem;font:14px monospace}button{background:#9be0f6;color:#09202c;border:0;margin:.5rem .4rem .5rem 0;cursor:pointer}button:disabled{opacity:.55}section{border-top:1px solid #39505c;margin-top:1.5rem}p{margin:.6rem 0}#message{color:#ffe1a1}small{color:#c0d1d9}
</style>
<main><h1>Remote access</h1><p>Use ngrok to let your agent reach Kodi from outside your home while the Xbox is running.</p>
<form id="unlock"><h2>Pair with your Xbox</h2><label for="pin">Code from Settings → Services → Remote access → Pair a phone</label>
<input id="pin" inputmode="numeric" autocomplete="off" pattern="[0-9]{8}" maxlength="8" required><button>Pair</button></form>
<p id="message" role="status"></p>
<section id="account" hidden><h2>1. Register this Xbox</h2><p>Sign in or create an ngrok account. Choose <strong>Add SSH Key</strong> and paste the public key below. If you already registered this Xbox, continue to the domain.</p>
<textarea aria-label="Xbox public SSH key" id="pub" readonly></textarea><button data-copy="pub">Copy public key</button><a id="download" download="kodi-xbox.pub">Download .pub</a>
<p><a href="https://dashboard.ngrok.com/ssh-keys" target="_blank" rel="noreferrer">Open ngrok SSH keys ↗</a></p>
<form id="connect"><h2>2. Connect your domain</h2><p>Copy your assigned hostname from <a href="https://dashboard.ngrok.com/domains" target="_blank" rel="noreferrer">ngrok Domains ↗</a>.</p>
<label for="domain">ngrok domain</label><input id="domain" autocomplete="off" autocapitalize="none" spellcheck="false" placeholder="example.ngrok-free.dev" required><button>Enable remote MCP</button></form></section>
<section id="agent" hidden><h2>3. Add Kodi to your agent</h2><p>Choose Streamable HTTP and bearer authentication. Keep the token private.</p>
<label for="endpoint">MCP URL</label><input id="endpoint" readonly><button data-copy="endpoint">Copy URL</button>
<label for="token">Bearer token</label><input id="token" type="password" readonly><button data-copy="token">Copy token</button>
<p>Connection status: <strong id="phase"></strong></p><button id="refresh">Refresh status</button></section>
</main><script>
const el=id=>document.getElementById(id);
let code='';
async function api(path,payload) {
 const r=await fetch('/ngrok/'+path,{method:'POST',cache:'no-store',headers:{'Content-Type':'application/json','X-Kodi-Pair':code},body:JSON.stringify(payload)});
 if(r.status===403){
  el('account').hidden=true;el('agent').hidden=true;el('unlock').hidden=false;el('token').value='';
  throw Error('Check the code on the TV. If it expired, choose Pair a phone again.');
 }
 if(!r.ok)throw Error('Could not reach Kodi. Check your Wi-Fi and try again.');
 const data=await r.json();if(data.error)throw Error(data.error);return data;
}
async function busy(button,fn){button.disabled=true;try{await fn()}catch(e){el('message').textContent=e.message}finally{button.disabled=false}}
el('unlock').onsubmit=e=>{e.preventDefault();busy(e.submitter,async()=>{
 code=el('pin').value;el('message').textContent='Preparing the Xbox public key…';
 const key=await api('key',{}),state=await api('setup',{});
 el('pub').value=key.publicKey;el('download').href=URL.createObjectURL(new Blob([key.publicKey+'\n'],{type:'text/plain'}));
 el('domain').value=state.domain;el('account').hidden=false;el('unlock').hidden=true;el('message').textContent='';
})};
el('connect').onsubmit=e=>{e.preventDefault();busy(e.submitter,async()=>{
 const domain=el('domain').value.trim().toLowerCase().replace(/^https:\/\//,'').replace(/\/$/,'');
 const data=await api('setup',{domain});el('endpoint').value=data.endpoint;el('token').value=data.token;
 el('phase').textContent=data.status;el('agent').hidden=false;el('agent').scrollIntoView();el('message').textContent='';
})};
el('refresh').onclick=e=>busy(e.target,async()=>{el('phase').textContent=(await api('setup',{})).status});
document.querySelectorAll('[data-copy]').forEach(b=>b.onclick=async()=>{
 const field=el(b.dataset.copy);try{await navigator.clipboard.writeText(field.value)}catch(e){
 const masked=field.type==='password';if(masked)field.type='text';field.select();field.setSelectionRange(0,field.value.length);
 const ok=document.execCommand('copy');if(masked&&ok)field.type='password';
 if(!ok){el('message').textContent='Text selected. Use Copy on your phone.';return}}
 el('message').textContent='Copied.';
});
</script></html>)HTML";
