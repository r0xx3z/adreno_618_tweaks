#!/system/bin/sh
MODDIR=${0%/*}

# Prepare spoof files in a world-readable location for Zygisk hooks
SRC="$MODDIR/common/spoof/cpuinfo"
DST="/data/local/tmp/adreno_830_cpuinfo"
if [ -f "$SRC" ]; then
  cp -f "$SRC" "$DST" 2>/dev/null
  chmod 0644 "$DST" 2>/dev/null
fi
