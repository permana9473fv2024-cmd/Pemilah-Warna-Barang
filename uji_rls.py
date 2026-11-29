"""Uji kebijakan RLS: membuktikan siapa boleh dan tidak boleh melakukan apa.
Hasil ditulis ke 'Uji dan hasilnya/hasil_uji_rls.txt'.
CATATAN: uji nomor 4 menambah 1 baris sortir_log bertanda r=g=b=-1.
Hapus lewat SQL Editor:  delete from sortir_log where r = -1;"""
import os
from datetime import datetime
from umum import api, FOLDER

hasil = []

def ditolak(r):
    """True bila permintaan ditolak (403/401/400) atau tidak mengubah baris apa pun."""
    if r.status_code in (400, 401, 403): return True
    try: return r.ok and r.json() == []
    except ValueError: return False

def uji(nama, kondisi):
    hasil.append((nama, bool(kondisi)))
    print(("LULUS  " if kondisi else "GAGAL  ") + nama)

# --- sortir_log
uji("1  Siapa pun boleh membaca sortir_log", api("GET", "sortir_log?limit=1").ok)
uji("2  Tulis sortir_log TANPA kunci alat ditolak",
    ditolak(api("POST", "sortir_log", representation=True, json={"warna": "lain", "r": 0, "g": 0, "b": 0})))
import requests
from umum import CFG, headers
r3 = requests.post(CFG["supabase_url"].rstrip("/") + "/rest/v1/sortir_log",
                   headers={**headers(False, True), "x-device-key": "salah"},
                   json={"warna": "lain", "r": 0, "g": 0, "b": 0}, timeout=10)
uji("3  Tulis sortir_log dengan kunci alat SALAH ditolak", ditolak(r3))
r = api("POST", "sortir_log", device=True, representation=True, json={"warna": "lain", "r": -1, "g": -1, "b": -1})
uji("4  Tulis sortir_log dengan kunci alat BENAR diterima", r.status_code == 201)
uji("5  Warna di luar daftar (ungu) ditolak constraint",
    api("POST", "sortir_log", device=True, json={"warna": "ungu", "r": 0, "g": 0, "b": 0}).status_code == 400)
uji("6  Ubah sortir_log ditolak", ditolak(api("PATCH", "sortir_log?id=gt.0", device=True, representation=True, json={"warna": "merah"})))
uji("7  Hapus sortir_log ditolak", ditolak(api("DELETE", "sortir_log?id=gt.0", device=True, representation=True)))

# --- perintah
r = api("POST", "perintah", representation=True, json={"aksi": "stop"})
uji("8  GUI boleh menambah perintah", r.status_code == 201)
pid = r.json()[0]["id"] if r.status_code == 201 else 0
uji("9  Aksi tidak dikenal ditolak", api("POST", "perintah", json={"aksi": "hancurkan"}).status_code == 400)
uji("10 GUI tidak boleh mengisi status='selesai' sendiri",
    ditolak(api("POST", "perintah", representation=True, json={"aksi": "stop", "status": "selesai"})))
uji("11 Tandai perintah selesai TANPA kunci alat ditolak",
    ditolak(api("PATCH", f"perintah?id=eq.{pid}", representation=True, json={"status": "selesai"})))
r = api("PATCH", f"perintah?id=eq.{pid}", device=True, representation=True, json={"status": "selesai"})
uji("12 Alat boleh menandai perintah selesai", r.ok and len(r.json()) == 1)
uji("13 Hapus perintah ditolak", ditolak(api("DELETE", f"perintah?id=eq.{pid}", device=True, representation=True)))

# --- status_alat
uji("14 Ubah status_alat TANPA kunci alat ditolak",
    ditolak(api("PATCH", "status_alat?id=eq.1", representation=True, json={"mode": "palsu"})))
r = api("PATCH", "status_alat?id=eq.1", device=True, representation=True, json={"mode": "berhenti", "conveyor_jalan": False})
uji("15 Alat boleh memperbarui status_alat", r.ok and len(r.json()) == 1)
uji("16 Menambah baris status_alat ditolak",
    ditolak(api("POST", "status_alat", device=True, representation=True, json={"id": 2})))

lulus = sum(1 for _, k in hasil if k)
ringkas = f"Hasil uji RLS {datetime.now():%Y-%m-%d %H:%M}: {lulus}/{len(hasil)} lulus"
print("\n" + ringkas)
os.makedirs(os.path.join(FOLDER, "Uji dan hasilnya"), exist_ok=True)
with open(os.path.join(FOLDER, "Uji dan hasilnya", "hasil_uji_rls.txt"), "w", encoding="utf-8") as f:
    f.write(ringkas + "\n\n" + "\n".join(("LULUS  " if k else "GAGAL  ") + n for n, k in hasil) + "\n")
