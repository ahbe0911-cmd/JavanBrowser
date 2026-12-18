"use strict";
const $ = id => document.getElementById(id);
const states = {running:"در حال دانلود", paused:"مکث", interrupted:"قطع شده", canceled:"لغو شد", complete:"کامل شد"};
const format = new Intl.NumberFormat("fa-IR",{maximumFractionDigits:1});
const units = ["بایت","کیلوبایت","مگابایت","گیگابایت","ترابایت"];
function size(value) {
  let i = 0;
  while (value >= 1024 && i < units.length - 1) { value /= 1024; i++; }
  return format.format(Math.max(0,value)) + " " + units[i];
}
const active = item => ["running","paused"].includes(item.state);
let rows = [], filter = "all", noticeTimer;
const cards = new Map();
function notify(text) {
  $("notice").textContent = text;
  clearTimeout(noticeTimer);
  noticeTimer = setTimeout(() => $("notice").textContent = "", 4500);
}
function command(action, id = 0) {
  if (typeof window.downloadCommand !== "function") {
    $("empty").textContent = "مدیر دانلود را با Ctrl+J در مرورگر جوان باز کنید.";
    return;
  }
  window.downloadCommand(action,id);
}
function paint() {
  $("active").textContent = format.format(rows.filter(active).length);
  $("done").textContent = format.format(rows.filter(x => x.state === "complete").length);
  $("speed").textContent = size(rows.reduce((sum,x) => sum + x.speed,0)) + " بر ثانیه";
  $("clear").disabled = !rows.some(x => !active(x));
  const query = document.querySelector("input").value.toLowerCase().trim();
  const visible = new Set();
  for (const item of rows) {
    if (filter === "pending" && !active(item)) continue;
    if (filter === "complete" && item.state !== "complete") continue;
    if (!item.name.toLowerCase().includes(query)) continue;
    visible.add(item.id);
    let card = cards.get(item.id);
    if (!card) {
      card = $("row").content.firstElementChild.cloneNode(true);
      cards.set(item.id,card);
      card.dataset.id = item.id;
      $("list").insertBefore(card, $("list").children[visible.size-1] || null);
    }
    card.dataset.state = item.state;
    card.querySelector("bdi").textContent = item.name.replace(/[\u202a-\u202e\u2066-\u2069]/g,"") || "در حال تعیین نام فایل…";
    const progress = card.querySelector("progress");
    const known = item.percent >= 0;
    if (known) progress.value = item.percent;
    else if (item.state === "running") progress.removeAttribute("value");
    else progress.value = 0;
    card.querySelector(".state").textContent = states[item.state] + (known ? " · " + format.format(item.percent) + "٪" : "");
    const details = [size(item.bytes) + (item.total > 0 ? " از " + size(item.total) : "")];
    if (item.state === "running") {
      details.push(size(item.speed) + " بر ثانیه");
      if (item.speed > 0 && item.total > item.bytes) {
        const seconds = Math.ceil((item.total-item.bytes)/item.speed);
        details.push("حدود " + (seconds < 60 ? format.format(seconds)+" ثانیه" : format.format(Math.ceil(seconds/60))+" دقیقه"));
      }
    }
    card.querySelector(".meta").textContent = details.join("  ·  ");
    card.querySelector("[data-action=pause]").hidden = item.state !== "running";
    const resume = card.querySelector("[data-action=resume]");
    resume.hidden = !["paused","interrupted"].includes(item.state);
    resume.textContent = item.state === "paused" ? "ادامه" : "تلاش برای ادامه";
    card.querySelector("[data-action=cancel]").hidden = !active(item);
  }
  for (const [id,card] of cards) {
    if (!visible.has(id)) { card.remove(); cards.delete(id); }
  }
  $("empty").hidden = visible.size > 0;
  $("empty").textContent = rows.length ? "فایلی با این مشخصات پیدا نشد." : "هنوز در این نشست فایلی دانلود نکرده‌اید.";
}
window.renderDownloads = raw => { rows = JSON.parse(raw); paint(); };
$("list").onclick = event => {
  const button = event.target.closest("[data-action]");
  if (!button) return;
  const id = Number(button.closest("article").dataset.id);
  const action = button.dataset.action;
  if (action === "cancel" && !confirm("دانلود این فایل لغو شود؟")) return;
  if (action === "resume" && rows.some(x => x.id === id && x.state === "interrupted"))
    notify("ادامهٔ دانلود قطع‌شده به پشتیبانی سرور و مرورگر بستگی دارد.");
  command(action,id);
};
$("clear").onclick = () => {
  if (confirm("سوابق دانلودهای پایان‌یافته و قطع‌شده پاک شود؟ فایل‌ها روی دستگاه باقی می‌مانند.")) command("clear");
};
document.querySelector("input").oninput = paint;
document.querySelectorAll("[data-filter]").forEach(button => button.onclick = () => {
  filter = button.dataset.filter;
  document.querySelectorAll("[data-filter]").forEach(b => b.setAttribute("aria-pressed",String(b === button)));
  paint();
});
function refresh() { if (!document.hidden) command("list"); }
document.addEventListener("visibilitychange",refresh);
refresh();
setInterval(refresh,600);
