#!/bin/sh
# The power switch, no hardware: a key that is already down when lnp-host opens it (a switch that stays, turned OFF during
# the start or while the service waits to start it again) sends no event: lnp-host asks for its state. And --card-test.
#   sh targets/linux/tests/power_key.sh [build/linux/lnp-host]
set -e
BIN="${1:-build/linux/lnp-host}"; O="$(mktemp -d)"; trap 'rm -rf "$O"' EXIT
cat > "$O/key.c" <<'C'
#define _GNU_SOURCE
#include <dlfcn.h>
#include <linux/input.h>
#include <stdarg.h>
#include <stdlib.h>
#include <sys/ioctl.h>
int ioctl(int fd, unsigned long rq, ...)
{
    va_list v;
    void *p;
    va_start(v, rq); p = va_arg(v, void *); va_end(v);
    if (_IOC_TYPE(rq) == 'E' && _IOC_NR(rq) == 0x18) {
        if (atoi(getenv("KEY_DOWN")))
            ((unsigned char *)p)[KEY_POWER / 8] |= 1 << (KEY_POWER % 8);
        return _IOC_SIZE(rq);
    }
    return ((int (*)(int, unsigned long, ...))dlsym(RTLD_NEXT, "ioctl"))(fd, rq, p);
}
C
cc -shared -fPIC -o "$O/key.so" "$O/key.c" -ldl
mkfifo "$O/key"; exec 9<> "$O/key"
go() { r=0; KEY_DOWN=$1 LD_PRELOAD="$O/key.so" "$BIN" --data "$O/d" --audio none --no-rt --seconds "$2" --power-key "$O/key" > "$O/log" 2>&1 || r=$?; echo $r; }
[ "$(go 1 20)" = 76 ] || { cat "$O/log"; echo "power_key: FAIL down at the start: not switched off"; exit 1; }
[ "$(go 0 4)" = 0 ] || { cat "$O/log"; echo "power_key: FAIL up at the start: switched off by itself"; exit 1; }
"$BIN" --data "$O/c" --card-test 3 --latency-out "$O/r"
cat "$O/r"; grep -q "3 times: median .* failed 0" "$O/r" && [ -z "$(find "$O/c" -type f)" ] || { echo "power_key: FAIL --card-test"; exit 1; }
echo "power_key: PASSED"
