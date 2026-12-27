#!/bin/sh
#
# platform/config/bin/wally-event.sh
#
# wally-event.sh "key=value" ... : tells wire-pod about something that happened on the robot (button press, asleep,
# battery temperature, a message shown). POSTs the lines to wire-pod's /api-sdk/wally_event, only to a wire-pod on
# the local network (a .local name or an address), fire and forget. Run by vic-engine, vic-anim and wally-services.
# See docs/wirepod-interface.md.
#

[ $# -gt 0 ] || exit 0
h=$(tr -d ' \t\r\n' < /data/data/server_config.json 2> /dev/null | sed -n 's/.*"chipper":"\([^":]*\).*/\1/p')
# Restrict reports to the standard Wire-Pod name or canonical private IPv4.
# Reject other names, malformed addresses and curl URL expansion characters.
if [ "$h" != escapepod.local ]; then
  case "$h" in ''|*[!0-9.]*) exit 0 ;; esac
  printf '%s\n' "$h" | awk -F '[.]' '
    NF != 4 { exit 1 }
    {
      for (i=1; i<=4; i++)
        if ($i !~ /^(0|[1-9][0-9]?[0-9]?)$/ || $i+0 > 255) exit 1
      if (!($1 == 10 || ($1 == 172 && $2 >= 16 && $2 <= 31) ||
            ($1 == 192 && $2 == 168))) exit 1
    }' || exit 0
fi
if [ "$1" = --host ]; then
  printf '%s\n' "$h"
  exit 0
fi
esn=$(/bin/emr-cat e 2> /dev/null)
body=$(printf '%s\n' "$@")
exec curl -q --noproxy '*' -s -m 5 -o /dev/null -X POST -H 'Content-Type: text/plain' --data-binary "$body" \
     "http://$h:8080/api-sdk/wally_event?serial=$esn"
