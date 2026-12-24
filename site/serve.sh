#!/usr/bin/env bash
# Serves the conversion site on this PC and opens it in the browser.
#   site/serve.sh             serves build/site/ (builds it if it does not exist)
#   site/serve.sh --rebuild   rebuilds the site first (after a code change)
#   PORT=9000 site/serve.sh   uses another port than 8000
# Ctrl+C to stop.
set -euo pipefail
cd "$(dirname "$(readlink -f "$0")")/.."

SITE=build/site
PORT=${PORT:-8000}
URL=http://localhost:$PORT

case "${1:-}" in
  "") ;;
  --rebuild) make site ;;
  *) echo "Usage: $0 [--rebuild]" >&2; exit 2 ;;
esac
[ -f "$SITE/index.html" ] || make site

if (exec 3<>"/dev/tcp/127.0.0.1/$PORT") 2>/dev/null; then
  echo "Port $PORT is already in use (site already running?). Otherwise: PORT=9000 $0" >&2
  exit 1
fi

python3 -m http.server -d "$SITE" -b 127.0.0.1 "$PORT" &
server=$!
trap 'kill "$server" 2>/dev/null || true' EXIT
trap 'exit 0' INT TERM

# Waits for the server to answer before opening the page.
until (exec 3<>"/dev/tcp/127.0.0.1/$PORT") 2>/dev/null; do
  kill -0 "$server" 2>/dev/null || { echo "The server did not start." >&2; exit 1; }
  sleep 0.1
done

echo "Site open on $URL (Ctrl+C to stop)"
xdg-open "$URL" >/dev/null 2>&1 || echo "Open $URL in your browser."
wait "$server"
