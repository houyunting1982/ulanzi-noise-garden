#!/bin/zsh
set -u

SCRIPT_DIR=${0:A:h}
if [[ -f "$SCRIPT_DIR/run-temporary.sh" ]]; then
	PACKAGE_DIR="$SCRIPT_DIR"
else
	PACKAGE_DIR="${SCRIPT_DIR:h}"
fi
TARGET_FILE="$HOME/.ulanzi-noise-garden-target"

find_adb() {
	if command -v adb >/dev/null 2>&1; then
		command -v adb
		return
	fi
	for candidate in /opt/homebrew/bin/adb /usr/local/bin/adb "$PACKAGE_DIR/platform-tools/adb"; do
		if [[ -x "$candidate" ]]; then
			print -r -- "$candidate"
			return
		fi
	done
	return 1
}

ADB_PATH=$(find_adb) || {
	print "Android Platform Tools was not found."
	print "Install it with:  brew install android-platform-tools"
	print "Then double-click this file again."
	print
	read "?Press Return to close..."
	exit 1
}

saved_target=""
if [[ -f "$TARGET_FILE" ]]; then
	saved_target=$(<"$TARGET_FILE")
fi

if [[ -n "$saved_target" ]]; then
	read "device_ip?TC002 address [$saved_target]: "
	device_ip=${device_ip:-$saved_target}
else
	read "device_ip?TC002 IP address (for example 192.168.1.123): "
fi

if [[ -z "${device_ip:-}" ]]; then
	print "No device address was entered."
	read "?Press Return to close..."
	exit 1
fi

if [[ "$device_ip" == *:* ]]; then
	target="$device_ip"
else
	target="$device_ip:5555"
fi
print -r -- "$device_ip" > "$TARGET_FILE"

export ADB="$ADB_PATH"
export TC002_TARGET="$target"
export NOISE_GARDEN_LIB="$PACKAGE_DIR/libzkgui.so"

print "Starting Noise Garden on $target ..."
if "$PACKAGE_DIR/run-temporary.sh"; then
	print
	print "Noise Garden is running. You may close this window."
	status=0
else
	print
	print "Could not start Noise Garden. Check that the clock and this Mac use the same Wi-Fi."
	status=1
fi

read "?Press Return to close..."
exit $status
