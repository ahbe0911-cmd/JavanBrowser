const assert = require('node:assert/strict');
const fs = require('node:fs');
const vm = require('node:vm');
const source = fs.readFileSync('ui/dashboard/app.js', 'utf8');
const html = fs.readFileSync('ui/dashboard/index.html', 'utf8');

// Minimal DOM for the sidebar's list, persistence and click handlers.
// The Windows smoke run separately checks actual layout and bridge attachment.
class Element {
  children = [];
  value = '';
  className = '';
  dataset = {};
  style = {setProperty() {}};
  attributes = {};
  get childElementCount() {return this.children.length}
  set textContent(text) {this.label = text; this.children = []}
  get textContent() {return this.label}
  append(...children) {this.children.push(...children)}
  appendChild(child) {this.append(child)}
  prepend(child) {this.children.unshift(child)}
  setAttribute(name,value) {this.attributes[name] = value}
  addEventListener(name,fn) {this['on'+name] = fn}
  closest(name) {assert.equal(name,'.sidebar-tools'); return tools}
  classList = {
    contains: key => this.className.split(' ').includes(key),
    toggle: (key,on) => {
      const cls = new Set(this.className.split(' '));
      if (on) cls.add(key); else cls.delete(key);
      this.className = [...cls].join(' ');
    }
  };
}

const elements = Object.fromEntries([...html.matchAll(/ id="([^"]+)"/g)].map(([,id])=>[id,new Element()]));
const tools = new Element();
const views = ['all','favorites','recent'].map(view => Object.assign(new Element(),{dataset:{view}}));
const data = new Map(), opened = [], messengers = [], frame = [];
const ctx = {
  URL, URLSearchParams, clearTimeout, setTimeout,
  window: {location:{search:'?view=sidebar'}, javanBridge:{
    navigateMain: url => opened.push(url), openMessenger: id => messengers.push(id)
  }},
  document: {
    body: new Element(), createElement:()=>new Element(),
    querySelectorAll: selector => {assert.equal(selector,'[data-view]');return views},
    getElementById: id => {assert(elements[id], id);return elements[id]}
  },
  localStorage: {
    setItem:(key,val)=>data.set(key,val), getItem:key=>data.get(key), removeItem:key=>data.delete(key)
  },
  requestAnimationFrame: fn=>frame.push(fn)
};
vm.runInNewContext(source,ctx);
assert.equal(ctx.document.body.dataset.mode,'sidebar');
const list = elements.categoryList;
const rows = () => list.children.flatMap(group => group.children[1].children);
assert.equal(elements.siteCount.textContent,'۵۹ سامانه');
const initial = rows().length;
assert(initial>0 && initial<59);
for (const group of list.children) {
  const button = group.children[0];
  if (button.attributes['aria-expanded']==='false') button.onclick();
}
assert.equal(rows().length,59);
for (const button of tools.children[0].children) button.onclick();
assert.deepEqual(messengers,['rubika','shad','eitaa','bale']);
rows()[0].children[0].onclick();
assert.equal(opened[0],'https://my.gov.ir');
views[2].onclick();
assert.equal(rows().length,1);
assert(!data.has('javan_recent_v2'));
views[0].onclick();
for (const query of ['م','مال','ماليات']) {
  elements.siteSearch.value=query;
  elements.siteSearch.oninput();
}
assert.equal(frame.length,1);
frame.shift()();
assert(rows().length>0 && rows().length<59);
console.log('Sidebar ready. Initial rows: '+initial+'/59. Search, recent, routing and messengers passed.');
