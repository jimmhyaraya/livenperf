#!/bin/sh
# The community database's rules (community/schema.sql) on a local PostgreSQL 16, as Supabase runs them (RLS, the anon
# and authenticated roles, auth.uid()). Needs postgres; run as root: sh web/editor/test/community-db.sh
set -e
cd "$(dirname "$0")"
PG=/usr/lib/postgresql/16/bin; D=/tmp/lnp-pg; P=5498
rm -rf $D; mkdir -p $D; chown postgres $D
su postgres -c "$PG/initdb -D $D/d -A trust >/dev/null && $PG/pg_ctl -D $D/d -o '-k $D -p $P -c listen_addresses=' -l $D/log start >/dev/null"
trap 'su postgres -c "$PG/pg_ctl -D $D/d stop -m fast >/dev/null"' EXIT
sleep 1
export PGOPTIONS="-c client_min_messages=warning"
Q() { psql -h $D -p $P -U postgres -v ON_ERROR_STOP=1 -qtA "$@"; }
Q -f community.sql >/dev/null; Q -f ../community/schema.sql >/dev/null
Q -f ../community/schema.sql >/dev/null                       # (twice: it can be run again)
A=00000000-0000-0000-0000-00000000000a; B=00000000-0000-0000-0000-00000000000b; J=00000000-0000-0000-0000-00000000000f
Q -c "insert into auth.users values ('$A'),('$B'),('$J'),('00000000-0000-0000-0000-000000000001'),('00000000-0000-0000-0000-000000000002'); insert into admins values ('$J')"
as() { who=$1; shift; out=$(Q -c "begin; set local role ${who%%:*}; select set_config('request.jwt.claim.sub', '${who#*:}', true); $*; commit;") || return 1; echo "$out" | tail -n +2; }
F='{"format":"livenperf-sound","version":1,"sounds":[{"name":"PAD","engine":"ANALOG","np":72,"p":[]}]}'
ok=0; t() { ok=$((ok+1)); echo "ok - $1"; }
fail() { echo "FAIL - $1"; exit 1; }
as "anon:" "insert into sounds (name, engine, data) values ('X','ANALOG','$F')" 2>/dev/null && fail "anon shares"; t "anon cannot share"
as "authenticated:$A" "insert into sounds (name, engine, data) values ('X','ANALOG','$F')" 2>/dev/null && fail "no profile"; t "no profile (name) yet: cannot share"
as "authenticated:$A" "insert into profiles (id, name) values ('$A', 'ana')"
as "authenticated:$B" "insert into profiles (id, name) values ('$B', 'ANA')" 2>/dev/null && fail "dup name"; t "names are unique (any case)"
as "authenticated:$B" "insert into profiles (id, name) values ('$A', 'bob')" 2>/dev/null && fail "other's profile"; t "a profile is one's own"
as "authenticated:$B" "insert into profiles (id, name) values ('$B', 'bob')"
as "authenticated:$A" "insert into sounds (name, engine, notes, data, hidden, reports) values ('PAD','ANALOG','warm','$F', true, 5)" 2>/dev/null && fail "hidden col"; t "hidden / reports cannot be set on share"
as "authenticated:$A" "insert into sounds (name, engine, notes, data) values ('PAD','ANALOG','warm','$F')"
[ "$(as "anon:" "select count(*) from sounds")" = 1 ] || fail "anon reads"; t "anyone reads"
[ "$(Q -c "select owner from sounds")" = "$A" ] || fail owner; t "the owner is who shared it"
as "authenticated:$A" "insert into sounds (name, engine, notes, data) values ('X','ANALOG','$(printf 'n%.0s' $(seq 301))','$F')" 2>/dev/null && fail "notes 301"; t "notes up to 300 characters"
as "authenticated:$A" "insert into sounds (name, engine, data) values ('X','ANALOG','{\"format\":\"other\"}')" 2>/dev/null && fail "format"; t "only a .lnpsound of one sound"
for i in 2 3 4 5 6 7 8 9 10; do as "authenticated:$A" "insert into sounds (name, engine, data) values ('S$i','ANALOG','$F')"; done
as "authenticated:$A" "insert into sounds (name, engine, data) values ('S11','ANALOG','$F')" 2>/dev/null && fail "11th"; t "10 a day"
# (admins load packs) no daily cap for an admin, many rows in one insert
as "authenticated:$J" "insert into profiles (id, name) values ('$J','LIVEnPERF') on conflict (id) do nothing" >/dev/null
as "authenticated:$J" "insert into sounds (name, engine, data) select 'P'||g, 'DCO', '$F' from generate_series(1, 60) g" >/dev/null || fail "admin pack"
[ "$(Q -c "select count(*) from sounds where owner='$J'")" -ge 60 ] || fail "admin count"; t "an admin shares 60 at once (no daily cap)"
S=$(Q -c "select min(id) from sounds")
as "authenticated:$B" "update sounds set notes = 'mine' where id = $S"; [ "$(Q -c "select notes from sounds where id=$S")" = warm ] || fail "edit other"; t "nobody edits someone else's sound"
as "authenticated:$A" "update sounds set hidden = true where id = $S" 2>/dev/null && fail "owner hides"; t "the owner cannot hide / unhide"
as "authenticated:$B" "delete from sounds where id = $S"; [ "$(Q -c "select count(*) from sounds where id=$S")" = 1 ] || fail "delete other"; t "nobody deletes someone else's sound"
as "authenticated:$B" "insert into reports (sound) values ($S)"
as "authenticated:$B" "insert into reports (sound) values ($S)" 2>/dev/null && fail "report twice"; t "one report per person"
as "authenticated:00000000-0000-0000-0000-000000000001" "insert into reports (sound) values ($S)"
[ "$(as "anon:" "select count(*) from sounds where id=$S")" = 1 ] || fail "2 reports"
as "authenticated:00000000-0000-0000-0000-000000000002" "insert into reports (sound) values ($S)"
[ "$(as "anon:" "select count(*) from sounds where id=$S")" = 0 ] || fail "3 reports"; t "the 3rd report hides it"
[ "$(as "authenticated:$A" "select count(*) from sounds where id=$S")" = 1 ] || fail "owner sees hidden"; t "its owner still sees it"
[ "$(as "authenticated:$J" "select is_admin()")" = t ] || fail admin
as "authenticated:$J" "update sounds set hidden = false, reports = 0 where id = $S"; [ "$(as "anon:" "select count(*) from sounds where id=$S")" = 1 ] || fail "admin shows"; t "an admin shows it again"
as "authenticated:$J" "insert into bans (id) values ('$B')"
as "authenticated:$B" "insert into sounds (name, engine, data) values ('Y','ANALOG','$F')" 2>/dev/null && fail "banned"; t "a banned person cannot share"
as "authenticated:$B" "insert into bans (id) values ('$A')" 2>/dev/null && fail "ban by user"; t "only admins ban"
as "authenticated:$J" "delete from sounds where id = $S"; [ "$(Q -c "select count(*) from sounds where id=$S")" = 0 ] || fail "admin delete"; t "an admin deletes"
as "authenticated:$A" "delete from sounds where name = 'S2'"; [ "$(Q -c "select count(*) from sounds where name='S2'")" = 0 ] || fail "own delete"; t "the owner deletes their own"
echo "community db: $ok tests OK"
