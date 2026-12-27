#!/bin/sh
#
# platform/config/bin/wally-services.sh
#
# WallyOS background services, run as root (started once by vic-init.sh as the transient unit wally-services):
#   - network name: he answers to Vector-XXXX.local and to a second name (default Wally.local)
#   - vitals: one line a minute in his log (CPU, memory, temperatures, battery)
#   - crash note: a line in his log when a new crash dump is written (the dump itself stays on the robot)
#   - settings report: the settings saved here, sent to the wire-pod on the local network for its robot page,
#   - custom face overlay: the picture uploaded in wire-pod, fetched while the face overlay setting is custom
#   - state report: asleep, battery, CPU and head temperature for wire-pod's Home Assistant sensors (docs/wirepod-interface.md)
# Settings are files in persistent/wally/, written by the engine when wire-pod's robot page changes them
# (remote log, vitals and stuck-recovery ideas from gdh / 1.6-claude).
#

P=/data/data/com.anki.victor/persistent/wally
S=/data/wally-services                       # this script's own state
mkdir -p "$S"

get() { [ -f "$P/$1" ] && head -c 100 "$P/$1" | tr -d '\r\n'; }
say() { logger -t wally-services "$*"; }

# ---------------------------------------------------------------------------------------------------------------
# network name
apply_name() {
  name=$(get net_name)
  [ -n "$name" ] || name=Wally
  case "$name" in ""|-*|*-|*[!A-Za-z0-9-]*) return ;; esac
  if [ "$(cat /data/etc/vhostname 2>/dev/null)" != "$name" ]; then
    /usr/sbin/vhostname "$name" > /dev/null 2>&1 && say "network name: $name.local"
  fi
}

# ---------------------------------------------------------------------------------------------------------------
# Use the same destination policy for events, settings and overlay downloads.
wirepod_host() { sh /anki/bin/wally-event.sh --host; }

# ---------------------------------------------------------------------------------------------------------------
# vitals
CPU_PREV=""
vitals() {
  set -- $(head -n 1 /proc/stat)
  busy=$(( $2 + $3 + $4 + $7 + $8 )); total=$(( busy + $5 + $6 ))
  cpu="?"
  if [ -n "$CPU_PREV" ]; then
    set -- $CPU_PREV
    dt=$(( total - $2 )); [ $dt -gt 0 ] && cpu=$(( 100 * (busy - $1) / dt ))
  fi
  CPU_PREV="$busy $total"
  mem=$(awk '/^MemAvailable/ {printf "%d", $2/1024}' /proc/meminfo)
  temps=""
  for z in /sys/class/thermal/thermal_zone*; do
    t=$(cat "$z/temp" 2> /dev/null) || continue
    [ "$t" -gt 1000 ] 2> /dev/null && t=$(( t / 1000 ))
    temps="$temps $(cat "$z/type" 2> /dev/null)=$t"
  done
  batt=$(cat /tmp/wally_battery 2> /dev/null)
  set -- $(cat /proc/loadavg)
  logger -t vitals "cpu ${cpu}% load $1 memavail ${mem}MB battery ${batt:-?} temps(C)${temps}"
}

