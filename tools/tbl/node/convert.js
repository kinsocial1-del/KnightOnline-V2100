// Converts newer-format KO tables into this client's v2000 on-disk layout.
//
// The client validates sizeof(Type) against the column types declared in the
// file, so the converted table MUST declare exactly the columns its C++ struct
// has. The newer source tables carry extra trailing columns, which are dropped.
//
// On-disk layout (after the XOR pass in LoadFromFile):
//   int32 ncol, int32 types[ncol], int32 rowcount, records
// A DT_STRING slot is sizeof(std::string) = 24 bytes: 15-byte buffer,
// length at +16, capacity at +20.
const fs = require("fs");
const path = require("path");
const decryption = require("./node_modules/ko-tbl-reader/lib/decryption/index.cjs");
const header = require("./node_modules/ko-tbl-reader/lib/header.cjs");
const eucKR = new TextDecoder("euc-kr");

const KEY_R = 0x0418, C1 = 0x8041, C2 = 0x1804;
const SIZES = { 1: 1, 2: 1, 3: 2, 4: 2, 5: 4, 6: 4, 7: 24, 8: 4, 9: 8 };

// Coerce a source value into what the client's column type can hold, so the
// stored bytes and the value the client reads back are exactly the same.
function coerceNumber(t, num) {
  if (t === 8 || t === 9) return Number.isFinite(num) ? num : 0;
  if (!Number.isFinite(num)) return 0;
  let n = Math.round(num);
  if (t === 1) n = Math.min(127, Math.max(-128, n));
  else if (t === 2) n = Math.min(255, Math.max(0, n));
  else if (t === 3) n = Math.min(32767, Math.max(-32768, n));
  else if (t === 4) n = Math.min(65535, Math.max(0, n));
  else n = Math.min(2147483647, Math.max(-2147483648, n));
  return n;
}
const MAX_STR = 1024;

// The "double" cipher frames the table with a 5-byte prefix.
const PREFIX = 5;

function encrypt(buf) {
  // Inverse of the client's decode: the key advances on the *cipher* byte.
  const out = Buffer.alloc(buf.length);
  let key = KEY_R;
  for (let i = 0; i < buf.length; i++) {
    const c = (buf[i] ^ ((key >> 8) & 0xff)) & 0xff;
    out[i] = c;
    key = ((c + key) * C1 + C2) & 0xffff;
  }
  return out;
}

function decrypt(buf) {
  const out = Buffer.alloc(buf.length);
  let key = KEY_R;
  for (let i = 0; i < buf.length; i++) {
    const c = buf[i];
    out[i] = c ^ ((key >> 8) & 0xff);
    key = ((c + key) * C1 + C2) & 0xffff;
  }
  return out;
}

function isNonAscii(s) {
  return /[^\x20-\x7e]/.test(s);
}

const layouts = JSON.parse(fs.readFileSync(path.join(__dirname, "layouts.json"), "utf8"));

function layoutFor(fileName) {
  const base = fileName.replace(/\.tbl$/i, "").replace(/_us$|_tk$/, "");
  const key = base.toLowerCase();
  return layouts[key] || null;
}

