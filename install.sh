#!/system/bin/sh
SKIPMOUNT=false
PROPFILE=true
POSTFSDATA=true
LATESTARTSERVICE=true
SKIPUNZIP=1

[ $(getprop ro.system.build.version.sdk) -lt 34 ] && echo "- Android 14+ is required!" && abort

sleep 1
ui_print "***********************************"
ui_print "         Adreno GPU Tweaks"
ui_print "***********************************"
sleep 1
ui_print "⣇⣿⠘⣿⣿⣿⡿⡿⣟⣟⢟⢟⢝⠵⡝⣿⡿⢂⣼⣿⣷⣌⠩⡫⡻⣝⠹⢿⣿⣷
⡆⣿⣆⠱⣝⡵⣝⢅⠙⣿⢕⢕⢕⢕⢝⣥⢒⠅⣿⣿⣿⡿⣳⣌⠪⡪⣡⢑⢝⣇
⡆⣿⣿⣦⠹⣳⣳⣕⢅⠈⢗⢕⢕⢕⢕⢕⢈⢆⠟⠋⠉⠁⠉⠉⠁⠈⠼⢐⢕⢽"
sleep 0.1
ui_print "⡗⢰⣶⣶⣦⣝⢝⢕⢕⠅⡆⢕⢕⢕⢕⢕⣴⠏⣠⡶⠛⡉⡉⡛⢶⣦⡀⠐⣕⢕
⡝⡄⢻⢟⣿⣿⣷⣕⣕⣅⣿⣔⣕⣵⣵⣿⣿⢠⣿⢠⣮⡈⣌⠨⠅⠹⣷⡀⢱⢕
⡝⡵⠟⠈⢀⣀⣀⡀⠉⢿⣿⣿⣿⣿⣿⣿⣿⣼⣿⢈⡋⠴⢿⡟⣡⡇⣿⡇⡀⢕"
sleep 0.1
ui_print "⡝⠁⣠⣾⠟⡉⡉⡉⠻⣦⣻⣿⣿⣿⣿⣿⣿⣿⣿⣧⠸⣿⣦⣥⣿⡇⡿⣰⢗⢄
⠁⢰⣿⡏⣴⣌⠈⣌⠡⠈⢻⣿⣿⣿⣿⣿⣿⣿⣿⣿⣿⣬⣉⣉⣁⣄⢖⢕⢕⢕
⡀⢻⣿⡇⢙⠁⠴⢿⡟⣡⡆⣿⣿⣿⣿⣿⣿⣿⣿⣿⣿⣿⣿⣿⣿⣿⣷⣵⣵⣿"
sleep 0.1
ui_print "⡻⣄⣻⣿⣌⠘⢿⣷⣥⣿⠇⣿⣿⣿⣿⣿⣿⠛⠻⣿⣿⣿⣿⣿⣿⣿⣿⣿⣿⣿
⣷⢄⠻⣿⣟⠿⠦⠍⠉⣡⣾⣿⣿⣿⣿⣿⣿⢸⣿⣦⠙⣿⣿⣿⣿⣿⣿⣿⣿⠟
⡕⡑⣑⣈⣻⢗⢟⢞⢝⣻⣿⣿⣿⣿⣿⣿⣿⠸⣿⠿⠃⣿⣿⣿⣿⣿⣿⡿⠁⣠"
sleep 0.1
ui_print "⡝⡵⡈⢟⢕⢕⢕⢕⣵⣿⣿⣿⣿⣿⣿⣿⣿⣿⣶⣶⣿⣿⣿⣿⣿⠿⠋⣀⣈⠙
⡝⡵⡕⡀⠑⠳⠿⣿⣿⣿⣿⣿⣿⣿⣿⣿⣿⣿⣿⣿⣿⠿⠛⢉⡠⡲⡫⡪⡪⡣"
sleep 0.1
ui_print "***********************************"
sleep 0.5
ui_print "- Device : $(getprop ro.product.manufacturer), $(getprop ro.product.device), $(getprop ro.product.cpu.abi)"
sleep 0.5
ui_print "- SELinux Status : $(getenforce)"
sleep 0.5
ui_print "- Kernel Version : $(uname -r)"
sleep 0.1
ui_print "***********************************"

