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

# Spoof /proc/cpuinfo without hooking libc in every process.
if [ -f "$CPUINFO" ]; then
  cp -f "$CPUINFO" "$DST" 2>/dev/null
  chmod 0644 "$DST" 2>/dev/null
  if mount -o bind "$CPUINFO" /proc/cpuinfo 2>/dev/null; then
    log_msg "cpuinfo bind OK"
  else
    log_msg "cpuinfo bind failed"
  fi
else
  log_msg "cpuinfo missing: $CPUINFO"
fi

# Magisk magic-mounts everything under system/. Both libgsl.so blobs are kept
# in optional/libgsl/ so they are present in the module but never mounted.
# Force the ROM's own vendor libgsl back over the mount points: foreign GSL
# builds abort system_server/bootanimation in QueryIonHeaps() on 618 kernels.
VENDOR_DEV=$(grep -m1 ' /vendor ' /proc/mounts | cut -d' ' -f1)
if [ -n "$VENDOR_DEV" ]; then
  TMP="/data/local/tmp/adreno_vendor_orig"
  mkdir -p "$TMP" 2>/dev/null
  if mount -o ro "$VENDOR_DEV" "$TMP" 2>/dev/null; then
    for bit in lib lib64; do
      SRC="$TMP/$bit/libgsl.so"
      [ -f "$SRC" ] || continue
      if mount -o bind "$SRC" "/vendor/$bit/libgsl.so" 2>/dev/null; then
        log_msg "restored /vendor/$bit/libgsl.so"
      else
        log_msg "restore failed /vendor/$bit/libgsl.so"
      fi
    done
    umount "$TMP" 2>/dev/null
  else
    log_msg "vendor mount failed: $VENDOR_DEV"
  fi
else
  log_msg "vendor device not found"
fi

log_msg "post-fs-data end"
