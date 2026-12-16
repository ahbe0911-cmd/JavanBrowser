"use strict";
const $=id=>document.getElementById(id);
function normalizeAddress(raw){
  let value=String(raw||"").trim();
  if(!value)return "";
  if(!/^https?:\/\//i.test(value))value="https://"+value.replace(/^\/+/, "");
  try{const parsed=new URL(value);return parsed.protocol==="http:"||parsed.protocol==="https:"?parsed.href:""}catch(_){return ""}
}
$("searchForm").addEventListener("submit",event=>{
  event.preventDefault();
  const query=$("searchInput").value.trim();
  if(!query)return;
  const isAddress=/^(https?:\/\/|www\.)/i.test(query)||/^[\w.-]+\.[a-z]{2,}(\/.*)?$/i.test(query);
  if(isAddress){const url=normalizeAddress(query);if(url)window.location.href=url;return}
  window.location.href="https://www.google.com/search?q="+encodeURIComponent(query);
});
function updateClock(){
  const now=new Date();
  $("clock").textContent=now.toLocaleTimeString("fa-IR",{hour:"2-digit",minute:"2-digit"});
  $("jalaliDate").textContent=new Intl.DateTimeFormat("fa-IR-u-ca-persian",{weekday:"short",day:"numeric",month:"long"}).format(now);
}
updateClock();setInterval(updateClock,20000);
window.addEventListener("DOMContentLoaded",()=>$("searchInput").focus());
