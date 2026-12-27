#!/usr/bin/env bash
# Scaffold a fresh, standalone MOCCA repo for a new game.
#
# Usage:
#   ./scripts/new-game.sh <slug> "<Game Title>" <steam_url> [version]
# Example:
#   ./scripts/new-game.sh stardew-valley "Stardew Valley" https://store.steampowered.com/app/413150/ v1.6.15
#
# Creates ../mocca-<slug>/ with template/ (UI kit + brand), vendor/minhook,
# scripts/, trainers/<slug>/ and a short README, then git init + commit.
# Publish with: GITHUB_TOKEN=ghp_xxx ./scripts/publish.sh mocca-<slug>
set -euo pipefail
HERE="$(cd "$(dirname "$0")/.." && pwd)"
PARENT="${MOCCA_DEV_DIR:-$(dirname "$HERE")}"
SLUG="${1:?usage: new-game.sh <slug> \"<Game Title>\" <steam_url> [version]}"
TITLE="${2:?usage: new-game.sh <slug> \"<Game Title>\" <steam_url> [version]}"
URL="${3:?usage: new-game.sh <slug> \"<Game Title>\" <steam_url> [version]}"
VERSION="${4:-v1.0.0}"
DEST="${PARENT}/mocca-${SLUG}"
[ -e "$DEST" ] && { echo "ERROR: $DEST already exists"; exit 1; }

mkdir -p "$DEST/template/src" "$DEST/docs" "$DEST/scripts" "${DEST}/trainers/${SLUG}/src" "${DEST}/trainers/${SLUG}/bin"
cp "$HERE/template/src/mocca_ui.hpp" "$DEST/template/src/"
cp "$HERE/template/src/main.cpp"      "$DEST/template/src/"
cp "$HERE/template/src/brand_img.h"   "$DEST/template/src/"
cp "$HERE/template/src/brand.jpg"     "$DEST/template/src/" 2>/dev/null || true
cp "$HERE/template/build.sh"          "$DEST/template/"
cp "$HERE/template/README_TEMPLATE.md" "$DEST/template/"
cp -r "$HERE/vendor" "$DEST/vendor"
cp "$HERE/.gitignore" "$DEST/.gitignore"
cp "$HERE/scripts/publish.sh" "$HERE/scripts/delete-repo.sh" "$HERE/scripts/new-game.sh" "$DEST/scripts/"
chmod +x "$DEST"/template/build.sh "$DEST"/scripts/*.sh

sed -e "s|{GAME}|${TITLE}|g" -e "s|{GAME_VERSION}|${VERSION}|g" -e "s|{TRAINER_VERSION}|1.0.0|g" \
    -e "s|{STEAM_URL}|${URL}|g" -e "s|{RELEASE_URL}|https://github.com/${GIT_USER:-Shoblivion}/mocca-${SLUG}/releases/latest/download|g" -e "s|{PLATFORM}|Steam|g" -e "s|{CHEAT}|TODO|g" \
    "$HERE/template/README_TEMPLATE.md" > "${DEST}/trainers/${SLUG}/README.md"

cat > "$DEST/README.md" <<EOF
# MOCCA — ${TITLE} Trainer

Cheat trainer for **${TITLE}**.

**Steam:** [${TITLE}](${URL})

## Download

- [\`Mocca.exe\`](https://github.com/${GIT_USER:-Shoblivion}/mocca-${SLUG}/releases/latest/download/Mocca.exe) — run this
- [\`Mocca.dll\`](https://github.com/${GIT_USER:-Shoblivion}/mocca-${SLUG}/releases/latest/download/Mocca.dll) — keep in the same folder

Start the game, then run \`Mocca.exe\`. It attaches automatically.
EOF

cp "$HERE/trainers/maid-cafe-simulator/build.sh" "${DEST}/trainers/${SLUG}/build.sh" 2>/dev/null || true
chmod +x "$DEST/trainers/${SLUG}/build.sh" 2>/dev/null || true

cd "$DEST"
git init -q -b main
git config user.name "${GIT_NAME:-Shoblivion}"
git config user.email "${GIT_EMAIL:-shoblivion@users.noreply.github.com}"
git add -A
git commit -q -m "Scaffold: MOCCA repo for ${TITLE}"
echo "created: $DEST"
echo "next:    cd $DEST && GITHUB_TOKEN=ghp_xxx ./scripts/publish.sh mocca-${SLUG}"
