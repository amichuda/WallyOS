#!/bin/sh
#
# platform/config/bin/wally-update.sh
#
# "Update" on wire-pod's robot page (app intent intent_wally_setting "update=now", run by vic-engine as the
# engine user): look for a WallyOS update at once instead of at the hourly check's random time, install it, and
# restart to finish. Uses the same one-shot start the robot makes right after it gets Internet
# (update-engine-oneshot: no random wait); the marker /tmp/wally_update_now makes update-engine restart him as soon
# as the update is installed. wally-services.sh reports the progress to wire-pod (update= in the settings report).
# docs/wirepod-interface.md.
#

STATE=/tmp/wally_update_state      # "<time> <state>", read by wally-services.sh
MARKER=/tmp/wally_update_now       # update-engine: restart when installed (it removes this)
state() { echo "$(date +%s) $*" > "$STATE"; logger -t wally-update "$*"; }

# already installed by the hourly check, waiting for a restart: restart now
if [ -s /run/update-engine/done ]; then
  state restarting
  sync
  sudo -n /sbin/reboot
  exit 0
fi

# update-engine refuses to update while one of these exists (update-engine.cpp should_inhibit)
if [ -e /anki-devtools ]; then
  state "blocked devtools"
  exit 0
fi
if [ -e /data/data/user-do-not-auto-update ]; then
  state "blocked user"
  exit 0
fi
if [ -e /etc/do-not-auto-update ]; then
  state "blocked system"
  exit 0
fi

state started
touch "$MARKER"

# an update that is already downloading carries on, and restarts him when it is installed
if systemctl -q is-active update-engine.service && [ "$(cat /run/update-engine/phase 2> /dev/null)" = download ]; then
  exit 0
fi

# stop a waiting hourly check, then start at once (both allowed for the anki group in /etc/sudoers.d/anki)
sudo -n /bin/systemctl stop update-engine.service
if ! sudo -n /bin/systemctl restart update-engine-oneshot; then
  rm -f "$MARKER"
  state "error could not start the update"
fi
