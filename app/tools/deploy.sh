#!/bin/sh
# Compila l'app e la pubblica su GitHub Pages (branch gh-pages).
# Uso: npm run deploy     -> https://tommaso-caputi.github.io/friendship-matrix/
set -e
cd "$(dirname "$0")/.."
npm run build
touch dist/.nojekyll
REMOTE=$(git remote get-url origin)
cd dist
rm -rf .git
git init -q -b gh-pages
git add -A
git -c user.name="$(git -C .. config user.name)" -c user.email="$(git -C .. config user.email)" commit -q -m "Pubblica l'app ($(date '+%Y-%m-%d %H:%M'))"
git push -q -f "$REMOTE" gh-pages
rm -rf .git
echo "Pubblicata: tra ~1 minuto su https://tommaso-caputi.github.io/friendship-matrix/"
