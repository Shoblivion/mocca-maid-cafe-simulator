#!/usr/bin/env bash
# MOCCA -> GitHub publisher (one repo per game/folder).
# Creates the repo under OWNER if it doesn't exist yet, then pushes the current
# folder's (git repo's) main branch to it.
#
# Usage:
#   GITHUB_TOKEN=ghp_xxx ./scripts/publish.sh                 # repo name = folder name
#   GITHUB_TOKEN=ghp_xxx ./scripts/publish.sh mocca-xyz       # explicit repo name
#   GITHUB_TOKEN=ghp_xxx DESC="..." PRIVATE=1 ./scripts/publish.sh
#
# Token scope: "repo" (classic PAT). No delete_repo needed here.
set -euo pipefail
: "${GITHUB_TOKEN:?export GITHUB_TOKEN=ghp_... first (classic PAT, scope: repo)}"
OWNER="${OWNER:-Shoblivion}"
API="${API:-https://api.github.com}"
ROOT="$(cd "$(dirname "$0")/.." && pwd)"
cd "$ROOT"
REPO="${1:-$(basename "$ROOT")}"
DESC="${DESC:-MOCCA rose-gold external trainer panel}"
PRIVATE="${PRIVATE:-false}"
BRANCH="${BRANCH:-main}"

json_escape() { printf '%s' "$1" | sed -e 's/\\/\\\\/g' -e 's/"/\\"/g'; }

echo "[1/3] repo ${OWNER}/${REPO}"
code=$(curl -sS -o /tmp/mocca_create.json -w '%{http_code}' -X POST \
  -H "Authorization: Bearer ${GITHUB_TOKEN}" \
  -H "Accept: application/vnd.github+json" \
  "${API}/user/repos" \
  -d "{\"name\":\"${REPO}\",\"description\":\"$(json_escape "${DESC}")\",\"private\":${PRIVATE},\"has_issues\":false,\"has_wiki\":false}")
case "$code" in
  201) echo "  created" ;;
  422) echo "  already exists (continuing)" ;;
  401) echo "  ERROR 401: token invalid/expired"; exit 1 ;;
  403) echo "  ERROR 403: token lacks scope (needs: repo)"; exit 1 ;;
  *)   echo "  create HTTP $code: $(cat /tmp/mocca_create.json 2>/dev/null | head -c 300)"; exit 1 ;;
esac

echo "[2/3] push ${BRANCH}"
git rev-parse --verify --quiet "refs/heads/${BRANCH}" >/dev/null || { echo "  ERROR: local branch '${BRANCH}' not found"; exit 1; }
git remote remove origin 2>/dev/null || true
git remote add origin "https://x-access-token:${GITHUB_TOKEN}@github.com/${OWNER}/${REPO}.git"
git push -u origin "${BRANCH}"
git remote set-url origin "https://github.com/${OWNER}/${REPO}.git"

echo "[3/3] done: https://github.com/${OWNER}/${REPO}"
