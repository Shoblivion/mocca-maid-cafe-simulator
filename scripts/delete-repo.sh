#!/usr/bin/env bash
# Delete a GitHub repo owned by OWNER (default Shoblivion).
# Needs a token with "delete_repo" scope.
# Usage: GITHUB_TOKEN=ghp_xxx ./scripts/delete-repo.sh <repo>
#        GITHUB_TOKEN=ghp_xxx ./scripts/delete-repo.sh Shoblivion/bukutamu24
set -euo pipefail
: "${GITHUB_TOKEN:?export GITHUB_TOKEN=ghp_... first (needs scope: delete_repo)}"
OWNER="${OWNER:-Shoblivion}"
API="${API:-https://api.github.com}"
TARGET="${1:?usage: delete-repo.sh <repo>}"
case "$TARGET" in */*) ;; *) TARGET="${OWNER}/${TARGET}" ;; esac
echo "deleting ${TARGET}"
curl -sS -X DELETE \
  -H "Authorization: Bearer ${GITHUB_TOKEN}" \
  -H "Accept: application/vnd.github+json" \
  "${API}/repos/${TARGET}" \
  -o /tmp/mocca_delete.json -w '  HTTP %{http_code}\n'
case "$(cat /tmp/mocca_delete.json 2>/dev/null)" in *'\"message\"'*) head -c 300 /tmp/mocca_delete.json; echo ;; esac
