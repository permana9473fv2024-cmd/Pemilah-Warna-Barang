"""Cadangkan semua tabel ke folder backup/<waktu>/ dalam format JSON dan CSV."""
import csv, json, os
from datetime import datetime
from umum import api, FOLDER

tujuan = os.path.join(FOLDER, "backup", datetime.now().strftime("%Y%m%d_%H%M%S"))
os.makedirs(tujuan, exist_ok=True)
for tabel in ("sortir_log", "perintah", "status_alat"):
    baris, mulai = [], 0
    r = api("GET", f"{tabel}?select=*&limit=1000&offset=0")
    while r.ok:
        data = r.json(); baris += data
        if len(data) < 1000: break
        mulai += 1000
        r = api("GET", f"{tabel}?select=*&limit=1000&offset={mulai}")
    if not r.ok:
        print(tabel, "GAGAL", r.status_code, r.text[:100]); continue
    with open(os.path.join(tujuan, tabel + ".json"), "w", encoding="utf-8") as f:
        json.dump(baris, f, ensure_ascii=False, indent=2)
    if baris:
        with open(os.path.join(tujuan, tabel + ".csv"), "w", newline="", encoding="utf-8") as f:
            w = csv.DictWriter(f, fieldnames=list(baris[0].keys())); w.writeheader(); w.writerows(baris)
    print(f"{tabel}: {len(baris)} baris -> {tujuan}")
