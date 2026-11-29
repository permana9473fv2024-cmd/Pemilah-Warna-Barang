"""Fungsi bersama: baca config.json dan panggil REST API Supabase."""
import json, os, sys, requests

FOLDER = os.path.dirname(os.path.abspath(__file__))

def muat_config():
    with open(os.path.join(FOLDER, "config.json"), encoding="utf-8") as f:
        cfg = json.load(f)
    if "PROJECTID" in cfg["supabase_url"] or "XXXX" in cfg["supabase_key"]:
        sys.exit("Isi dulu supabase_url dan supabase_key di config.json")
    return cfg

CFG = muat_config()

def headers(device=False, representation=False):
    h = {"apikey": CFG["supabase_key"], "Content-Type": "application/json",
         "Prefer": "return=representation" if representation else "return=minimal"}
    if not CFG["supabase_key"].startswith("sb_"):      # key lama (anon JWT) juga butuh Authorization
        h["Authorization"] = "Bearer " + CFG["supabase_key"]
    if device:
        h["x-device-key"] = CFG["device_key"]          # identitas alat (dicek policy RLS)
    return h

def api(method, path, device=False, representation=False, **kw):
    url = CFG["supabase_url"].rstrip("/") + "/rest/v1/" + path
    return requests.request(method, url, headers=headers(device, representation), timeout=10, **kw)
