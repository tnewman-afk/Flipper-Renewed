#!/usr/bin/env bash
# Creates a new private copy, not a public-network GitHub fork.
set -euo pipefail
cd "$(dirname "$0")/.."
command -v gh >/dev/null || { echo 'Install GitHub CLI and sign in with gh auth login.' >&2; exit 1; }
gh auth status >/dev/null
if git remote get-url origin >/dev/null 2>&1; then
    echo 'An origin remote already exists; refusing to create or overwrite another repository.' >&2
    exit 1
fi
gh repo create momentum-pro --private --source . --remote origin --push \
    --description 'Private Momentum dev fork: BadKB DuckyScript 3 core and independent Bluetooth profiles'
gh repo view --json nameWithOwner,isPrivate,url
