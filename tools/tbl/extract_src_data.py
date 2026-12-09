import zipfile, os, sys

src = r"C:\Users\benne\AppData\Local\Temp\KnightOnline.zip"
out = r"C:\Users\benne\AppData\Local\Temp\ko_src_data"
z = zipfile.ZipFile(src)
names = []
for n in z.namelist():
    flat = n.replace("\\", "/")
    if flat.lower().endswith(".tbl") and flat.lower().startswith("data/"):
        names.append(n)
print("tbl entries:", len(names))
print("sample:", names[:3])
os.makedirs(out, exist_ok=True)
count = 0
for name in names:
    flat = name.replace("\\", "/")
    base = flat[len("data/"):]
    if "/" in base:
        continue
    with z.open(name) as fsrc, open(os.path.join(out, base), "wb") as fdst:
        fdst.write(fsrc.read())
    count += 1
print("extracted", count)
