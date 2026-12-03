#!/bin/bash
set -e
VMDK="$1"

if [ -d "/mnt/c/Users" ]; then
    cp "$VMDK" /mnt/c/Users/acer/Desktop/valkyrium.vmdk
    echo "Copied to Windows Desktop: valkyrium.vmdk"
elif command -v vmware >/dev/null 2>&1; then
    vmware &
else
    echo "Built: $VMDK"
fi
