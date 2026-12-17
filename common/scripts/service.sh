#!/system/bin/sh
until [ "$(getprop sys.boot_completed)" -eq 1 ]; do
  sleep 20
done

su -lp 2000 -c "cmd notification post -S bigtext -t 'Adreno 618 Tweaks' 'Tag' 'Installing...'" > /dev/null 2>&1

# Check if the ROM used is HyperOS 4 to add the flag that prevents SystemUI crashes.
ROM_VERSION="$(getprop ro.mi.os.version.name)"

if [ "$ROM_VERSION" = "OS4.0" ]; then
    setprop debug.sf.disable_hwc 1
fi

# Apply chmod
apply_perm() {
    find "$1" -type f -exec chmod 644 {} + 2>/dev/null
}

for path in \
/data/adb/modules/adrenogputweaks \
/sys/devices/system/cpu \
/sys/module \
/sys/class/kgsl \
/sys/class/thermal \
/proc/sys \
/data/vendor/thermal 
do
    apply_perm "$path"
done

######################################
## SURFACEFLINGER SETTINGS ##
mode=120hz
binary=/data/adb/modules/adrenogputweaks/SurfaceFlinger
if [ ! -x "$binary" ]; then
	chmod +x "$binary"
fi
"$binary" "--${mode}"
######################################

## CPU SETTINGS ##

# Online all available cores (Adreno 618 devices vary: 6/8 cores)
for cpu in /sys/devices/system/cpu/cpu[0-9]*; do
    [ -e "$cpu/online" ] && echo "1" > "$cpu/online" 2>/dev/null
done

# Build cpuset mask dynamically (max performance)
CPU_LIST=$(cat /dev/cpuset/top-app/cpus 2>/dev/null)
[ -z "$CPU_LIST" ] && CPU_LIST=$(cat /dev/cpuset/cpus 2>/dev/null)
if [ -z "$CPU_LIST" ]; then
    LAST_CPU=$(ls -d /sys/devices/system/cpu/cpu[0-9]* 2>/dev/null | sed 's/.*cpu//' | sort -n | tail -1)
    [ -n "$LAST_CPU" ] && CPU_LIST="0-$LAST_CPU" || CPU_LIST="0-7"
fi

# Apply max performance per cpufreq policy (works across Adreno 618 SoC layouts)
for policy in /sys/devices/system/cpu/cpufreq/policy*; do
    [ -d "$policy" ] || continue
    MAXFREQ=$(cat "$policy/cpuinfo_max_freq" 2>/dev/null)
    MINFREQ=$(cat "$policy/cpuinfo_min_freq" 2>/dev/null)
    [ -z "$MAXFREQ" ] && continue
    [ -z "$MINFREQ" ] && MINFREQ="$MAXFREQ"

    echo "performance" > "$policy/scaling_governor" 2>/dev/null
    echo "$MAXFREQ" > "$policy/scaling_max_freq" 2>/dev/null
    echo "$MINFREQ" > "$policy/scaling_min_freq" 2>/dev/null
    [ -e "$policy/scaling_boost_frequencies" ] && echo "$MAXFREQ" > "$policy/scaling_boost_frequencies" 2>/dev/null

    # schedutil/perf hints when available
    [ -e "$policy/schedutil/hispeed_freq" ] && echo "$MAXFREQ" > "$policy/schedutil/hispeed_freq" 2>/dev/null
    [ -e "$policy/schedutil/rtg_boost_freq" ] && echo "$MAXFREQ" > "$policy/schedutil/rtg_boost_freq" 2>/dev/null
    [ -e "$policy/schedutil/hispeed_load" ] && echo "75" > "$policy/schedutil/hispeed_load" 2>/dev/null
done

# Fallback: per-core cpufreq nodes (some kernels expose controls here)
for cpu in /sys/devices/system/cpu/cpu[0-9]*; do
    p="$cpu/cpufreq"
    [ -d "$p" ] || continue
    MAXFREQ=$(cat "$p/cpuinfo_max_freq" 2>/dev/null)
    MINFREQ=$(cat "$p/cpuinfo_min_freq" 2>/dev/null)
    [ -z "$MAXFREQ" ] && continue
    [ -z "$MINFREQ" ] && MINFREQ="$MAXFREQ"

    echo "performance" > "$p/scaling_governor" 2>/dev/null
    echo "$MAXFREQ" > "$p/scaling_max_freq" 2>/dev/null
    echo "$MINFREQ" > "$p/scaling_min_freq" 2>/dev/null
    [ -e "$p/scaling_boost_frequencies" ] && echo "$MAXFREQ" > "$p/scaling_boost_frequencies" 2>/dev/null
    [ -e "$p/schedutil/hispeed_freq" ] && echo "$MAXFREQ" > "$p/schedutil/hispeed_freq" 2>/dev/null
    [ -e "$p/schedutil/rtg_boost_freq" ] && echo "$MAXFREQ" > "$p/schedutil/rtg_boost_freq" 2>/dev/null
    [ -e "$p/schedutil/hispeed_load" ] && echo "75" > "$p/schedutil/hispeed_load" 2>/dev/null
