#!/system/bin/sh
MODDIR=${0%/*}

CPUINFO="$MODDIR/adreno_830_cpuinfo"
DST="/data/local/tmp/adreno_830_cpuinfo"
LOG="/data/local/tmp/adreno_postfs.log"

log_msg() {
  echo "$*" >> "$LOG"
}

: > "$LOG"
log_msg "post-fs-data start"

# Keep the Adreno 830-class profile available for apps that look for it in
# /data/local/tmp. Do NOT bind it over /proc/cpuinfo: Qualcomm's HWC reads
# /proc/cpuinfo at boot and aborts (StrategyImpl::SetNextIdleTime) when the
# Hardware field no longer matches the device's real SoC.
if [ -f "$CPUINFO" ]; then
  cp -f "$CPUINFO" "$DST" 2>/dev/null
  chmod 0644 "$DST" 2>/dev/null
  log_msg "cpuinfo profile copied to $DST"
else
  log_msg "cpuinfo profile missing: $CPUINFO"
fi

# All foreign vendor binaries are stored under optional/ and are never
# magic-mounted over the ROM's own /vendor libraries. This keeps the module
# usable across ROMs and avoids ABI/dmabufheap/HWC crashes at boot.
log_msg "vendor binaries: ROM defaults kept"

log_msg "post-fs-data end"