async function convert(file) {
  const raw = await fs.promises.readFile(file);
  const [, dec] = await decryption(raw);
  const table = header.walk(dec, 0, { collect: true, decodeString: (b) => eucKR.decode(b) });
  const srcTypes = table.columns;
  const rows = table.rows;

  const want = layoutFor(path.basename(file));
  if (!want) throw new Error("no client layout for this table");

  // project source rows onto the client's columns; missing trailing columns
  // become zero/empty, extra trailing columns are dropped
  const kept = [];
  let dropped = 0;
  for (const row of rows) {
    let ok = true;
    const vals = new Array(want.length);
    for (let i = 0; i < want.length; i++) {
      const t = want[i];
      const v = i < srcTypes.length ? row[i] : undefined;
      if (t === 7) {
        const s = (v === undefined || v === null ? "" : String(v)).replace(/[^\x20-\x7e]/g, "");
        if (s.length > MAX_STR) { ok = false; break; }
        vals[i] = s;
      } else {
        const num = typeof v === "number" ? v : Number(v || 0) || 0;
        vals[i] = coerceNumber(t, num);
      }
    }
    if (!ok) { dropped++; continue; }
    kept.push(vals);
  }

  // The client's LoadFromFile decrypts the whole file and then reads the column
  // count at offset 0, so the table must start at byte 0 (no prefix).
  const parts = [];
  const h1 = Buffer.alloc(4); h1.writeInt32LE(want.length, 0); parts.push(h1);
  const tb = Buffer.alloc(want.length * 4);
  want.forEach((t, i) => tb.writeInt32LE(t, i * 4));
  parts.push(tb);
  const h2 = Buffer.alloc(4); h2.writeInt32LE(kept.length, 0); parts.push(h2);

  for (const vals of kept) {
    for (let i = 0; i < want.length; i++) {
      const t = want[i];
      const v = vals[i];
      if (t === 7) {
        // Matches CN3TableBase::WriteData: int32 length, then that many bytes.
        const bytes = Buffer.from(v, "latin1");
        const len = Buffer.alloc(4);
        len.writeInt32LE(bytes.length, 0);
        parts.push(len, bytes);
        continue;
      }
      const sz = SIZES[t];
      const b = Buffer.alloc(sz);
      if (t === 8) b.writeFloatLE(v, 0);
      else if (t === 9) b.writeDoubleLE(v, 0);
      else {
        const num = Math.round(v);
        if (sz === 4) b.writeInt32LE(num, 0);
        else if (sz === 2) b.writeUInt16LE(((num % 65536) + 65536) % 65536, 0);
        else b.writeUInt8(((num % 256) + 256) % 256, 0);
      }
      parts.push(b);
    }
  }

  const plain = Buffer.concat(parts);
  // self-check: what the client decrypts must parse to what we wrote
  const back = decrypt(encrypt(plain));
  if (!back.equals(plain)) throw new Error("round-trip self-check failed");
  const n = back.readInt32LE(0);
  if (n !== want.length) throw new Error(`self-check ncol ${n} != ${want.length}`);
  const types = [];
  for (let i = 0; i < n; i++) types.push(back.readInt32LE(4 + 4 * i));
  const nrow = back.readInt32LE(4 + 4 * n);
  if (nrow !== kept.length) throw new Error("self-check rows");

  // Re-read every record exactly the way CN3TableBase<T>::ReadData does.
  let p = 8 + 4 * n;
  for (let r = 0; r < nrow; r++) {
    for (let i = 0; i < n; i++) {
      const t = types[i];
      if (t === 7) {
        const len = back.readInt32LE(p); p += 4;
        if (len < 0 || len > 1024) throw new Error(`self-check strlen ${len}`);
        const s = back.toString("latin1", p, p + len);
        p += len;
        if (s !== kept[r][i]) throw new Error(`row ${r} col ${i} string mismatch`);
        continue;
      }
      const sz = SIZES[t];
      let val;
      if (t === 8) val = back.readFloatLE(p);
      else if (t === 9) val = back.readDoubleLE(p);
      else if (sz === 4) val = t === 6 ? back.readUInt32LE(p) : back.readInt32LE(p);
      else if (sz === 2) val = t === 4 ? back.readUInt16LE(p) : back.readInt16LE(p);
      else val = t === 2 ? back.readUInt8(p) : back.readInt8(p);
      p += sz;
      if (Math.abs(val - kept[r][i]) > Math.max(1e-4, Math.abs(kept[r][i]) * 1e-6)) {
        throw new Error(`row ${r} col ${i} type ${t} want ${kept[r][i]} got ${val}`);
      }
    }
  }
  if (p !== back.length) throw new Error(`self-check leftover ${back.length - p}`);

  return { data: encrypt(plain), kept: kept.length, dropped };
}

(async () => {
  const [srcDir, outDir] = process.argv.slice(2);
  fs.mkdirSync(outDir, { recursive: true });
  const files = fs.readdirSync(srcDir).filter((f) => f.toLowerCase().endsWith(".tbl"));
  const failures = [];
  let ok = 0, droppedRows = 0;
  for (const f of files) {
    try {
      const r = await convert(path.join(srcDir, f));
      fs.writeFileSync(path.join(outDir, f), r.data);
      ok++;
      droppedRows += r.dropped;
    } catch (e) {
      failures.push(`${f}: ${e.message}`);
    }
  }
  console.log(`converted ${ok}/${files.length}, rows dropped ${droppedRows}`);
  if (failures.length) {
    console.log(`--- ${failures.length} failures ---`);
    failures.forEach((x) => console.log(x));
  }
})();
