#!/usr/bin/env bash
# Convenience entry point. The target chip is defined in src/config_unify.h
# (UNIFY_CHIP 52833); this script simply forwards to run.sh.
set -euo pipefail
cd -- "$(dirname -- "$0")"
exec ./run.sh "${1-flash}"
