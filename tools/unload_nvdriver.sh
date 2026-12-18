#!/bin/sh
# Cleanly unload the development nvidia_rs driver without rebooting.
#
# nvidia_rs enables PCI bus mastering under a module self-pin (DMA ownership),
# so plain `rmmod nvidia_rs` fails with "Module nvidia_rs is in use" until the
# GPU is unbound from its PCI driver and the DMA lease retires.  This method
# performs the whole sequence: unmount the dev-node aliases, unbind PCI and
# platform devices from nvidia_rs, unload display/companion modules and
# nvidia_rs, then leaves the GPU unbound (pass --restore-stock to let stock nvidia
# take the unbound devices back; note that loading stock nvidia base and then
# removing it before a later nvdriver load currently leaves the next GSP-RM
# display session timing out with 0x65, so development reload loops should keep
# the default unbound behavior).
#
#   sudo tools/unload_nvdriver.sh [--bdf DDDD:BB:DD.F] [--restore-stock|--no-restore-stock]
#
# --bdf limits PCI unbinding to one GPU and refuses if another GPU is also
# bound to nvidia_rs (rmmod still needs every bound device released).
set -u
cd "$(dirname "$0")/.." || exit 2

if [ "$(id -u)" -eq 0 ]; then
    SUDO=
else
    SUDO=sudo
fi

usage() {
    echo "Usage: $0 [--bdf DOMAIN:BUS:DEV.FN] [--restore-stock|--no-restore-stock]"
    echo "  unbind nvidia_rs devices and unload nvidia_rs without a power cycle."
    echo "  --restore-stock     load stock nvidia afterwards (optional; next nvdriver load may wedge)"
    echo "  --no-restore-stock  leave the GPU unbound (default)"
}

BDF=
RESTORE_STOCK=0
while [ "$#" -gt 0 ]; do
    case "$1" in
        --bdf)
            [ "$#" -ge 2 ] || { usage >&2; exit 2; }
            BDF=$(printf '%s' "$2" | tr 'A-F' 'a-f')
            shift 2
            ;;
        --restore-stock)
            RESTORE_STOCK=1
            shift
            ;;
        --no-restore-stock)
            RESTORE_STOCK=0
            shift
            ;;
        -h|--help)
            usage
            exit 0
            ;;
        *)
            echo "unknown argument: $1" >&2
            usage >&2
            exit 2
            ;;
    esac
done

if [ -n "$BDF" ]; then
    case "$BDF" in
        [0-9a-f][0-9a-f][0-9a-f][0-9a-f]:[0-9a-f][0-9a-f]:[0-9a-f][0-9a-f].[0-7]) ;;
        *) echo "invalid --bdf: $BDF" >&2; exit 2 ;;
    esac
fi

MODULES="nvidia_rs_drm nvidia_rs_modeset nvidia_rs_peermem nvidia_rs_modeset_bridge nvidia_rs_uvm_bridge nvidia_rs"

bound_pci() {
    for d in /sys/bus/pci/drivers/nvidia_rs/*:*:*.*; do
        [ -e "$d" ] || continue
        printf '%s\n' "${d##*/}"
    done
}

bound_platform() {
    for d in /sys/bus/platform/drivers/nvidia_rs_gv11b/*; do
        [ -e "$d" ] && [ -L "$d" ] || continue
        [ "${d##*/}" = module ] && continue
        printf '%s\n' "${d##*/}"
    done
}

diagnose() {
    echo "--- nvidia_rs unload diagnostics ---" >&2
    for m in $MODULES; do
        if [ -r "/sys/module/$m/refcnt" ]; then
            printf '%s refcnt=%s\n' "$m" "$(cat "/sys/module/$m/refcnt")" >&2
        fi
    done
    pci_left=$(bound_pci)
    plat_left=$(bound_platform)
    [ -n "$pci_left" ] && printf 'still bound (PCI): %s\n' "$pci_left" >&2
    [ -n "$plat_left" ] && printf 'still bound (platform): %s\n' "$plat_left" >&2
    $SUDO dmesg 2>/dev/null | tail -25 >&2 || true
    echo "Hint: if nvidia_rs reports 'retaining RM file for failed-close retry', a" >&2
    echo "failed file close is holding a module pin until its retry succeeds." >&2
}

