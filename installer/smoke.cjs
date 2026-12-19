"use strict";
const assert = require("node:assert/strict");
const sleep = ms => new Promise(resolve => setTimeout(resolve, ms));
async function pages() {
  const res = await fetch("http://127.0.0.1:9231/json/list");
  return (await res.json()).filter(page => page.type === "page");
}
async function evaluate(page, expression) {
  const ws = new WebSocket(page.webSocketDebuggerUrl);
  try {
    return await new Promise((resolve, reject) => {
      const timer = setTimeout(() => reject(new Error("Renderer timed out")), 10000);
      ws.onerror = () => reject(new Error("Cannot connect to renderer"));
      ws.onopen = () => ws.send(JSON.stringify({
        id: 1, method: "Runtime.evaluate",
        params: {expression, awaitPromise: true, returnByValue: true, userGesture: true}
      }));
      ws.onmessage = event => {
        const response = JSON.parse(event.data);
        if (response.id !== 1) return;
        clearTimeout(timer);
        if (response.error || response.result.exceptionDetails)
          return reject(new Error(JSON.stringify(response)));
        resolve(response.result.result.value);
      };
    });
  } finally { ws.close(); }
}

(async () => {
  const views = await pages();
  console.log("Startup targets", views.map(page => page.url));
  const home = views.find(page => page.url.endsWith("/dashboard/index.html"));
  const panel = views.find(page => page.url.endsWith("/dashboard/index.html?view=sidebar"));
  assert(home && panel, "Both customer home and operator sidebar must load");
  assert.equal(await evaluate(home, 'window.javanBridge.getAppVersion()'), "2.0.1");
  assert.equal(await evaluate(home, 'typeof window.javanBridge.operatorRequest'), "undefined");
  assert.equal(await evaluate(panel, 'document.body.dataset.mode'), "sidebar");
  const report = await evaluate(panel, 'window.javanBridge.getDailyReport()');
  assert.equal(report.total, "0");
  const license = await evaluate(panel, 'window.javanBridge.getLicenseStatus()');
  assert.match(license.hardware, /^[0-9a-f]{64}$/);
  assert.equal(license.state, "trial");
  console.log("Home, sidebar, billing and device ID verified");
  assert.equal(await evaluate(home, '!!window.open("about:blank", "_blank")'), true);
  await sleep(1200);
  const added = (await pages()).find(p => !views.some(v => v.id === p.id));
  assert(added, "Missing popup tab");
  assert.equal(await evaluate(added, 'typeof window.javanBridge'), "undefined");
  await evaluate(added, 'setTimeout(()=>window.close(),50);true');
  await sleep(1200);
  const after = await pages();
  assert(after.some(p => p.id === home.id) && after.some(p => p.id === panel.id));
  assert(!after.some(p => p.id === added.id), "Popup did not close");
  console.log("Popup creation and independent close verified");
  // Test target lifetimes offline. The runner blocks external messenger DNS.
  const messages = [];
  for (const domain of ["web.rubika.ir","web.eitaa.com","web.shad.ir"]) {
    const before = await pages();
    await evaluate(panel, 'window.javanBridge.navigateMain("https://' + domain + '/")');
    await sleep(800);
    const tab = (await pages()).find(p=>!before.some(old=>old.id === p.id));
    assert(tab, "Dedicated tab missing for " + domain);
    messages.push(tab.id);
  }
  await evaluate(panel, 'window.javanBridge.navigateMain("https://web.rubika.ir/")');
  await sleep(400);
  assert.equal((await pages()).length, after.length + 3, "Messenger shortcut opened a duplicate");
  await evaluate(panel, 'window.javanBridge.clearCustomerSession()');
  await sleep(1600);
  const reset = await pages();
  console.log("Tabs after ending site session",reset.map(p=>p.url));
  assert(!reset.some(p=>p.id === home.id), "Old customer tab survived");
  assert(reset.some(p=>p.url.endsWith("/dashboard/index.html")), "Fresh home missing");
  for (const id of [panel.id,...messages]) assert(reset.some(p=>p.id===id), "Persistent tab lost");
  console.log("All three messenger tabs and the sidebar survived website session reset");
})().catch(err => { console.error(err); process.exitCode = 1; });
