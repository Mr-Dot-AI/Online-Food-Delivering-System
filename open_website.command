#!/usr/bin/env bash
cd "$(dirname "$0")" || exit 1
echo "Starting Night Spices Website..."
echo "Keep this window open while using the website."
if command -v python3 >/dev/null 2>&1; then
  python3 server.py
  status=$?
elif command -v python >/dev/null 2>&1; then
  python server.py
  status=$?
else
  echo "Error: Python 3 was not found. Please install Python 3."
  status=1
fi
if [ "$status" -ne 0 ]; then
  read -r -p "Press Enter to close..."
fi
exit "$status"
