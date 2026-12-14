-- SPDX-License-Identifier: GPL-3.0-only OR MIT
-- LIVEnPERF community sounds: the Supabase database (paste once in Supabase > SQL Editor > Run).
-- Anyone reads; a signed-in person (Google) shares up to 10 sounds a day; 3 reports hide a sound until an admin looks;
-- admins (table admins) hide, show, delete and ban. The editor talks to it straight from the page (REST, the anon key).

create table if not exists public.profiles (
  id uuid primary key references auth.users (id) on delete cascade,
  name text not null check (name ~ '^[A-Za-z0-9 ._-]{2,24}$'),
  created_at timestamptz not null default now()
);
create unique index if not exists profiles_name_key on public.profiles (lower(name));
create table if not exists public.admins (id uuid primary key references auth.users (id) on delete cascade);
create table if not exists public.bans (id uuid primary key references auth.users (id) on delete cascade, at timestamptz not null default now());
create table if not exists public.sounds (
  id bigint generated always as identity primary key,
  owner uuid not null default auth.uid() references public.profiles (id) on delete cascade,
  name text not null check (char_length(name) between 1 and 24),
  engine text not null check (char_length(engine) between 1 and 12),
  notes text not null default '' check (char_length(notes) <= 300),
  board smallint not null default 0 check (board in (0, 1)),
  firmware text not null default '' check (char_length(firmware) <= 40),
  data jsonb not null check (data->>'format' = 'livenperf-sound' and jsonb_typeof(data->'sounds') = 'array'
                             and jsonb_array_length(data->'sounds') = 1 and pg_column_size(data) <= 200000),
  hidden boolean not null default false,
  reports int not null default 0,
  created_at timestamptz not null default now()
);
create index if not exists sounds_list on public.sounds (created_at desc) where not hidden;
create table if not exists public.reports (
  sound bigint not null references public.sounds (id) on delete cascade,
  reporter uuid not null default auth.uid() references auth.users (id) on delete cascade,
  at timestamptz not null default now(),
  primary key (sound, reporter)
);

create or replace function public.is_admin() returns boolean language sql stable security definer set search_path = public
  as $$ select exists (select 1 from admins where id = auth.uid()) $$;
create or replace function public.can_share() returns boolean language sql stable security definer set search_path = public
  as $$ select auth.uid() is not null and not exists (select 1 from bans where id = auth.uid())
            and exists (select 1 from profiles where id = auth.uid())
            and (public.is_admin()                -- (admins load packs: no daily cap)
                 or (select count(*) from sounds where owner = auth.uid() and created_at > now() - interval '1 day') < 10) $$;
-- a report counts once per person; the third hides the sound until an admin shows it again
create or replace function public.on_report() returns trigger language plpgsql security definer set search_path = public as $$
begin
  update sounds set reports = reports + 1, hidden = hidden or reports + 1 >= 3 where id = new.sound;
  return new;
end $$;
drop trigger if exists reports_count on public.reports;
create trigger reports_count after insert on public.reports for each row execute function public.on_report();
-- nobody but an admin (or the report trigger) changes hidden / reports / owner; a person edits only the notes and the name of their own sound
create or replace function public.guard_sound() returns trigger language plpgsql security definer set search_path = public as $$
begin
  if pg_trigger_depth() = 1 and not is_admin() and (new.hidden is distinct from old.hidden or new.reports is distinct from old.reports
     or new.owner is distinct from old.owner or new.data is distinct from old.data or new.created_at is distinct from old.created_at) then
    raise exception 'not allowed';
  end if;
  return new;
end $$;
drop trigger if exists sounds_guard on public.sounds;
create trigger sounds_guard before update on public.sounds for each row execute function public.guard_sound();
create or replace function public.guard_new_sound() returns trigger language plpgsql security definer set search_path = public as $$
begin
  new.hidden := false; new.reports := 0; new.created_at := now(); new.owner := auth.uid();
  return new;
end $$;
drop trigger if exists sounds_new on public.sounds;
create trigger sounds_new before insert on public.sounds for each row execute function public.guard_new_sound();

alter table public.profiles enable row level security;
alter table public.admins enable row level security;
alter table public.bans enable row level security;
alter table public.sounds enable row level security;
alter table public.reports enable row level security;

drop policy if exists profiles_read on public.profiles;
create policy profiles_read on public.profiles for select using (true);
drop policy if exists profiles_own on public.profiles;
create policy profiles_own on public.profiles for insert to authenticated with check (id = auth.uid());
drop policy if exists profiles_upd on public.profiles;
create policy profiles_upd on public.profiles for update to authenticated using (id = auth.uid()) with check (id = auth.uid());
drop policy if exists admins_read on public.admins;
create policy admins_read on public.admins for select to authenticated using (id = auth.uid());
drop policy if exists bans_admin on public.bans;
create policy bans_admin on public.bans for all to authenticated using (public.is_admin()) with check (public.is_admin());
drop policy if exists sounds_read on public.sounds;
create policy sounds_read on public.sounds for select using (not hidden or owner = auth.uid() or public.is_admin());
drop policy if exists sounds_share on public.sounds;
create policy sounds_share on public.sounds for insert to authenticated with check (public.can_share());
drop policy if exists sounds_edit on public.sounds;
create policy sounds_edit on public.sounds for update to authenticated using (owner = auth.uid() or public.is_admin());
drop policy if exists sounds_delete on public.sounds;
create policy sounds_delete on public.sounds for delete to authenticated using (owner = auth.uid() or public.is_admin());
drop policy if exists reports_add on public.reports;
create policy reports_add on public.reports for insert to authenticated with check (reporter = auth.uid());
drop policy if exists reports_admin on public.reports;
create policy reports_admin on public.reports for select to authenticated using (public.is_admin());

grant select on public.profiles, public.sounds to anon, authenticated;
grant insert, update on public.profiles to authenticated;
grant insert (name, engine, notes, board, firmware, data), update (name, notes, hidden, reports), delete on public.sounds to authenticated;
grant select on public.admins to authenticated;
grant select, insert, delete on public.bans to authenticated;
grant select, insert on public.reports to authenticated;
grant execute on function public.is_admin(), public.can_share() to anon, authenticated;

-- Then, once, to make yourself admin (after signing in once in the editor): Supabase > Authentication > Users, copy your
-- user id, and run:  insert into public.admins (id) values ('YOUR-USER-ID');
