#!/system/bin/sh
LOG="/data/local/tmp/adreno_postfs.log"

log_msg() {
  echo "$*" >> "$LOG"
}

: > "$LOG"
log_msg "post-fs-data start"

# All foreign vendor binaries are stored under optional/ and are never
# magic-mounted over the ROM's own /vendor libraries. This keeps the module
# usable across ROMs and avoids ABI/dmabufheap/HWC crashes at boot.
log_msg "vendor binaries: ROM defaults kept"

log_msg "post-fs-data end"
