"""Pemantau (subscriber) data baru: mencetak sortir baru, perintah tertunda, dan peringatan alat usang.
Memakai polling REST sehingga tidak butuh library tambahan."""
import time
from datetime import datetime, timezone
from umum import api, CFG

def umur_detik(iso):
    t = datetime.fromisoformat(iso.replace("Z", "+00:00"))
    return (datetime.now(timezone.utc) - t).total_seconds()

terakhir = 0
r = api("GET", "sortir_log?order=id.desc&limit=1&select=id")
if r.ok and r.json():
    terakhir = r.json()[0]["id"]
print("Memantau Supabase... (Ctrl+C berhenti)")
usang_dilaporkan = False
while True:
    r = api("GET", f"sortir_log?id=gt.{terakhir}&order=id.asc&select=id,dibuat_pada,warna,r,g,b")
    if r.ok:
        for b in r.json():
            terakhir = b["id"]
            print(f"[{b['dibuat_pada'][11:19]}] sortir {b['warna']:<6} RGB=({b['r']},{b['g']},{b['b']})")
    s = api("GET", "status_alat?id=eq.1&select=last_seen,mode")
    if s.ok and s.json():
        usia = umur_detik(s.json()[0]["last_seen"])
        usang = usia > CFG["batas_usang_detik"]
        if usang and not usang_dilaporkan:
            print(f"PERINGATAN: alat tidak mengirim heartbeat {usia:.0f} detik (usang/offline)")
        if not usang and usang_dilaporkan:
            print("Alat kembali online")
        usang_dilaporkan = usang
    p = api("GET", "perintah?status=eq.menunggu&select=id,aksi,dibuat_pada")
    if p.ok:
        for c in p.json():
            if umur_detik(c["dibuat_pada"]) > 10:
                print(f"PERINGATAN: perintah '{c['aksi']}' menunggu lebih dari 10 detik")
    time.sleep(2)