done

# CPU set dev (use all available CPUs for max performance)
set_cpuset() {
  [ -d "/dev/cpuset/$1" ] || return 0
  for f in cpus effective_cpus; do
    [ -e "/dev/cpuset/$1/$f" ] || continue
    chmod 644 "/dev/cpuset/$1/$f" 2>/dev/null
    echo "$CPU_LIST" > "/dev/cpuset/$1/$f" 2>/dev/null
  done
}

set_cpuset audio-app
set_cpuset background
set_cpuset camera-daemon
set_cpuset foreground
set_cpuset foreground/boost
set_cpuset game
set_cpuset gamelite
set_cpuset restricted
set_cpuset system-background
set_cpuset top-app
set_cpuset kernel

# CPU: OC / Schedulers
for entry in \
    "/proc/sys/kernel/perf_cpu_time_max_percent:3" \
    "/proc/sys/kernel/sched_autogroup_enabled:1" \
    "/proc/sys/kernel/sched_child_runs_first:1" \
    "/proc/sys/kernel/sched_tunable_scaling:0" \
    "/proc/sys/kernel/sched_latency_ns:4000000" \
    "/proc/sys/kernel/sched_min_granularity_ns:100000" \
    "/proc/sys/kernel/sched_wakeup_granularity_ns:2000000" \
    "/proc/sys/kernel/sched_migration_cost_ns:5000000" \
    "/proc/sys/kernel/sched_nr_migrate:128" \
    "/proc/sys/kernel/sched_schedstats:0" \
    "/proc/sys/kernel/random/read_wakeup_threshold:64" \
    "/proc/sys/kernel/random/write_wakeup_threshold:128" \
    "/dev/stune/top-app/schedtune.prefer_idle:0" \
    "/dev/stune/top-app/schedtune.boost:1" \
    "/sys/module/msm_performance/parameters/cpu_oc:Y" \
    "/sys/module/msm_performance/parameters/cpu_ov:Y" \
    "/sys/module/msm_performance/parameters/cpu_uc:N" \
    "/sys/module/msm_performance/parameters/cpu_uv:N" 
do
    path="${entry%%:*}"
    val="${entry##*:}"
    [ -w "$path" ] && echo "$val" > "$path" 2>/dev/null
done
      
## GPU SETTINGS ##

# GPU: Max clock / Force bus online / OC / Qualcomm Settings
GPU=/sys/class/kgsl/kgsl-3d0
MAXFREQ=$(cat "$GPU/gpu_available_frequencies" 2>/dev/null | tr ' ' '\n' | sort -n | tail -1)
[ -z "$MAXFREQ" ] && MAXFREQ=$(cat "$GPU/max_gpuclk" 2>/dev/null)
MAXMHZ=$((MAXFREQ / 1000000))

for entry in \
    "$GPU/gpuclk:$MAXFREQ" \
    "$GPU/max_gpuclk:$MAXFREQ" \
    "$GPU/gpuclk_mhz:$MAXMHZ" \
    "$GPU/max_clock_mhz:$MAXMHZ" \
    "$GPU/max_pwrlevel:0" \
    "$GPU/default_pwrlevel:0" \
    "$GPU/min_pwrlevel:0" \
    "$GPU/force_clk_on:1" \
    "$GPU/force_bus_on:1" \
    "$GPU/force_rail_on:1" \
    "$GPU/force_no_nap:1" \
    "$GPU/fsync_enable:0" \
    "$GPU/vsync_enable:0" \
    "$GPU/throttling:0" \
    "/sys/module/adreno_idler/parameters/adreno_idler_active:0" \
    "/sys/module/msm_performance/parameters/gpu_oc:Y" \
    "/sys/module/msm_performance/parameters/gpu_ov:Y" \
    "/sys/module/msm_performance/parameters/gpu_uc:N" \
    "/sys/module/msm_performance/parameters/gpu_uv:N" \
    "/sys/module/workqueue/parameters/power_efficient:N" \
    "/sys/module/msm_performance/parameters/touchboost:1" \
    "/sys/module/sync/parameters/fsync_enabled:N" \
    "/sys/module/sync/parameters/vsync_enabled:N" \
    "/sys/class/kgsl/kgsl-3d0/thermal_pwrlevel:0" \
    "/proc/sys/kernel/sched_boost:1"
do
    path="${entry%%:*}"
    val="${entry##*:}"
    [ -w "$path" ] && echo "$val" > "$path" 2>/dev/null
