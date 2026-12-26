#!/bin/sh
#
# platform/config/bin/wally-update.sh
#
# "Update now" on wire-pod's robot page (app intent intent_wally_setting "update=now", run by vic-engine as the
# engine user): look for a WallyOS update at once instead of at the hourly check's random time, install it, and
# leave it for a restart (no automatic reboot). Uses the same one-shot start the robot makes right after it gets
# Internet (update-engine-oneshot: no random wait). wally-services.sh reports the progress to wire-pod
# (update= in the settings report). docs/wirepod-interface.md.
#

STATE=/tmp/wally_update_state      # "<time> <state>", read by wally-services.sh
state() { echo "$(date +%s) $*" > "$STATE"; logger -t wally-update "$*"; }

# already installed, waiting for a restart
if [ -s /run/update-engine/done ]; then
  state ready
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

# an update that is already downloading carries on
if systemctl -q is-active update-engine.service && [ "$(cat /run/update-engine/phase 2> /dev/null)" = download ]; then
  state started
  exit 0
fi

state started
touch /tmp/wally_update_now          # update-engine: don't reboot when done (it removes this)
# stop a waiting hourly check, then start at once (both allowed for the anki group in /etc/sudoers.d/anki)
sudo -n /bin/systemctl stop update-engine.service
if ! sudo -n /bin/systemctl restart update-engine-oneshot; then
  rm -f /tmp/wally_update_now
  state "error could not start the update"
fi
