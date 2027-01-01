#!/usr/bin/env bash
set -euo pipefail
cd "$(dirname "$0")"
python3 -m venv .venv
.venv/bin/pip install -r requirements.txt
echo 'Installation complete. Start the hub, for example: read -rs PANDA_PASSWORD; export PANDA_PASSWORD; .venv/bin/python -m app.hub'
