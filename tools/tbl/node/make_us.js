// The client hardcodes Data\X_us.tbl for most tables. Those English variants are
// not in the v2689 archive, so mirror every converted base table to its _us sibling.
const fs = require("fs");
const path = require("path");

const dir = process.argv[2];
const files = fs.readdirSync(dir).filter((f) => f.toLowerCase().endsWith(".tbl"));
let made = 0, skipped = 0;
for (const f of files) {
  const base = f.slice(0, -4);
  if (base.endsWith("_us") || base.endsWith("_tk")) { skipped++; continue; }
  const us = path.join(dir, base + "_us.tbl");
  if (fs.existsSync(us)) { skipped++; continue; }
  fs.copyFileSync(path.join(dir, f), us);
  made++;
}
console.log(`created ${made} _us.tbl, skipped ${skipped}`);