check_zygisk() {
  ZYGISK_NEXT_PATH="/data/adb/modules/zygisksu"
  REZYGISK_PATH="/data/adb/modules/rezygisk"

sleep 0.1
  ui_print "       ¡ Zygisk Detection !      "
sleep 0.1
  ui_print "***********************************"
sleep 0.1

  ZN_ACTIVE=false; RZ_ACTIVE=false
  [ -d "$ZYGISK_NEXT_PATH" ] && [ ! -f "$ZYGISK_NEXT_PATH/disable" ] && ZN_ACTIVE=true
  [ -d "$REZYGISK_PATH" ]    && [ ! -f "$REZYGISK_PATH/disable" ]    && RZ_ACTIVE=true
  ZYGISK_INSTALLED=false
  { [ -d "$ZYGISK_NEXT_PATH" ] || [ -d "$REZYGISK_PATH" ]; } && ZYGISK_INSTALLED=true

  if command -v magisk >/dev/null; then
    ZYGISK_STATUS=$(magisk --sqlite "SELECT value FROM settings WHERE key='zygisk';" 2>/dev/null)
    if [ "$ZYGISK_STATUS" = "value=1" ]; then
      ui_print " ✗ Magisk: Built-in Zygisk Enabled!"
      ui_print " ➤ Disable Native Zygisk in Magisk Settings"
      ui_print " ➤ ReZygisk / Zygisk Next need it OFF"
      abort "Installation cancelled: Magisk native Zygisk must be OFF"
    fi
  fi

  if $RZ_ACTIVE; then
    ui_print " ✔ ReZygisk Active    "
  elif $ZN_ACTIVE; then
    ui_print " ✔ Zygisk Next Active  "
  elif $ZYGISK_INSTALLED; then
    ui_print " ✗ Zygisk Module Disabled!"
    ui_print " ➤ Enable ReZygisk / Zygisk Next in your root manager"
    abort "Installation cancelled: Zygisk module disabled"
  else
    ui_print " ✗ No Zygisk Module Found!"
    ui_print " ➤ Install ReZygisk or Zygisk Next       "
    abort "Installation cancelled: ReZygisk and Zygisk Next were not found"
  fi
}

check_zygisk

sleep 0.5
ui_print "***********************************"
ui_print "           Installing..."
ui_print "************         **************"
sleep 0.2
ui_print "           *         *"

unzip -o "$ZIPFILE" -d "$MODPATH" >&2
  
cp -f $MODPATH/common/scripts/service.sh $MODPATH/service.sh
cp -f $MODPATH/common/scripts/post-fs-data.sh $MODPATH/post-fs-data.sh
cp -f $MODPATH/common/scripts/action.sh $MODPATH/action.sh
cp -f $MODPATH/common/spoof/cpuinfo $MODPATH/adreno_830_cpuinfo
cp -f $MODPATH/common/props/system.prop $MODPATH/system.prop
cp -f $MODPATH/common/surfaceflinger/arm64 $MODPATH/SurfaceFlinger
cp -f $MODPATH/common/eye.png $MODPATH/eye.png
rm -rf \
    "$MODPATH/common" \
    "$MODPATH/banner.png" \
    "$MODPATH/README.md" \
    "$MODPATH/CHANGELOG.md" \
    "$MODPATH/LICENSE"

BACKUP="$MODPATH/persist_backup.prop"
: > "$BACKUP"
for prop in $(grep -E '^persist\.' "$MODPATH/system.prop" | tr -d '\r' | cut -d= -f1 | sort -u); do
  val=$(resetprop "$prop" 2>/dev/null)
  [ -n "$val" ] && echo "$prop=$val" >> "$BACKUP"
done

set_permissions() {
  set_perm_recursive $MODPATH 0 0 0755 0644
  set_perm $MODPATH/service.sh 0 0 0777
  set_perm $MODPATH/action.sh 0 0 0777
  set_perm $MODPATH/post-fs-data.sh 0 0 0777
  set_perm $MODPATH/SurfaceFlinger 0 0 0777
  set_perm $MODPATH/system/etc/ 0 0 0777
  set_perm $MODPATH/system/vendor/etc/ 0 0 0777
  set_perm_recursive $MODPATH/system/vendor/lib  0 0 0755 0644 u:object_r:same_process_hal_file:s0
  set_perm_recursive $MODPATH/system/vendor/lib64 0 0 0755 0644 u:object_r:same_process_hal_file:s0
}

set_permissions

sleep 1 
ui_print "************         **************"
ui_print "       Running GPU Cleaner..." 
ui_print "************         **************"
sleep 0.2
ui_print "           *         *"

find /data/user_de/*/*/*cache/* -iname "*shader*" -exec rm -rf {} +
find /data/data/* -iname "*shader*" -exec rm -rf {} +
find /data/data/* -iname "*graphitecache*" -exec rm -rf {} +
find /data/data/* -iname "*gpucache*" -exec rm -rf {} +
find /data_mirror/data*/*/*/*/* -iname "*shader*" -exec rm -rf {} +
find /data_mirror/data*/*/*/*/* -iname "*graphitecache*" -exec rm -rf {} +
find /data_mirror/data*/*/*/*/* -iname "*gpucache*" -exec rm -rf {} +

sleep 1
ui_print "************         **************"
ui_print "      SUCESSFULLY INSTALLED." 
ui_print "************         **************"
sleep 0.2
ui_print "           *         *"
sleep 0.2
ui_print "************         **************"
ui_print "           ¡REBOOT NOW!"
ui_print "***********************************"
rm -rf $MODPATH/install.sh