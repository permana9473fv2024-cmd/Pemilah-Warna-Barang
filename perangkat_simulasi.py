"""Simulator alur ESP32: standby, deteksi warna, sortir 5 detik, lalu tunggu area kosong."""
import time, random
from umum import api, CFG

def rgb(w):
    base = {"merah": (900, 300, 280), "biru": (260, 350, 900), "lain": (400, 420, 400)}[w]
    return [int(v + random.randint(-35, 35)) for v in base]

jalan, t_beat, t_cmd = True, 0, 0
state = "standby"
t_state = time.time()
t_sort = 0
print("Simulator aktif. Letakkan benda secara manual; Ctrl+C untuk berhenti.")
while True:
    now = time.time()
    if now - t_cmd > CFG["interval_perintah_detik"]:
        t_cmd = now
        r = api("GET", "perintah?status=eq.menunggu&order=id.asc&limit=1&select=id,aksi")
        if r.ok and r.json():
            c = r.json()[0]
            if c["aksi"] == "start":
                jalan = True
            elif c["aksi"] == "stop":
                jalan = False
                state = "standby"
            api("PATCH", f"perintah?id=eq.{c['id']}", device=True, json={"status": "selesai"})
            print("Perintah:", c["aksi"])

    if jalan and state == "standby":
        w = random.choices(["merah", "biru", "lain"], [45, 45, 10])[0]
        if w in ("merah", "biru"):
            r_, g_, b_ = rgb(w)
            state = "moving"
            t_state = now
            t_sort = (w, r_, g_, b_)
            print(f"Terdeteksi {w}. Conveyor {'dan servo' if w == 'biru' else ''} aktif 5 detik.")
    elif state == "moving" and now - t_state >= 5:
        w, r_, g_, b_ = t_sort
        res = api("POST", "sortir_log", device=True, json={"warna": w, "r": r_, "g": g_, "b": b_})
        print("Sortir:", w, "OK" if res.ok else f"GAGAL {res.status_code} {res.text[:120]}")
        state = "wait_clear"
        t_state = now
    elif state == "wait_clear" and now - t_state >= 1:
        state = "standby"
        print("Area dianggap kosong. Siap untuk benda berikutnya.")

    if now - t_beat > CFG["interval_heartbeat_detik"]:
        t_beat = now
        api("PATCH", "status_alat?id=eq.1", device=True,
            json={"mode": "siap_otomatis" if jalan else "berhenti",
                  "conveyor_jalan": bool(jalan and state == "moving")})
    time.sleep(0.2)
