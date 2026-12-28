#!/usr/bin/env bash
#
# Flash an ELF to a board by name, whichever ST-Link it's on.
# Boards are listed by chip unique ID in boards.conf
# Usage: flash.sh <elf> <board>

set -euo pipefail

if [[ $# -ne 2 ]]; then
    echo "Usage: $0 <elf> <board>"
    exit 1
fi

elf=$1
want=$2
cli=STM32_Programmer_CLI
boards="$(dirname "${BASH_SOURCE[0]}")/boards.conf"

declare -A names
while read -r uid name _; do
    [[ -z "$uid" || "$uid" == \#* ]] || names[$uid]=$name
done < "$boards"

# Connect without resetting the chip
connect() {
    "$cli" -c port=SWD mode=HOTPLUG sn="$@" 2>/dev/null || true
}

# Print the unique ID of the chip behind an ST-Link
board_uid() {
    local addr
    case "$(connect "$1" | grep -oE 'Device ID *: 0x[0-9A-Fa-f]+' | awk '{print $NF}')" in
        0x413) addr=0x1FFF7A10 ;;   # STM32F405/F407
        0x450) addr=0x1FF1E800 ;;   # STM32H743
        *)     return 0 ;;
    esac
    connect "$1" -r32 "$addr" 0xC \
        | grep -oE "$addr : [0-9A-F ]+" | awk '{print $3 $4 $5}' || true
}

found=()
while read -r sn; do
    uid=$(board_uid "$sn" </dev/null)
    name=${names[${uid:-none}]:-unknown}
    echo "ST-Link $sn: $name (${uid:-no chip found})"
    if [[ "$name" == "$want" ]]; then
        found+=("$sn")
    fi
done < <("$cli" -l st-link | grep -oE 'ST-LINK SN *: *[0-9A-Za-z]+' | awk '{print $NF}')

if [[ ${#found[@]} -ne 1 ]]; then
    echo "Expected one $want connected, found ${#found[@]}, not flashing"
    echo "For a new board, add its ID to $boards"
    exit 1
fi

echo "Flashing $want using ST-Link ${found[0]}"
"$cli" -c port=SWD sn="${found[0]}" -w "$elf" -v -rst
