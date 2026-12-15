#!/usr/bin/env bash
# Convenience wrapper for the nRF52833 Feather board.
# Forwards all arguments to run.sh with the chip fixed to nrf52833.
# Usage: ./run833.sh [build|flash|full]
set -euo pipefail
cd -- "$(dirname -- "$0")"
exec ./run.sh "${1-flash}" nrf52833
