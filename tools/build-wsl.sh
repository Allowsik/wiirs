#!/usr/bin/env bash
set -euo pipefail

project="$(cd -- "$(dirname -- "${BASH_SOURCE[0]}")/.." && pwd)"
local_sdk="${XDG_CACHE_HOME:-$HOME/.cache}/wrs-simulator-devkit/opt/devkitpro"
prior_sdk="$HOME/.cache/wrs-devkit/opt/devkitpro"

if [[ -x "${DEVKITPRO:-/opt/devkitpro}/devkitPPC/bin/powerpc-eabi-gcc" ]]; then
    sdk="${DEVKITPRO:-/opt/devkitpro}"
elif [[ -x "$prior_sdk/devkitPPC/bin/powerpc-eabi-gcc" &&
        -f "$prior_sdk/libogc/lib/wii/libogc.a" &&
        -x "$prior_sdk/tools/bin/elf2dol" ]]; then
    sdk="$prior_sdk"
else
    sdk="$local_sdk"
    if [[ ! -x "$sdk/devkitPPC/bin/powerpc-eabi-gcc" ||
          ! -f "$sdk/libogc/lib/wii/libogc.a" ||
          ! -x "$sdk/tools/bin/elf2dol" ]]; then
        if [[ "$(uname -m)" != x86_64 ]]; then
            echo "Ta automatyczna konfiguracja wymaga dystrybucji WSL x86_64." >&2
            exit 1
        fi
        for program in curl python3 sha256sum tar; do command -v "$program" >/dev/null; done
        work="$(mktemp -d)"
        trap 'rm -f -- "$work/sdk.tgz"; rmdir -- "$work"' EXIT
        digest=fb5f9ba398dcc0db5f31c67dc2ffe7941de66d4e26179cccb04b8725d003bba7
        token="$(curl -fsSL 'https://auth.docker.io/token?service=registry.docker.io&scope=repository:devkitpro/devkitppc:pull' |
            python3 -c 'import json,sys; print(json.load(sys.stdin)["token"])')"
        curl -fL --retry 2 -H "Authorization: Bearer $token" \
            "https://registry-1.docker.io/v2/devkitpro/devkitppc/blobs/sha256:$digest" \
            -o "$work/sdk.tgz"
        printf '%s  %s\n' "$digest" "$work/sdk.tgz" | sha256sum --check
        mkdir -p -- "${sdk%/opt/devkitpro}"
        tar --no-same-owner -xzf "$work/sdk.tgz" -C "${sdk%/opt/devkitpro}" \
            opt/devkitpro/devkitPPC opt/devkitpro/libogc opt/devkitpro/tools
    fi
fi

printf 'Uzywam SDK: %s\n' "$sdk"
"$sdk/devkitPPC/bin/powerpc-eabi-gcc" --version | sed -n '1p'
if command -v make >/dev/null; then
    DEVKITPRO="$sdk" DEVKITPPC="$sdk/devkitPPC" make -C "$project"
else
    cd -- "$project"
    "$sdk/devkitPPC/bin/powerpc-eabi-gcc" -I"$sdk/libogc/include" \
        -DGEKKO -mrvl -mcpu=750 -meabi -mhard-float -O2 -Wall -Wextra -Werror -std=gnu11 \
        source/wii.c source/game.c source/render.c source/art_data.c source/closeup_data.c source/music.c \
        -L"$sdk/libogc/lib/wii" -lwiiuse -lbte -lasnd -logc -lm -o wrs-mini-simulator.elf
    "$sdk/tools/bin/elf2dol" wrs-mini-simulator.elf apps/wrs-mini-simulator/boot.dol
fi

test -s "$project/apps/wrs-mini-simulator/boot.dol"
printf 'Gotowe: %s/apps/wrs-mini-simulator/boot.dol\n' "$project"
