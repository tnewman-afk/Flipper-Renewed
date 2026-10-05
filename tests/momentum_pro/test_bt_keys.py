#!/usr/bin/env python3
"""Compile the production bond-store code against deterministic host HAL/storage shims."""
from pathlib import Path
import os
import subprocess
import tempfile
ROOT = Path(__file__).resolve().parents[2]
TEST = Path(__file__).resolve().parent
with tempfile.TemporaryDirectory() as temp:
    binary = Path(temp) / 'bt-keys-test'
    flags = ['-fsanitize=address,undefined', '-fno-omit-frame-pointer', '-no-pie'] if os.environ.get('SANITIZE') else []
    subprocess.run(['gcc', '-std=c11', '-O1', '-g', '-Wall', '-Wextra', '-Werror', *flags,
                    '-I', str(TEST / 'stubs'), '-I', str(ROOT / 'applications/services/bt/bt_service'),
                    str(ROOT / 'applications/services/bt/bt_service/bt_keys_storage.c'), str(TEST / 'bt_keys_runner.c'),
                    '-o', str(binary)], check=True)
    subprocess.run([str(binary)], check=True)
