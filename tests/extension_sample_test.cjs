const assert = require("node:assert/strict");
const manifest = require("../ui/extensions/JavanTools/manifest.json");
assert.equal(manifest.manifest_version, 3);
for (const key of ["permissions", "host_permissions", "content_scripts", "background"])
  assert.equal(manifest[key], undefined);
const field = {value: "A ۰۱۲۳۴۵۶۷۸۹-٠١٢٣٤٥٦٧٨٩", focus(){}, select(){}};
const buttons = {latin:{}, persian:{}};
global.document = {querySelector: () => field, getElementById: id => buttons[id]};
require("../ui/extensions/JavanTools/popup.js");
buttons.latin.onclick();
assert.equal(field.value, "A 0123456789-0123456789");
buttons.persian.onclick();
assert.equal(field.value, "A ۰۱۲۳۴۵۶۷۸۹-۰۱۲۳۴۵۶۷۸۹");
