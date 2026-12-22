#!/bin/sh
# Copies the built site (web/site, after sh web/build.sh) into build/pages, the checkout of
# synchrite/xmas2026-web whose main branch GitHub Pages serves, and pushes it.
set -e
cd "$(dirname "$0")/../.."
P=build/pages
[ -d $P/.git ] || git clone -q https://github.com/synchrite/xmas2026-web.git $P
find $P -mindepth 1 -maxdepth 1 ! -name .git ! -name .gitattributes -exec rm -rf {} +
cp -r web/site/. $P/
# the page's own files by this build's name, so a cached copy of an older one is never mixed in
sed -i -E "s/(style\.css|main\.js|template\.js)\?v=[^\"]*/\1?v=$(cat web/site/data/BUILD.TXT)/g" $P/index.html
cd $P
git add -A
git commit -q -m "XMAS 2026, HTML5 port: built from branch html5-port of synchrite/xmas2026 ($(cat data/BUILD.TXT))

Co-Authored-By: Claude Opus 5.5 <noreply@anthropic.com>"
git push -q origin main
git log --oneline -1
