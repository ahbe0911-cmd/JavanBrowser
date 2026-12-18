"use strict";
const field = document.querySelector("textarea");
function convert(base) {
  field.value = field.value.replace(/[0-9۰-۹٠-٩]/g, digit =>
    String.fromCharCode(base + (digit.charCodeAt(0) & 15)));
  field.focus();
  field.select();
}
document.getElementById("latin").onclick = () => convert(0x30);
document.getElementById("persian").onclick = () => convert(0x6f0);
