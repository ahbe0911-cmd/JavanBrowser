const fs=require('node:fs'),vm=require('node:vm'),assert=require('node:assert/strict');
const source=fs.readFileSync('ui/dashboard/app.js','utf8');
const block=source.slice(source.indexOf('const CATEGORIES'),source.indexOf('const $=id'));
const {sites,categories}=vm.runInNewContext(block+';({sites:DEFAULTS,categories:CATEGORIES})');
assert.equal(new Set(sites.map(s=>s.id)).size,sites.length);
assert.equal(new Set(sites.map(s=>new URL(s.url).href)).size,sites.length);
for(const site of sites){
 const url=new URL(site.url);
 assert.equal(url.protocol,'https:');
 assert(!url.username&&!url.password);
 assert(categories.some(c=>c.name===site.category));
}
assert(sites.length>=59);
assert(!source.includes('save("javan_recent_v2"'), 'Recent visits must remain memory-only');
console.log(`Catalog: ${sites.length} unique HTTPS destinations in ${categories.length} categories`);
