#!/system/bin/sh
MODDIR=${0%/*}

SRC="$MODDIR/common/spoof/cpuinfo"
DST="/data/local/tmp/adreno_830_cpuinfo"

if [ -f "$SRC" ]; then
  # Keep a readable copy for apps that look for the profile on /data/local/tmp
  cp -f "$SRC" "$DST" 2>/dev/null
  chmod 0644 "$DST" 2>/dev/null

  # Spoof /proc/cpuinfo system-wide. This is ROM independent and does not
  # require hooking libc in every process (which caused UI crashes).
  mount -o bind "$SRC" /proc/cpuinfo 2>/dev/null
fi
