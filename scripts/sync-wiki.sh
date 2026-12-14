#!/usr/bin/env bash
set -euo pipefail

ROOT_DIR="$(cd "$(dirname "${BASH_SOURCE[0]}")/.." && pwd)"
WIKI_SRC="${ROOT_DIR}/wiki"
WIKI_REMOTE="${1:-https://github.com/jimedranddotorg/minder.wiki.git}"

if [ ! -d "${WIKI_SRC}" ]; then
	echo "error: wiki source directory not found: ${WIKI_SRC}" >&2
	exit 1
fi

if ! git ls-remote "${WIKI_REMOTE}" >/dev/null 2>&1; then
	echo "notice: ${WIKI_REMOTE} is not initialized on GitHub yet." >&2
	echo "  1. Open https://github.com/jimedranddotorg/minder/wiki/_new" >&2
	echo "  2. Click 'Save Page' once to provision the wiki repository." >&2
	echo "  3. Re-run ./scripts/sync-wiki.sh (or 'gh workflow run wiki-sync.yml')." >&2
	exit 1
fi

WORK_DIR="$(mktemp -d)"
trap 'rm -rf "${WORK_DIR}"' EXIT

git clone "${WIKI_REMOTE}" "${WORK_DIR}/wiki-repo"
find "${WORK_DIR}/wiki-repo" -maxdepth 1 -type f -name '*.md' -delete
cp -a "${WIKI_SRC}/"*.md "${WORK_DIR}/wiki-repo/"

cd "${WORK_DIR}/wiki-repo"
git add -A
if git diff --cached --quiet; then
	echo "GitHub Wiki is already up to date."
	exit 0
fi

SHA7="$(git -C "${ROOT_DIR}" rev-parse --short=7 HEAD 2>/dev/null || echo manual)"
git commit -m "docs(wiki): sync from ${SHA7}"
git push origin HEAD
echo "Synced $(find "${WIKI_SRC}" -maxdepth 1 -type f -name '*.md' | wc -l) pages to ${WIKI_REMOTE}"