if [ -n "$BDF" ] && [ -d /sys/bus/pci/drivers/nvidia_rs ]; then
    others=$(bound_pci | grep -vx "$BDF" || true)
    if [ -n "$others" ]; then
        echo "refusing: nvidia_rs is also bound to: $others" >&2
        echo "unbind all of them (omit --bdf) before rmmod." >&2
        exit 2
    fi
fi

# Stop the persistence daemon if it is active; it would otherwise hold a GPU node.
PERSISTED=0
if [ "$RESTORE_STOCK" -eq 1 ] && command -v systemctl >/dev/null 2>&1 && \
   systemctl is-active --quiet nvidia-persistenced 2>/dev/null; then
    PERSISTED=1
    echo "stopping nvidia-persistenced"
    if ! $SUDO timeout --kill-after=5s 30s systemctl stop nvidia-persistenced; then
        echo "error: failed to stop nvidia-persistenced; not touching nvidia_rs" >&2
        exit 1
    fi
fi

# Drop the /dev/nvidia* aliases before removing the driver's device nodes.
if [ -f tools/bind_dev_nodes.sh ]; then
    if ! $SUDO bash tools/bind_dev_nodes.sh --unbind; then
        echo "error: failed to unmount /dev/nvidia* aliases; not unbinding nvidia_rs" >&2
        exit 1
    fi
fi

if [ -d /sys/bus/pci/drivers/nvidia_rs ]; then
    for b in $(bound_pci); do
        if [ -n "$BDF" ] && [ "$b" != "$BDF" ]; then
            continue
        fi
        echo "unbinding PCI device $b from nvidia_rs"
        if ! $SUDO timeout --kill-after=5s 60s sh -c \
            'printf "%s\n" "$1" > /sys/bus/pci/drivers/nvidia_rs/unbind' _ "$b"; then
            echo "error: unbind of $b did not complete within 60s" >&2
            diagnose
            exit 1
        fi
        if [ -e "/sys/bus/pci/devices/$b/driver" ] && \
           [ "$(basename "$(readlink -f "/sys/bus/pci/devices/$b/driver")")" = nvidia_rs ]; then
            echo "error: $b is still bound to nvidia_rs after unbind" >&2
            diagnose
            exit 1
        fi
    done
fi

if [ -d /sys/bus/platform/drivers/nvidia_rs_gv11b ]; then
    for pdev in $(bound_platform); do
        echo "unbinding platform device $pdev from nvidia_rs_gv11b"
        if ! $SUDO timeout --kill-after=5s 60s sh -c \
            'printf "%s\n" "$1" > /sys/bus/platform/drivers/nvidia_rs_gv11b/unbind' _ "$pdev"; then
            echo "error: unbind of platform device $pdev did not complete within 60s" >&2
            diagnose
            exit 1
        fi
    done
fi

for m in $MODULES; do
    [ -e "/sys/module/$m" ] || continue
    echo "unloading $m"
    if ! $SUDO timeout --kill-after=5s 60s rmmod "$m"; then
        echo "error: rmmod $m failed" >&2
        diagnose
        exit 1
    fi
done

if [ -e /sys/module/nvidia_rs ]; then
    echo "error: nvidia_rs is still loaded after rmmod" >&2
    diagnose
    exit 1
fi

if [ "$RESTORE_STOCK" -eq 1 ]; then
    if command -v modprobe >/dev/null 2>&1 && modinfo -n nvidia >/dev/null 2>&1; then
        echo "restoring stock nvidia"
        if ! $SUDO timeout --kill-after=5s 60s modprobe nvidia; then
            echo "error: nvidia_rs unloaded, but stock nvidia failed to load" >&2
            diagnose
            exit 1
        fi
    else
        echo "note: stock nvidia module not found; devices are left unbound" >&2
    fi
fi

if [ "$PERSISTED" -eq 1 ] && [ "$RESTORE_STOCK" -eq 1 ]; then
    if ! $SUDO timeout --kill-after=5s 30s systemctl start nvidia-persistenced 2>/dev/null; then
        echo "warning: nvidia-persistenced did not restart" >&2
    fi
elif [ "$PERSISTED" -eq 1 ]; then
    echo "note: nvidia-persistenced was stopped and not restarted" >&2
fi

echo "nvidia_rs unloaded cleanly."
