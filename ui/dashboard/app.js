if(new URLSearchParams(window.location.search).get("view")==="sidebar"){
  document.body.dataset.mode="sidebar";
"use strict";
const CATEGORIES=[
{name:"سامانه‌های دولتی",tone:"blue",icon:"landmark"},
{name:"خدمات بانکی",tone:"green",icon:"bank"},
{name:"بیمه و تأمین اجتماعی",tone:"teal",icon:"shield"},
{name:"مالیات و امور اقتصادی",tone:"amber",icon:"receipt"},
{name:"سامانه‌های قضایی",tone:"violet",icon:"scale"},
{name:"آموزش و دانشگاه",tone:"cyan",icon:"graduation"},
{name:"خدمات خودرو",tone:"orange",icon:"car"},
{name:"ثبت احوال و پست",tone:"pink",icon:"mail"},
{name:"املاک و مسکن",tone:"teal",icon:"landmark"},
{name:"کسب‌وکار و مجوزها",tone:"amber",icon:"receipt"},
{"name":"کار و رفاه اجتماعی","icon":"shield","tone":"teal"},
{"name":"بورس و سرمایه","icon":"receipt","tone":"green"},
{"name":"بازنشستگان","icon":"shield","tone":"blue"},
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
{id:"cbi",name:"بانک مرکزی",url:"https://www.cbi.ir",category:"خدمات بانکی",icon:"🏦",favorite:false},
{"id":"plate","name":"نوبت تعویض پلاک","url":"https://nobatdehi.epolice.ir/P10/","category":"خدمات خودرو","icon":"🚘","favorite":false},
{"id":"ikco","name":"ایران خودرو","url":"https://esale.ikco.ir/","category":"خدمات خودرو","icon":"🚘","favorite":false},
{"id":"saipa","name":"سایپا","url":"https://saipa.iranecar.com/public/home","category":"خدمات خودرو","icon":"🚘","favorite":false},
{"id":"loan","name":"وام ازدواج و فرزندآوری","url":"https://ve.cbi.ir/","category":"خدمات بانکی","icon":"🏦","favorite":false},
{"id":"hesam","name":"سامانه حسام","url":"https://hesam.cis.centralbank.ir/","category":"خدمات بانکی","icon":"🏦","favorite":false},
{"id":"samt","name":"خدمات کارفرمایان تأمین اجتماعی","url":"https://samt.tamin.ir/portal/login","category":"بیمه و تأمین اجتماعی","icon":"🛡️","favorite":false},
{"id":"sport","name":"بیمه ورزشی","url":"https://athlete.ifsm.ir/login","category":"بیمه و تأمین اجتماعی","icon":"🛡️","favorite":false},
{"id":"azmoon","name":"آزمون دانشگاه آزاد","url":"https://azmoon.iau.ir/","category":"آموزش و دانشگاه","icon":"🎓","favorite":false},
{"id":"amlak","name":"املاک و اسکان","url":"https://amlak.mrud.ir/","category":"املاک و مسکن","icon":"🏠","favorite":false},
{"id":"mojavez","name":"درگاه ملی مجوزها","url":"https://mojavez.ir/","category":"کسب‌وکار و مجوزها","icon":"📋","favorite":false},
{"id":"identity","name":"سازمان ثبت احوال","url":"https://sabteahval.ir/","category":"ثبت احوال و پست","icon":"📮","favorite":false},
{"id":"sana","name":"سامانه ثنا","url":"https://sana.adliran.ir/","category":"سامانه‌های قضایی","icon":"⚖️","favorite":false}];
DEFAULTS.push({"id":"labor","name":"روابط کار","url":"https://srk.mcls.gov.ir/","category":"کار و رفاه اجتماعی","icon":"🛡️","favorite":false},
{"id":"homejobs","name":"مشاغل خانگی","url":"https://smkh.mcls.gov.ir/","category":"کار و رفاه اجتماعی","icon":"🛡️","favorite":false},
{"id":"welfare","name":"ارتباطات مردمی وزارت کار","url":"https://zrm.mcls.gov.ir/","category":"کار و رفاه اجتماعی","icon":"🛡️","favorite":false},
{"id":"sejam","name":"سجام","url":"https://www.sejam.ir/","category":"بورس و سرمایه","icon":"📈","favorite":false},
{"id":"ddn","name":"درگاه ذینفعان بازار سرمایه","url":"https://ddn.csdiran.ir/","category":"بورس و سرمایه","icon":"📈","favorite":false},
{"id":"cspf","name":"صندوق بازنشستگی کشوری","url":"https://www.cspf.ir/","category":"بازنشستگان","icon":"👤","favorite":false},
{"id":"sajad","name":"سجاد امور دانشجویان","url":"https://portal.saorg.ir/","category":"آموزش و دانشگاه","icon":"🎓","favorite":false},
{"id":"azad","name":"آموزشیار","url":"https://edu.iau.ac.ir/","category":"آموزش و دانشگاه","icon":"🎓","favorite":false},
{"id":"pnu","name":"گلستان پیام نور","url":"https://reg1.pnu.ac.ir/","category":"آموزش و دانشگاه","icon":"🎓","favorite":false},
{"id":"swf","name":"صندوق رفاه دانشجویان","url":"https://refah.swf.ir/","category":"آموزش و دانشگاه","icon":"🎓","favorite":false},
{"id":"tvto","name":"آموزش فنی و حرفه‌ای","url":"https://portaltvto.com/","category":"آموزش و دانشگاه","icon":"🎓","favorite":false},
{"id":"books","name":"کتاب درسی","url":"https://irtextbook.com/","category":"آموزش و دانشگاه","icon":"🎓","favorite":false},
{"id":"housing","name":"طرح‌های حمایتی مسکن","url":"https://saman.mrud.ir/","category":"املاک و مسکن","icon":"🏠","favorite":false},
{"id":"inbr","name":"مقررات ملی ساختمان","url":"https://inbr.ir/","category":"املاک و مسکن","icon":"🏠","favorite":false},
{"id":"asnaf","name":"نوین اصناف","url":"https://novin.iranianasnaf.ir/","category":"کسب‌وکار و مجوزها","icon":"📋","favorite":false},
{"id":"setad","name":"تدارکات الکترونیکی دولت","url":"https://setadiran.ir/","category":"کسب‌وکار و مجوزها","icon":"📋","favorite":false});
DEFAULTS.push(
{"id":"mikhak","name":"میخک – خدمات کنسولی","url":"https://mikhak.mfa.gov.ir/","category":"سامانه‌های دولتی","icon":"🌐","favorite":false,"source":"https://mikhak.mfa.gov.ir/form/landing.xhtml"},
{"id":"sabtman","name":"ثبت من – خدمات ثبت اسناد","url":"https://my.ssaa.ir/","category":"سامانه‌های قضایی","icon":"⚖️","favorite":false,"source":"https://www.taksafir.com/wp-content/uploads/2023/08/1396733622myssaa-help.pdf"},
{"id":"sahim","name":"سهیم – خدمات هویتی ثبت احوال","url":"https://sahim.sabteahval.ir/","category":"ثبت احوال و پست","icon":"🪪","favorite":false,"source":"https://sahim.sabteahval.ir/"},
{"id":"hemayat","name":"حمایت – دهک‌بندی و یارانه","url":"https://hemayat.mcls.gov.ir/","category":"کار و رفاه اجتماعی","icon":"🛡️","favorite":false,"source":"https://hemayat.mcls.gov.ir/"},
{"id":"tracking","name":"رهگیری مرسولات پستی","url":"https://tracking.post.ir/","category":"ثبت احوال و پست","icon":"📦","favorite":false,"source":"https://tracking.post.ir/"},
{"id":"ntsw","name":"سامانه جامع تجارت ایران","url":"https://www.ntsw.ir/","category":"کسب‌وکار و مجوزها","icon":"📋","favorite":false,"source":"https://www.ntsw.ir/"}
);
DEFAULTS.push(
{"id":"centinsur","name":"بیمه مرکزی – استعلام بیمه‌نامه","url":"https://www.centinsur.ir/","category":"بیمه و تأمین اجتماعی","icon":"🛡️","favorite":false},
{"id":"ihio","name":"بیمه سلامت – خدمات شهروندی","url":"https://eservices.ihio.gov.ir/esc/","category":"بیمه و تأمین اجتماعی","icon":"🩺","favorite":false},
{"id":"company","name":"ثبت شرکت‌ها – پیشخوان ثبت من","url":"https://my.ssaa.ir/portal/company","category":"کسب‌وکار و مجوزها","icon":"📋","favorite":false},
{"id":"codal","name":"کدال – اطلاع‌رسانی ناشران بورس","url":"https://www.codal.ir/","category":"بورس و سرمایه","icon":"📈","favorite":false},
{"id":"postcomplaint","name":"پیگیری شکایت پستی","url":"https://eop.post.ir/","category":"ثبت احوال و پست","icon":"📮","favorite":false},
{"id":"amriye","name":"امریه وزارت علوم","url":"https://amriye.msrt.ir/","category":"آموزش و دانشگاه","icon":"🎓","favorite":false},
{"id":"simin","name":"سیمین – سامانه هدفمندی یارانه‌ها","url":"https://simin.hadafmandi.ir/","category":"کار و رفاه اجتماعی","icon":"🛡️","favorite":false},
{"id":"travelcurrency","name":"ارز مسافرتی مرکز مبادله","url":"https://travel.ice.ir/","category":"خدمات بانکی","icon":"🏦","favorite":false},
{"id":"haj","name":"حج من – ثبت‌نام حج","url":"https://my.haj.ir/","category":"سایر خدمات","icon":"🕋","favorite":false},
{"id":"pensionservices","name":"خدمات الکترونیکی بازنشستگی کشوری","url":"https://eservices.cspf.ir/Auth-api","category":"بازنشستگان","icon":"👤","favorite":false},
{"id":"emt","name":"درخواست تأییدیه مدارک تحصیلی","url":"https://emt.medu.ir/","category":"آموزش و دانشگاه","icon":"🎓","favorite":false},
{"id":"ttac","name":"تیتک – اصالت فرآورده‌های سلامت","url":"https://www.ttac.ir/","category":"بیمه و تأمین اجتماعی","icon":"🩺","favorite":false},
{"id":"employment","name":"جست‌وجوی شغل وزارت کار","url":"https://shoghl.mcls.gov.ir/","category":"کار و رفاه اجتماعی","icon":"🛡️","favorite":false},
{"id":"khodnevis","name":"خودنویس – ثبت قرارداد املاک","url":"https://khodnevis.mrud.ir/","category":"املاک و مسکن","icon":"🏠","favorite":false},
{"id":"ncr","name":"ثبت احوال – تغییر نشانی و خانوار","url":"https://ncr.ir/","category":"ثبت احوال و پست","icon":"🪪","favorite":false},
{"id":"codesehat","name":"کد صحت مدارک دانشگاهی","url":"https://codesehat.ir/","category":"آموزش و دانشگاه","icon":"🎓","favorite":false}
);
const $=id=>document.getElementById(id);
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
function normalizeUrl(raw){let value=String(raw||"").trim();if(!value)return "";if(!/^https?:\/\//i.test(value))value="https://"+value.replace(/^\/+/, "");try{const url=new URL(value);return (url.protocol==="http:"||url.protocol==="https:")&&!url.username&&!url.password?url.href:""}catch(_){return ""}}
function host(url){try{return new URL(url).hostname.replace(/^www\./,"")}catch(_){return url}}
let view="all",editingId=null,toastTimer=null;
let sites=load("javan_systems_v2",null);
if(!Array.isArray(sites)){const old=load("javan_systems",null);sites=Array.isArray(old)?old.map(s=>Object.assign({icon:"🌐",favorite:false},s)):DEFAULTS.slice();save("javan_systems_v2",sites)}
// One-time catalog migration: preserve edits, favorites and existing custom entries.
if(load("javan_catalog_revision",0)<5){
 const ids=new Set(sites.map(s=>String(s.id)));
 const urls=new Set(sites.map(s=>normalizeUrl(s.url)));
 sites=sites.concat(DEFAULTS.filter(s=>!ids.has(String(s.id))&&!urls.has(normalizeUrl(s.url))));
 save("javan_systems_v2",sites);
 save("javan_catalog_revision",5);
}
// Recent visits are customer-session data, never persisted in the office profile.
let recent=[];try{localStorage.removeItem("javan_recent_v2")}catch(_){}
function toast(message){$("toast").textContent=message;$("toast").classList.add("show");clearTimeout(toastTimer);toastTimer=setTimeout(()=>$("toast").classList.remove("show"),2200)}
function categoryTone(category){const c=CATEGORIES.find(x=>x.name===category);return TONES[c?c.tone:"slate"]}
function categoryIcon(category){const c=CATEGORIES.find(x=>x.name===category);return $svg(c?c.icon:"grid")}
function addRecent(id){recent=[id,...recent.filter(x=>String(x)!==String(id))].slice(0,12)}
function openSite(site){addRecent(site.id);if(window.javanBridge&&typeof window.javanBridge.navigateMain==="function"){window.javanBridge.navigateMain(site.url)}else{toast("ارتباط با پنجره اصلی مرورگر برقرار نیست.")}if(view==="recent")render()}
function makeAction(label,symbol,cls,handler){const b=document.createElement("button");b.type="button";b.className="site-action "+cls;b.textContent=symbol;b.title=label;b.setAttribute("aria-label",label);b.onclick=event=>{event.stopPropagation();handler()};return b}
function makeSiteRow(site){
 const row=document.createElement("div");row.className="site-row";
 const open=document.createElement("button");open.type="button";open.className="site-open";open.onclick=()=>openSite(site);
 const icon=document.createElement("span");icon.className="site-symbol";icon.textContent=site.icon||"🌐";const tone=categoryTone(site.category);icon.style.setProperty("--site-tone",tone[0]);icon.style.setProperty("--site-tone-bg",tone[1]);
 const copy=document.createElement("span");copy.className="site-copy";const name=document.createElement("b");name.textContent=site.name;const domain=document.createElement("small");domain.textContent=host(site.url);copy.append(name,domain);open.append(icon,copy);
 const actions=document.createElement("div");actions.className="site-actions";
 actions.append(makeAction("نشانک",site.favorite?"★":"☆","favorite"+(site.favorite?" active":""),()=>{site.favorite=!site.favorite;persist();render()}));
 actions.append(makeAction("ویرایش","✎","edit",()=>openModal(site)));
 actions.append(makeAction("حذف","×","delete",()=>{if(!confirm("سامانه «"+site.name+"» حذف شود؟"))return;sites=sites.filter(x=>String(x.id)!==String(site.id));recent=recent.filter(x=>String(x)!==String(site.id));persist();render();toast("سامانه حذف شد.")}));
 row.append(open,actions);return row;
}
function persist(){save("javan_systems_v2",sites)}
function normalizeQuery(value) {
 return value.trim().toLowerCase().replace(/ي/g,"ی").replace(/ك/g,"ک").replace(/[\s‌]+/g," ");
}
function getFilteredSites(){
 let list=sites.slice();
 if(view==="favorites")list=list.filter(s=>s.favorite);
 if(view==="recent")list=recent.map(id=>sites.find(s=>String(s.id)===String(id))).filter(Boolean);
 const q=normalizeQuery($("siteSearch").value);
 if(q)list=list.filter(s=>normalizeQuery(s.name+" "+s.url+" "+s.category).includes(q));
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
   const items=document.createElement("div");items.className="category-sites";
   function expand(open) {
     if(open&&!items.childElementCount) items.append(...group.items.map(makeSiteRow));
     head.setAttribute("aria-expanded",String(open));
     block.classList.toggle("open",open);
   }
   expand(index===0||!!$("siteSearch").value.trim());
   head.onclick=()=>expand(!block.classList.contains("open"));block.append(head,items);root.appendChild(block);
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
let pendingRender=0;
$("siteSearch").addEventListener("input",()=>{
 if(!pendingRender)pendingRender=requestAnimationFrame(()=>{pendingRender=0;render()});
});
document.querySelectorAll("[data-view]").forEach(button=>button.addEventListener("click",()=>{view=button.dataset.view;$("siteSearch").value="";render()}));
$("backupBtn").onclick=()=>{
 const blob=new Blob([JSON.stringify({version:2,systems:sites},null,2)],{type:"application/json"});
 const url=URL.createObjectURL(blob),a=document.createElement("a");a.href=url;a.download="javan-browser-sites-backup.json";document.body.appendChild(a);a.click();a.remove();URL.revokeObjectURL(url);toast("فایل پشتیبان آماده شد.");
};
$("restoreBtn").onclick=()=>$("restoreFile").click();
$("restoreFile").onchange=event=>{
 const file=event.target.files&&event.target.files[0];if(!file)return;
 if(file.size>2*1024*1024){toast("حجم فایل پشتیبان بیش از حد مجاز است.");event.target.value="";return}
 const reader=new FileReader();reader.onload=()=>{
  try{const data=JSON.parse(String(reader.result||""));if(!Array.isArray(data.systems))throw new Error("invalid");
   const valid=data.systems.filter(s=>s&&typeof s.name==="string"&&normalizeUrl(s.url)).map(s=>Object.assign({},s,{url:normalizeUrl(s.url),favorite:!!s.favorite,icon:s.icon||"🌐"}));
   if(!confirm("پشتیبان شامل "+valid.length+" سامانه است. فهرست فعلی جایگزین شود؟"))return;
   sites=valid;recent=[];persist();render();toast("پشتیبان بازیابی شد.");
  }catch(_){toast("فایل پشتیبان معتبر نیست.")}event.target.value="";
 };reader.readAsText(file);
};
$("clearSessionBtn").onclick=()=>{
 if(!confirm("نشست مشتری پایان یابد و کوکی‌های آن پاک شوند؟"))return;
 if(window.javanBridge&&typeof window.javanBridge.clearCustomerSession==="function")window.javanBridge.clearCustomerSession();
 else toast("ارتباط با مرورگر برقرار نیست.");
};
initCategorySelect();render();
const messengerBar=document.createElement("section");
messengerBar.setAttribute("aria-label","پیام‌رسان‌های ایرانی");
messengerBar.className="messenger-launcher";
for(const [name,service,url,mark] of [["روبیکا","rubika","https://web.rubika.ir/","ر"],["شاد","shad","https://web.shad.ir/","ش"],["ایتا","eitaa","https://web.eitaa.com/","ا"],["بله","bale","https://web.bale.ai/","ب"]]){
 const button=document.createElement("button");
 button.type="button";button.className="messenger-launch";button.title=url;
 const icon=document.createElement("span");icon.textContent=mark;icon.className="messenger-mark";
 const label=document.createElement("span");label.textContent=name;
 button.append(icon,label);
 button.onclick=()=>{if(window.javanBridge&&typeof window.javanBridge.openMessenger==="function")window.javanBridge.openMessenger(service);else toast("ارتباط با پنجره پیام‌رسان برقرار نیست.")};
 messengerBar.appendChild(button);
}
$("siteSearch").closest(".sidebar-tools").prepend(messengerBar);

}else{
  document.body.dataset.mode="home";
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

}