done


## THERMAL SETTINGS ##

SET_TRIP_POINT_TEMP_MAX=105000

echo 0 > /sys/class/thermal/thermal_zone*/mode

cmd thermalservice override-status 0

for sensor in cpu0 gpu0 npu0 apu0 dsp0 tpu0 vpu0 isp0 spu0 dpu0 pim0 skin pmic0 ddr0 ufs0 modem0 battery; do
    cmd thermalservice inject-temperature CPU light "$sensor" 120.000
done

write() {
    local file="$1" value="$2"
    [ -z "$file" ] || [ -z "$value" ] || [ ! -f "$file" ] && return 1
    chmod +w "$file" 2>/dev/null
    echo "$value" > "$file" 2>/dev/null
}

# GPU / DDR trip points
for THERMAL_ZONE in /sys/class/thermal/thermal_zone*/type; do
    if grep -qE "gpu|ddr" "$THERMAL_ZONE" 2>/dev/null; then
        for TRIP in "${THERMAL_ZONE%/*}"/trip_point_*_temp; do
            cur=$(cat "$TRIP" 2>/dev/null)
            [ -n "$cur" ] && [ "$cur" -lt "$SET_TRIP_POINT_TEMP_MAX" ] && echo "$SET_TRIP_POINT_TEMP_MAX" > "$TRIP"
        done
    fi
done

# Config dexopt / power / thermal props
(
cmd package bg-dexopt-job thermal cutoff
setprop pm.dexopt.disable_bg_dexopt true
cmd device_config put dalvik dexopt disable_bg_dexopt true
pm bg-dexopt-job-disable
cmd device_config put dalvik vm.dexopt thermal_cutoff 0
cmd power set-fixed-performance-mode-enabled true
cmd power set-adaptive-power-saver-enabled false
cmd power set-mode 0
cmd device_config put thermal high_temp_limit 150
cmd device_config put thermal low_temp_limit 150
cmd shortcut reset-throttling
cmd shortcut reset-all-throttling
) >/dev/null 2>&1 &

# Stop thermal services
for thermsvc in $(getprop | grep 'init.svc.*thermal' | cut -d: -f1 | sed 's/[][]//g'); do
    resetprop -n "$thermsvc" "stopped"
done

# Deactivate thermal sys props
for thermsys in $(getprop | grep 'sys.*thermal' | cut -d: -f1 | sed 's/[][]//g'); do
    resetprop -n "$thermsys" "0"
done

# Thermal zone mode disabled
for thermmode in /sys/devices/virtual/thermal/thermal_zone*/mode; do
    chmod 644 "$thermmode" 2>/dev/null
    echo "disabled" > "$thermmode" 2>/dev/null
done

# msm_thermal
find /sys -name enabled -path '*msm_thermal*' 2>/dev/null | while IFS= read -r f; do
    chmod 644 "$f"
    val=$(cat "$f")
    { [ "$val" = 'Y' ] || [ "$val" = '1' ]; } && echo '0' > "$f"
done

# Remove cache thermal
rm -f /data/vendor/thermal/config /data/vendor/thermal/*thermal*

## LOGS SETTINGS ##
find /sys/ \( \
    -name "*log_level*"      -o \
    -name "*debug_mask*"      -o \
    -name "*debug_level*"     -o \
    -name "*log_ue*"        -o \
    -name "*compat-log*"        -o \
    -name "*ep_addr_rxdbg_mask*"        -o \
    -name "*ep_addr_txdbg_mask*"        -o \
    -name "*edac_mc_log*"    -o \
    -name "*fnmode*"    -o \
    -name "*backlight_dimmer*"    -o \
    -name "*rpm_log*"    -o \
    -name "*exception-trace*"    -o \
    -name "*log_level_cmd*" -o \
    -name "*log_level_ctxt*" -o \
    -name "*log_level_pwr*" -o \
    -name "*log_level_mem*" -o \
    -name "*log_level_drv*" -o \
    -name "*log_ecn_error*"   -o \
    -name "*sec_log*"        -o \
    \) -exec sh -c 'echo 0 > "$1" 2>/dev/null' _ {} \; 2>/dev/null

find /proc/sys/ \( -name sched_schedstats -o -name printk -o -name printk_devkmsg -o -name tracing_on \) -exec sh -c '
case "$1" in
    *sched_schedstats|*tracing_on) echo 0 > "$1" ;;
    *printk) echo "0 0 0 0" > "$1" ;;
    *printk_devkmsg) echo off > "$1" ;;
esac' _ {} \; 2>/dev/null

sleep 1

su -lp 2000 -c "cmd notification post -S bigtext -t 'Adreno 618 Tweaks' 'Tag' 'A618T Successfully Installed!!'" > /dev/null 2>&1

exit 0