#!/bin/sh
set -eu

PROJECT_DIR=$(CDPATH= cd -- "$(dirname -- "$0")" && pwd)
ADB=${ADB:-adb}
TARGET=${TC002_TARGET:?Set TC002_TARGET to the device address, for example 192.168.1.123:5555}
LIB=${NOISE_GARDEN_LIB:-$PROJECT_DIR/libzkgui.so}
UI="$PROJECT_DIR/ui/petAnimation.ftu"
CFG="$PROJECT_DIR/deploy/EasyUI.cfg"

test -f "$LIB"
test -f "$UI"
test -f "$CFG"

if ! "$ADB" connect "$TARGET"; then
	"$ADB" kill-server || true
	"$ADB" start-server
	"$ADB" connect "$TARGET"
fi
"$ADB" -s "$TARGET" shell mkdir -p /tmp/ui
"$ADB" -s "$TARGET" push "$LIB" /tmp/libzkgui.so
"$ADB" -s "$TARGET" push "$UI" /tmp/ui/petAnimation.ftu
"$ADB" -s "$TARGET" push "$CFG" /tmp/EasyUI.cfg
"$ADB" -s "$TARGET" shell setprop ctl.restart zkswe

echo "Noise Garden is running temporarily on $TARGET"
echo "Power-cycle the TC002 to restore the official application."
