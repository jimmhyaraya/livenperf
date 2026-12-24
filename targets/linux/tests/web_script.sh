#!/bin/sh
# lnp-host's --script: GLO > WI-FI (the row before the last of the INDEX) and its F5. $1: more lines
cat <<'S'
300 btn RETURN 1
350 btn RETURN 0
900 btn MENU 1
950 btn MENU 0
1500 touch 280 300
1900 enc DATA 40
2100 enc DATA -1
2400 btn DATA_PUSH 1
2450 btn DATA_PUSH 0
2800 touch 360 300
S
