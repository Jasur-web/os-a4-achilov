#!/usr/bin/env bash
set -e
SURNAME="${1:?Familiyangizni kiriting: ./publish.sh ismoilov}"
make clean && make
git init -b main 2>/dev/null || git init
git add .
git commit -m "4-topshiriq: Export Market Finder (fork, pipe, pthread)"
gh repo create "os-a4-${SURNAME}" --public --source=. --push
echo "Tayyor! Repo: $(gh repo view --json url -q .url)"