# ---------------------------------------------------------------------------------------------------------------
# crash note (the dumps stay on the robot; nothing is uploaded)
CRASH_DIR=/data/data/com.anki.victor/cache/crashDumps
crash_note() {
  [ -d "$CRASH_DIR" ] || return
  [ -f "$S/crash-seen" ] || { touch "$S/crash-seen"; return; }     # first run: only new ones from now on
  for f in "$CRASH_DIR"/*; do
    [ -s "$f" ] || continue                                      # empty placeholders (left at every shutdown) are not crashes
    case "$f" in *~) continue ;; esac
    [ "$f" -nt "$S/crash-seen" ] || continue
    say "crash dump: $(basename "$f") ($(wc -c < "$f") bytes)"
  done
  touch "$S/crash-seen"
}

# ---------------------------------------------------------------------------------------------------------------
# custom face overlay: while the face overlay setting is "custom", fetch the picture uploaded in wire-pod (a JPEG:
# starts with FF D8 FF, at most 256 KB) into /data/data/customFaceOverlay.jpg when wire-pod has a newer one; vic-anim
# reloads it
overlay_fetch() {
  [ "$(get face_overlay)" = custom ] || return
  host=$(wirepod_host); [ -n "$host" ] || return
  esn=$(/bin/emr-cat e 2> /dev/null)
  dst=/data/data/customFaceOverlay.jpg tmp=/data/data/customFaceOverlay.jpg.new
  set --
  [ -f "$dst" ] && set -- -z "$dst"
  code=$(curl -q --noproxy '*' -s -m 10 --max-filesize 262144 "$@" -o "$tmp" -w '%{http_code}' \
         "http://$host:8080/api-sdk/face_overlay_image?serial=$esn" 2> /dev/null)
  if [ "$code" = 200 ] && [ -s "$tmp" ] && [ "$(head -c 3 "$tmp" | od -b | head -n 1 | tr -s ' ' | cut -d' ' -f2-4)" = "377 330 377" ]; then
    chmod 644 "$tmp" && mv -f "$tmp" "$dst" && say "custom face overlay updated"
  fi
  rm -f "$tmp"
}

# ---------------------------------------------------------------------------------------------------------------
# settings report: tells wire-pod what is saved here, so its robot page shows the real values. Sent when something
# changes and every 5 minutes, only to a wire-pod on the local network (a .local name or an address), port 8080.
report_settings() {
  b="brightness=$(get brightness)
eye_size=$(get eye_size)
fps60=$([ -f "$P/fps60" ] && echo on || echo off)
speech_glow=$(get speech_glow)
question_len=$(get question_len)
net_name=$(get net_name)
remote_log=off
speech_level=$(get speech_level)
button_press=$(get button_press)
light_pack=$(get light_pack)
habitat=$(get habitat)
styles=$(get styles)
sleep_times=$(get sleep_times)
scanlines=$(get scanlines)
face_overlay=$(get face_overlay)
face_overlay_opacity=$(get face_overlay_opacity)
startle_wait=$(get startle_wait)
update=blocked:system
light_custom=$([ -f "$P/light_custom.json" ] && tr -d '\r\n' < "$P/light_custom.json" || echo '{}')
version=$(cat /etc/wallyos-version 2> /dev/null)
os_version=$(cat /etc/os-version 2> /dev/null)
features=notify,button_press,light_packs,events,habitat,state_push,styles,sleep_times,power,scanlines,face_overlay,startle_wait"
  host=$(wirepod_host); [ -n "$host" ] || return
  sum=$(printf '%s' "$b" | sha256sum | cut -c1-12)
  now=$(date +%s)
  set -- $(cat "$S/report" 2> /dev/null)             # sum time
  [ "$1" = "$sum" ] && [ $(( now - ${2:-0} )) -lt 300 ] && return
  esn=$(/bin/emr-cat e 2> /dev/null)
  curl -q --noproxy '*' -s -m 5 -o /dev/null -X POST -H 'Content-Type: text/plain' --data-binary "$b" \
       "http://$host:8080/api-sdk/wally_report?serial=$esn" 2> /dev/null
  echo "$sum $now" > "$S/report"
}

# ---------------------------------------------------------------------------------------------------------------
# state for Home Assistant: asleep (the engine also sends it the moment it changes), battery, CPU and head
# temperatures, sent to wire-pod when any temperature moves by 2 C or more, and every 5 minutes so wire-pod has
# them after a restart
STATE_SENT=""
STATE_TEMP=""
STATE_CPU=""
STATE_HEAD=""
# CPU temperature in C: the hottest of the cpu*-lowf thermal zones (cpu0-2-lowf, cpu1-3-lowf)
cpu_temp() {
  best=""
  for z in /sys/class/thermal/thermal_zone*; do
    case "$(cat "$z/type" 2> /dev/null)" in cpu*-lowf) ;; *) continue ;; esac
    t=$(cat "$z/temp" 2> /dev/null) || continue
    case "$t" in ''|*[!0-9-]*) continue ;; esac
    [ "$t" -gt 1000 ] && t=$(( t / 1000 ))     # millidegrees on this kernel
    { [ -z "$best" ] || [ "$t" -gt "$best" ]; } && best=$t
  done
  echo "$best"
}
moved() {   # moved <new> <last>: true if both are set and differ by 2 or more
  [ -n "$1" ] && [ -n "$2" ] || return 1
  d=$(( $1 - $2 )); [ $d -lt 0 ] && d=$(( -d ))
  [ $d -ge 2 ]
}
state_report() {
  asleep=$(cat /tmp/wally_asleep 2> /dev/null); [ -n "$asleep" ] || asleep=off
  temp=$(sed -n 's/.* \(-\{0,1\}[0-9]*\)C.*/\1/p' /tmp/wally_battery 2> /dev/null)
  cputemp=$(cpu_temp)
  headtemp=$(sed -n 's/^\(-\{0,1\}[0-9][0-9]*\)$/\1/p' /tmp/wally_head_temp 2> /dev/null)   # IMU chip in the head
  now=$(date +%s)
  due=0
  [ $(( now - ${STATE_SENT:-0} )) -ge 300 ] && due=1
  moved "$temp" "$STATE_TEMP" && due=1
  moved "$cputemp" "$STATE_CPU" && due=1
  moved "$headtemp" "$STATE_HEAD" && due=1
  [ "$due" = 1 ] || return
  set -- "asleep=$asleep"
  [ -n "$temp" ] && set -- "$@" "temp_c=$temp"
  [ -n "$cputemp" ] && set -- "$@" "cpu_temp_c=$cputemp"
  [ -n "$headtemp" ] && set -- "$@" "head_temp_c=$headtemp"
  sh /anki/bin/wally-event.sh "$@"
  STATE_TEMP=$temp
  STATE_CPU=$cputemp
  STATE_HEAD=$headtemp
  STATE_SENT=$now
}

# ---------------------------------------------------------------------------------------------------------------
say "started"
tick=0
while :; do
  apply_name
  overlay_fetch
  report_settings
  state_report
  if [ $(( tick % 4 )) = 0 ]; then
    vitals
    crash_note
  fi
  tick=$(( tick + 1 ))
  sleep 15
done
