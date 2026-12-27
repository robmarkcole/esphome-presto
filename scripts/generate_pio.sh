#!/bin/sh
set -eu
repo_dir=$(CDPATH= cd -- "$(dirname -- "$0")/.." && pwd)
core_dir=${PLATFORMIO_CORE_DIR:-"$HOME/.platformio"}
pioasm=${PIOASM:-"$core_dir/packages/tool-pioasm-rp2040-earlephilhower/pioasm"}
for program in st7701_parallel st7701_timing st7701_indexed; do
  "$pioasm" -o c-sdk "$repo_dir/components/presto_display/$program.pio" "$repo_dir/components/presto_display/$program.pio.h"
  python3 - "$repo_dir/components/presto_display/$program.pio.h" <<'PYEOF'
from pathlib import Path
import sys
path = Path(sys.argv[1])
path.write_text(path.read_text().rstrip() + '\n')
PYEOF
done
