#!/bin/sh
set -eu
repo_dir=$(CDPATH= cd -- "$(dirname -- "$0")/.." && pwd)
export PLATFORMIO_BOARDS_DIR="$repo_dir/boards"
cd "$repo_dir"
exec uv run --no-project --python 3.13 --with-requirements "$repo_dir/requirements.lock" python -m esphome "$@"
