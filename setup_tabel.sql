-- ===== Penyortir Warna Conveyor: setup Supabase =====
-- Jalankan di Supabase > SQL Editor. Kunci alat harus sama dengan DEVICE_KEY pada firmware ESP32.

-- Bila sebelumnya sudah menjalankan versi lama (kolom created_at), hapus dulu dengan:
-- drop view if exists public.v_hitungan; drop table if exists public.sortir_log, public.perintah, public.status_alat cascade;
-- drop function if exists public.set_last_seen(); drop function if exists public.is_device();

-- 1. Tabel -------------------------------------------------
create table public.sortir_log (
  id         bigint generated always as identity primary key,
  dibuat_pada timestamptz not null default now(),
  warna      text not null check (warna in ('merah','biru','lain')),
  r          int,
  g          int,
  b          int
);

create table public.perintah (
  id         bigint generated always as identity primary key,
  dibuat_pada timestamptz not null default now(),
  aksi       text not null check (aksi in ('start','stop','servo_tes')),
  status     text not null default 'menunggu' check (status in ('menunggu','selesai'))
);

create table public.status_alat (
  id             int primary key default 1 check (id = 1),
  last_seen      timestamptz not null default now(),
  mode           text not null default 'berhenti',
  conveyor_jalan boolean not null default false
);
insert into public.status_alat (id) values (1);

-- last_seen selalu diisi waktu server setiap ESP32 mengirim heartbeat
create function public.set_last_seen() returns trigger language plpgsql as $$
begin new.last_seen := now(); return new; end $$;
create trigger trg_last_seen before update on public.status_alat
  for each row execute function public.set_last_seen();

-- Ringkasan jumlah per warna untuk GUI
create view public.v_hitungan with (security_invoker = true) as
  select warna, count(*)::int as jumlah from public.sortir_log group by warna;

-- 2. Identitas alat (ESP32 mengirim header x-device-key) -----
create or replace function public.is_device() returns boolean language sql stable as $$
  select coalesce(current_setting('request.headers', true)::json ->> 'x-device-key', '') = 'GANTI_KUNCI_ALAT'   -- ganti dengan kunci alatmu (harus sama dengan DEVICE_KEY di firmware)
$$;

-- 3. RLS ---------------------------------------------------
alter table public.sortir_log  enable row level security;
alter table public.perintah    enable row level security;
alter table public.status_alat enable row level security;

revoke all on public.sortir_log, public.perintah, public.status_alat, public.v_hitungan from anon;
grant select on public.sortir_log, public.perintah, public.status_alat, public.v_hitungan to anon;
grant insert on public.sortir_log to anon;
grant insert (aksi) on public.perintah to anon;
grant update (status) on public.perintah to anon;
grant update (mode, conveyor_jalan) on public.status_alat to anon;

-- Semua orang (GUI) boleh membaca
create policy baca_log    on public.sortir_log  for select to anon using (true);
create policy baca_perin  on public.perintah    for select to anon using (true);
create policy baca_status on public.status_alat for select to anon using (true);

-- Hanya alat yang boleh menambah log; tidak ada update/delete
create policy alat_tulis_log on public.sortir_log for insert to anon with check (public.is_device());

-- GUI boleh menambah perintah baru (status harus 'menunggu'); tidak boleh delete
create policy gui_kirim_perintah on public.perintah for insert to anon
  with check (status = 'menunggu');
-- Hanya alat yang boleh menandai perintah selesai
create policy alat_selesai_perintah on public.perintah for update to anon
  using (public.is_device()) with check (public.is_device());

-- Hanya alat yang boleh memperbarui status
create policy alat_status on public.status_alat for update to anon
  using (public.is_device()) with check (public.is_device());

-- 4. Realtime ----------------------------------------------
alter publication supabase_realtime add table public.sortir_log, public.perintah, public.status_alat;
