#!/bin/bash
set -eu
cd "$(dirname "$0")/.."
. Static/test-env.sh
# Checks the Windows calls in windows.h and legacy.h. Run after Static/test.sh or Static/build.sh.
NFSPC_HEADLESS=1 DA3_SELFTEST=calls work/static/engine >work/static/calls.log 2>&1 || true
grep '^\[selftest\]' work/static/calls.log || { tail -5 work/static/calls.log; exit 1; }
grep -q '^\[selftest\] PASS' work/static/calls.log
