#!/usr/bin/env bash
# A bosqichi skrinshotlarini Linux konteynerida (Xvfb) olish. Faqat sinov uchun.
# Ishlatish: tools/make_screenshots.sh <build papka> [chiqish papka]
set -euo pipefail
BUILD="${1:?build papkasini bering}"
OUT="${2:-docs/screenshots}"
ROOT="$(cd "$(dirname "$0")/.." && pwd)"
PORT=8765
PROFILE="$(mktemp -d)"
mkdir -p "$OUT"
python3 -I "$ROOT/tests/gui/serve_pages.py" "$ROOT/tests/gui/pages" "$PORT" &
SERVER=$!
trap 'kill $SERVER 2>/dev/null; rm -rf "$PROFILE"' EXIT
sleep 0.5
# Sinov hostlarini mahalliy serverga yo'naltirish (proksi sifatida; 127.0.0.1 to'g'ridan-to'g'ri qoladi). Konteynerda Chromium sandbox ishlamaydi,
# shuning uchun FAQAT shu sinov skriptida o'chiriladi (dastur kodida o'chirilmaydi).
export QTWEBENGINE_DISABLE_SANDBOX=1
export QTWEBENGINE_CHROMIUM_FLAGS="--disable-gpu --proxy-server=http://127.0.0.1:$PORT"
export ROBIN_PROFILE_DIR="$PROFILE"
export ROBIN_SHOTS_DIR="$(cd "$OUT" && pwd)"
export LANG=C.UTF-8
xvfb-run -a -s "-screen 0 1600x1000x24 -dpi 96" "$BUILD/tests/gui/${3:-robin_shots}"
