#!/bin/sh
# SPDX-License-Identifier: GPL-3.0-or-later
# Copyright (C) 2026 The Reluva contributors
# Generate current shaders outside the source tree; see docs/TESTING.md.
set -eu
cd "$(dirname "$0")"
if [ "$#" -ne 1 ]; then
    echo "Usage: build.sh /absolute/path/to/retrogiva_generated_shaders.h" >&2
    exit 2
fi
exec python3 generate.py --source . --output "$1"
