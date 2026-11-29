-- Jalankan file ini jika tabel Supabase sudah pernah dibuat.
-- Perbaikan autentikasi ESP32 agar cocok dengan DEVICE_KEY pada firmware.

create or replace function public.is_device()
returns boolean
language sql
stable
as $$
  select coalesce(
    current_setting('request.headers', true)::json ->> 'x-device-key',
    ''
  ) = 'GANTI_KUNCI_ALAT';   -- ganti dengan kunci alatmu (harus sama dengan DEVICE_KEY di firmware)
$$;

-- Pastikan role anon tetap memiliki izin yang dibutuhkan dashboard dan ESP32.
grant select on public.sortir_log, public.perintah, public.status_alat, public.v_hitungan to anon;
grant insert on public.sortir_log to anon;
grant insert (aksi) on public.perintah to anon;
grant update (status) on public.perintah to anon;
grant update (mode, conveyor_jalan) on public.status_alat to anon;
