#!/bin/sh
# Keep this entry point for older dashboards. A remotely initiated automatic
# update would replace this build with upstream firmware.
logger -t wally-update "Dashboard updates disabled in local privacy builds"
exit 0
