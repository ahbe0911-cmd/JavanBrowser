"use strict";
for (const label of document.querySelectorAll(".appVersion"))
  label.textContent = window.javanBridge?.getAppVersion?.() || "—";
if(new URLSearchParams(window.location.search).get("view")==="sidebar"){
  document.body.dataset.mode="sidebar";
const CATEGORIES=[
{name:"سامانه‌های دولتی",tone:"blue",icon:"landmark"},
{name:"خدمات بانکی",tone:"green",icon:"bank"},
{name:"بیمه و تأمین اجتماعی",tone:"teal",icon:"shield"},
{name:"مالیات و امور اقتصادی",tone:"amber",icon:"receipt"},
{name:"سامانه‌های قضایی",tone:"violet",icon:"scale"},
{name:"آموزش و دانشگاه",tone:"cyan",icon:"graduation"},
{name:"خدمات خودرو",tone:"orange",icon:"car"},
{name:"ثبت احوال و پست",tone:"pink",icon:"mail"},
{name:"سایر خدمات",tone:"slate",icon:"grid"}];
const DEFAULTS=[
{id:"gov",name:"پنجره ملی خدمات دولت",url:"https://my.gov.ir",category:"سامانه‌های دولتی",icon:"🏛️",favorite:true},
{id:"adliran",name:"عدل ایران و ثنا",url:"https://adliran.ir",category:"سامانه‌های قضایی",icon:"⚖️",favorite:true},
{id:"tamin",name:"تأمین اجتماعی",url:"https://es.tamin.ir",category:"بیمه و تأمین اجتماعی",icon:"🩺",favorite:true},
{id:"tax",name:"درگاه ملی خدمات مالیات",url:"https://my.tax.gov.ir",category:"مالیات و امور اقتصادی",icon:"🧾",favorite:true},
{id:"sanjesh",name:"سازمان سنجش",url:"https://sanjesh.org",category:"آموزش و دانشگاه",icon:"🎓",favorite:false},
{id:"medu",name:"پنجره واحد آموزش و پرورش",url:"https://my.medu.ir",category:"آموزش و دانشگاه",icon:"📚",favorite:false},
{id:"sakha",name:"سامانه سخا پلیس",url:"https://sakha.epolice.ir",category:"خدمات خودرو",icon:"🚘",favorite:false},
{id:"post",name:"دریافت گواهی کد پستی",url:"https://gnaf2.post.ir",category:"ثبت احوال و پست",icon:"📮",favorite:false},
{id:"cbi",name:"بانک مرکزی",url:"https://www.cbi.ir",category:"خدمات بانکی",icon:"🏦",favorite:false}];
const $=id=>document.getElementById(id);
const bridge = window.javanBridge;
if (bridge?.operatorRequest) {
  let seq = 0;
  const waiting = new Map();
  window.javanResult = (id, result) => {
    const pending = waiting.get(id);
    if (!pending) return;
    waiting.delete(id);
    clearTimeout(pending.timer);
    if (result.ok) pending.resolve(result);
    else pending.reject(new Error("عملیات انجام نشد. ورودی‌ها و صفحه فعال را بررسی کنید."));
  };
  function request(command, fields = {}) {
    return new Promise((resolve, reject) => {
      const id = ++seq;
      const timer = setTimeout(() => {
        waiting.delete(id);
        reject(new Error("پاسخی دریافت نشد. پیش از تلاش مجدد، نتیجه را بررسی کنید."));
      }, 15000);
      waiting.set(id, {resolve, reject, timer});
      bridge.operatorRequest(id, JSON.stringify({...fields, command}));
    });
  }
  for (const command of ["listCustomers","listTariffs","getDailyReport","backupDatabase"])
    bridge[command] = () => request(command);
  for (const command of ["saveCustomer","saveTariff","recordTransaction"])
    bridge[command] = data => request(command, typeof data === "string" ? JSON.parse(data) : data);
  bridge.deleteCustomer = id => request("deleteCustomer",{id});
  bridge.autofillCustomer = async id => {
    const {url} = await request("getFillTarget");
    if (!confirm("اطلاعات مشتری در فرم‌های این سایت وارد شود؟\n" + new URL(url).origin)) return false;
    return request("autofillCustomer",{id,url});
  };
  bridge.getLicenseStatus = () => request("getLicenseStatus");
  bridge.activateLicense = token => request("activateLicense",{token});
  async function licenseStatus() {
    const info = await bridge.getLicenseStatus();
    const label = {trial:"آزمایشی",active:"فعال",grace:"مهلت ۷ روزه",expired:"منقضی"}[info.state];
    $("licenseBadge").textContent = label;
    $("licenseInfo").textContent = !info.configured ? "نسخه آزمایشی، بدون کلید عمومی صادرکننده" :
      [label, info.cafe, info.expiry].filter(Boolean).join(" · ");
    $("hardware").value = info.hardware;
    $("licenseForm").hidden = !info.configured;
  }
  const status = $("opStatus");
  licenseStatus().catch(()=>{$("licenseBadge").textContent="نامشخص";});
  bind("licenseForm","submit",async()=>{
    await bridge.activateLicense($("licenseToken").value.trim());
    $("licenseForm").reset();
    await licenseStatus();
  });
  const amount = value => BigInt(value).toLocaleString("fa-IR");
  const options = (select, items, label) => {
    select.replaceChildren(...items.map(item => new Option(label(item), String(item.id))));
    if (!items.length) select.add(new Option("موردی ثبت نشده", ""));
  };
  async function refresh(panel) {
    if (panel === "settings") await licenseStatus();
    if (panel === "customers") {
      const {items} = await bridge.listCustomers();
      options($("customerList"),items,x=>x.name);
      $("deleteCustomer").disabled = $("fillCustomer").disabled = !items.length;
    } else if (panel === "billing") {
      const {items} = await bridge.listTariffs();
      options($("tariffList"),items,x=>x.title+" · "+amount(x.price)+" ریال");
      const report = await bridge.getDailyReport();
      $("report").textContent = "امروز، "+amount(report.count)+" خدمت · "+amount(report.total)+" ریال";
    }
  }
  function bind(id, event, action) {
    $(id).addEventListener(event, async e => {
      e.preventDefault();
      const control = e.submitter || e.currentTarget;
      if (control.disabled) return;
      control.disabled = true;
      status.textContent = "";
      try { await action(); }
      catch (error) { status.textContent = error.message; }
      finally { control.disabled = false; }
    });
  }
  async function show(panel) {
    for (const tab of $("operator").querySelectorAll("[data-panel]")) {
      const active = panel === tab.dataset.panel;
      $(tab.dataset.panel).hidden = !active;
      tab.setAttribute("aria-pressed", String(active));
    }
    status.textContent = "";
    await refresh(panel);
  }
  for (const tab of $("operator").querySelectorAll("[data-panel]"))
    tab.onclick = () => show(tab.dataset.panel).catch(e=>{status.textContent=e.message;});
  bind("operatorOpen","click",async()=>{ $("operator").showModal(); await show("customers"); });
  $("operatorClose").onclick = () => $("operator").close();
  $("operator").onclose = () => {
    $("customerForm").reset();
    $("paymentForm").reset();
    $("customerList").replaceChildren();
  };
  bind("fillCustomer","click",async()=>{
    if (await bridge.autofillCustomer(Number($("customerList").value)))
      status.textContent = "درخواست تکمیل ارسال شد. اطلاعات فرم را پیش از ثبت بررسی کنید.";
  });
  bind("deleteCustomer","click",async()=>{
    if (!$("customerList").value || !confirm("مشخصات مشتری انتخاب‌شده حذف شود؟")) return;
    await bridge.deleteCustomer(Number($("customerList").value));
    await refresh("customers");
  });
  for (const [id,command,panel] of [["customerForm","saveCustomer","customers"],["tariffForm","saveTariff","billing"],["paymentForm","recordTransaction","billing"]]) {
    bind(id,"submit",async()=>{
      const data = Object.fromEntries(new FormData($(id)));
      for (const key of Object.keys(data)) data[key] = data[key].trim();
      if (id === "paymentForm") data.tariffId = Number($("tariffList").value);
      await bridge[command](data);
      $(id).reset();
      status.textContent = "ثبت شد.";
      await refresh(panel);
    });
  }
  bind("dbBackup","click",async()=>{
    const result = await bridge.backupDatabase();
    status.textContent = "پشتیبان ذخیره شد — " + result.path;
  });
}

const ICONS={
landmark:'<path d="M3 10h18M5 10v9m4-9v9m6-9v9m4-9v9M3 21h18M12 3 2 8h20L12 3Z"/>',
bank:'<path d="m3 9 9-6 9 6M4 10h16M5 10v8m4-8v8m6-8v8m4-8v8M3 21h18"/>',
shield:'<path d="M12 22s8-4 8-11V5l-8-3-8 3v6c0 7 8 11 8 11Z"/><path d="m9 12 2 2 4-4"/>',
receipt:'<path d="M4 3h16v18l-4-2-4 2-4-2-4 2V3Z"/><path d="M8 8h8M8 12h8M8 16h4"/>',
scale:'<path d="M12 3v18M5 6h14M7 6l-4 7h8L7 6Zm10 0-4 7h8l-4-7ZM5 21h14"/>',
graduation:'<path d="m2 10 10-6 10 6-10 6L2 10Z"/><path d="M6 13v5c4 3 8 3 12 0v-5m4-3v7"/>',
car:'<path d="m5 11 1.5-5h11L19 11M3 11h18l-1 8H4l-1-8Z"/><path d="M6 15h.01M18 15h.01M7 19v2m10-2v2"/>',
mail:'<rect x="3" y="5" width="18" height="14" rx="2"/><path d="m3 7 9 6 9-6"/>',
grid:'<rect x="3" y="3" width="7" height="7" rx="1"/><rect x="14" y="3" width="7" height="7" rx="1"/><rect x="3" y="14" width="7" height="7" rx="1"/><rect x="14" y="14" width="7" height="7" rx="1"/>'
};
const TONES={blue:["#82a5ff","#82a5ff1c"],green:["#6dd5a2","#6dd5a21c"],teal:["#68d7cb","#68d7cb1c"],amber:["#e8bd70","#e8bd701c"],violet:["#b69aff","#b69aff1c"],cyan:["#70cce8","#70cce81c"],orange:["#efa46e","#efa46e1c"],pink:["#e995b9","#e995b91c"],slate:["#a5b4c9","#a5b4c91c"]};
const $svg=(name)=>'<svg viewBox="0 0 24 24" aria-hidden="true">'+(ICONS[name]||ICONS.grid)+'</svg>';
function load(key,fallback){try{const raw=localStorage.getItem(key);return raw?JSON.parse(raw):fallback}catch(_){return fallback}}
function save(key,value){try{localStorage.setItem(key,JSON.stringify(value))}catch(_){toast("ذخیره‌سازی در این محیط در دسترس نیست.")}}
function normalizeUrl(raw){let value=String(raw||"").trim();if(!value)return "";if(!/^https?:\/\//i.test(value))value="https://"+value.replace(/^\/+/, "");try{const url=new URL(value);return url.protocol==="http:"||url.protocol==="https:"?url.href:""}catch(_){return ""}}
function host(url){try{return new URL(url).hostname.replace(/^www\./,"")}catch(_){return url}}
let sites=load("javan_systems_v2",null);
if(!Array.isArray(sites)){const old=load("javan_systems",null);sites=Array.isArray(old)?old.map(s=>Object.assign({icon:"🌐",favorite:false},s)):DEFAULTS.slice();save("javan_systems_v2",sites)}
let recent=[];
try { localStorage.removeItem("javan_recent_v2"); } catch {}
const idm = $("useIdm");
window.onIdmSetting = (enabled, ok) => {
  idm.checked = enabled;
  idm.disabled = false;
  if (!ok) toast("ذخیره تنظیم دانلود انجام نشد.");
};
idm.addEventListener("change", () => {
  idm.disabled = true;
  window.javanBridge.idmSetting(idm.checked);
});
window.javanBridge?.idmSetting?.();
let view="all",editingId=null,toastTimer=null;
function toast(message){$("toast").textContent=message;$("toast").classList.add("show");clearTimeout(toastTimer);toastTimer=setTimeout(()=>$("toast").classList.remove("show"),2200)}
function categoryTone(category){const c=CATEGORIES.find(x=>x.name===category);return TONES[c?c.tone:"slate"]}
function categoryIcon(category){const c=CATEGORIES.find(x=>x.name===category);return $svg(c?c.icon:"grid")}
function addRecent(id){recent=[id,...recent.filter(x=>String(x)!==String(id))].slice(0,12)}
function openSite(site){addRecent(site.id);if(window.javanBridge&&typeof window.javanBridge.navigateMain==="function"){window.javanBridge.navigateMain(site.url)}else{toast("ارتباط با پنجره اصلی مرورگر برقرار نیست.")}if(view==="recent")render()}
function makeAction(label,symbol,cls,handler){const b=document.createElement("button");b.type="button";b.className="site-action "+cls;b.textContent=symbol;b.title=label;b.setAttribute("aria-label",label);b.onclick=event=>{event.stopPropagation();handler()};return b}
function makeSiteRow(site){
 const row=document.createElement("div");row.className="site-row";
 const open=document.createElement("button");open.type="button";open.className="site-open";open.onclick=()=>openSite(site);
 let timer;
 const warm=()=>{
   clearTimeout(timer);
   timer=setTimeout(()=>{
     if(open.isConnected)window.javanBridge?.warmSite?.(site.url);
   },100);
 };
 open.onpointerenter=warm;
 open.onfocus=warm;
 open.onpointerleave=open.onblur=open.onpointerdown=()=>clearTimeout(timer);
 const icon=document.createElement("span");icon.className="site-symbol";icon.textContent=site.icon||"🌐";const tone=categoryTone(site.category);icon.style.setProperty("--site-tone",tone[0]);icon.style.setProperty("--site-tone-bg",tone[1]);
 const copy=document.createElement("span");copy.className="site-copy";const name=document.createElement("b");name.textContent=site.name;const domain=document.createElement("small");domain.textContent=host(site.url);copy.append(name,domain);open.append(icon,copy);
 const actions=document.createElement("div");actions.className="site-actions";
 actions.append(makeAction("نشانک",site.favorite?"★":"☆","favorite"+(site.favorite?" active":""),()=>{site.favorite=!site.favorite;persist();render()}));
 actions.append(makeAction("ویرایش","✎","edit",()=>openModal(site)));
 actions.append(makeAction("حذف","×","delete",()=>{if(!confirm("سامانه «"+site.name+"» حذف شود؟"))return;sites=sites.filter(x=>String(x.id)!==String(site.id));recent=recent.filter(x=>String(x)!==String(site.id));persist();render();toast("سامانه حذف شد.")}));
 row.append(open,actions);return row;
}
function persist(){save("javan_systems_v2",sites)}
function getFilteredSites(){
 let list=sites.slice();
 if(view==="favorites")list=list.filter(s=>s.favorite);
 if(view==="recent")list=recent.map(id=>sites.find(s=>String(s.id)===String(id))).filter(Boolean);
 const q=$("siteSearch").value.trim().toLocaleLowerCase();
 if(q)list=list.filter(s=>(s.name+" "+s.url+" "+s.category).toLocaleLowerCase().includes(q));
 return list;
}
function render(){
 const list=getFilteredSites(),root=$("categoryList");root.textContent="";
 $("favoriteCount").textContent=String(sites.filter(s=>s.favorite).length).replace(/\d/g,d=>"۰۱۲۳۴۵۶۷۸۹"[Number(d)]);
 $("siteCount").textContent=String(list.length).replace(/\d/g,d=>"۰۱۲۳۴۵۶۷۸۹"[Number(d)])+" سامانه";
 $("listTitle").textContent=view==="favorites"?"سامانه‌های نشان‌شده":view==="recent"?"آخرین بازدیدها":"دسته‌بندی خدمات";
 document.querySelectorAll("[data-view]").forEach(b=>b.classList.toggle("active",b.dataset.view===view));
 if(!list.length){const empty=document.createElement("div");empty.className="empty-state";empty.textContent=view==="recent"?"هنوز سامانه‌ای بازدید نشده است.":"سامانه‌ای با این مشخصات پیدا نشد.";root.appendChild(empty);return}
 let groups=[];
 if(view==="recent")groups=[{name:"بازدیدهای اخیر",tone:"slate",icon:"grid",items:list}];
 else if(view==="favorites")groups=[{name:"نشانک‌های شما",tone:"amber",icon:"grid",items:list}];
 else groups=CATEGORIES.map(c=>Object.assign({},c,{items:list.filter(s=>s.category===c.name)})).filter(c=>c.items.length);
 groups.forEach((group,index)=>{
   const block=document.createElement("section");block.className="category-block"+(index===0?" open":"");
   const head=document.createElement("button");head.type="button";head.className="category-head";
   const icon=document.createElement("span");icon.className="category-icon";const tone=TONES[group.tone||"slate"];icon.style.setProperty("--tone",tone[0]);icon.style.setProperty("--tone-bg",tone[1]);icon.innerHTML=group.icon==="grid"&&group.tone==="amber"?"<span>★</span>":$svg(group.icon);
   const title=document.createElement("span");title.className="category-title";const b=document.createElement("b");b.textContent=group.name;const small=document.createElement("small");small.textContent=group.items.length+" سامانه";title.append(b,small);
   const count=document.createElement("span");count.className="category-count";count.textContent=String(group.items.length).replace(/\d/g,d=>"۰۱۲۳۴۵۶۷۸۹"[Number(d)]);
   const chevron=document.createElement("span");chevron.className="category-chevron";chevron.textContent="⌄";
   head.append(icon,title,count,chevron);
   const items=document.createElement("div");items.className="category-sites";group.items.forEach(site=>items.appendChild(makeSiteRow(site)));
   head.onclick=()=>block.classList.toggle("open");block.append(head,items);root.appendChild(block);
 });
}
function openModal(site){
 editingId=site?site.id:null;$("modalTitle").textContent=site?"ویرایش سامانه":"افزودن سامانه جدید";
 $("siteName").value=site?site.name:"";$("siteUrl").value=site?site.url:"";$("siteCategory").value=site?site.category:"سایر خدمات";$("siteIcon").value=site?site.icon||"🌐":"🌐";$("siteModal").hidden=false;$("siteName").focus();
}
function closeModal(){$("siteModal").hidden=true;$("siteForm").reset();editingId=null}
function initCategorySelect(){const select=$("siteCategory");CATEGORIES.forEach(c=>{const option=document.createElement("option");option.value=c.name;option.textContent=c.name;select.appendChild(option)})}
$("siteForm").addEventListener("submit",event=>{
 event.preventDefault();const name=$("siteName").value.trim(),url=normalizeUrl($("siteUrl").value);
 if(!name||!url){toast("نام یا آدرس سامانه معتبر نیست.");return}
 const data={name,url,category:$("siteCategory").value,icon:$("siteIcon").value.trim()||"🌐"};
 if(editingId!==null){const target=sites.find(s=>String(s.id)===String(editingId));if(target)Object.assign(target,data);toast("تغییرات ذخیره شد.")}
 else{sites.push(Object.assign({id:"custom-"+Date.now(),favorite:false},data));toast("سامانه جدید اضافه شد.")}
 persist();closeModal();render();
});
$("addSiteBtn").onclick=()=>openModal(null);$("closeModal").onclick=closeModal;$("cancelModal").onclick=closeModal;
$("siteModal").onclick=event=>{if(event.target===$("siteModal"))closeModal()};
$("siteSearch").addEventListener("input",render);
document.querySelectorAll("[data-view]").forEach(button=>button.addEventListener("click",()=>{view=button.dataset.view;$("siteSearch").value="";render()}));
$("backupBtn").onclick=()=>{
 const blob=new Blob([JSON.stringify({version:2,systems:sites},null,2)],{type:"application/json"});
 const url=URL.createObjectURL(blob),a=document.createElement("a");a.href=url;a.download="javan-browser-sites-backup.json";document.body.appendChild(a);a.click();a.remove();URL.revokeObjectURL(url);toast("فایل پشتیبان آماده شد.");
};
$("restoreBtn").onclick=()=>$("restoreFile").click();
$("restoreFile").onchange=event=>{
 const file=event.target.files&&event.target.files[0];if(!file)return;
 const reader=new FileReader();reader.onload=()=>{
  try{const data=JSON.parse(String(reader.result||""));if(!Array.isArray(data.systems))throw new Error("invalid");
   const valid=data.systems.filter(s=>s&&typeof s.name==="string"&&normalizeUrl(s.url)).map(s=>Object.assign({},s,{url:normalizeUrl(s.url),favorite:!!s.favorite,icon:s.icon||"🌐"}));
   if(!confirm("پشتیبان شامل "+valid.length+" سامانه است. فهرست فعلی جایگزین شود؟"))return;
   sites=valid;recent=[];persist();render();toast("پشتیبان بازیابی شد.");
  }catch(_){toast("فایل پشتیبان معتبر نیست.")}event.target.value="";
 };reader.readAsText(file);
};
window.siteResetDone = ok => {
  $("clearSessionBtn").disabled = false;
  if (!ok) return toast("نشست قبلی هنوز باز است. دوباره تلاش کنید.");
  recent = [];
  view = "all";
  $("siteSearch").value = "";
  $("customerForm").reset();
  $("paymentForm").reset();
  $("customerList").replaceChildren();
  if ($("operator").open) $("operator").close();
  render();
  toast("نشست سایت‌ها پایان یافت. پیام‌رسان‌ها باز ماندند.");
};
$("clearSessionBtn").onclick = () => {
  if (!confirm("تمام تب‌ها و ورودهای سایت‌ها پاک شوند؟\nروبیکا، ایتا و شاد باز می‌مانند و مشتری بعدی به حساب‌های باز دسترسی دارد.")) return;
  if (!window.javanBridge?.clearCustomerSession) return toast("ارتباط با مرورگر برقرار نیست.");
  $("clearSessionBtn").disabled = true;
  window.javanBridge.clearCustomerSession();
};
initCategorySelect();render();
const messengerBar=document.createElement("section");
messengerBar.setAttribute("aria-label","پیام‌رسان‌های ایرانی");
messengerBar.className="messengers";
for(const [name,url,color] of [["روبیکا","https://web.rubika.ir/","#497de8"],["ایتا","https://web.eitaa.com/","#c76b16"],["شاد","https://web.shad.ir/","#16856e"]]){
 const button=document.createElement("button");
 button.type="button";button.textContent=name;button.title=url;
 button.style.setProperty("--brand",color);
 button.title=name+" · با پایان نشست سایت‌ها باز می‌ماند";
 button.onclick=()=>{if(window.javanBridge&&typeof window.javanBridge.navigateMain==="function")window.javanBridge.navigateMain(url);else toast("ارتباط با مرورگر برقرار نیست.")};
 messengerBar.appendChild(button);
}
$("siteSearch").closest(".sidebar-tools").prepend(messengerBar);

}else{
  document.body.dataset.mode="home";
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

}
