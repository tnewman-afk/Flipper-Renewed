#!/usr/bin/env python3
"""Compile the production opt-in scanner and indexed line reader with an in-memory file HAL."""
import os
from pathlib import Path
import subprocess
import tempfile
import unittest

ROOT = Path(__file__).resolve().parents[2]
PREFIX = r'''
#include <stdbool.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <ctype.h>
#define MIN(a,b) ((a) < (b) ? (a) : (b))
typedef struct { const char* text; size_t size, position; } File;
typedef struct { File* ducky3_file; uint32_t* ducky3_offsets; uint16_t ducky3_line_count; } BadUsbScript;
static bool storage_file_seek(File* file, uint32_t offset, bool from_start) {
    (void)from_start; if(offset > file->size) return false; file->position = offset; return true;
}
static size_t storage_file_read(File* file, void* out, size_t size) {
    size_t available = file->size - file->position;
    size_t count = MIN(available, size);
    memcpy(out, file->text + file->position, count); file->position += count; return count;
}
static uint64_t storage_file_size(File* file) { return file->size; }
'''
SUFFIX = r'''
int main(int argc, char** argv) {
    char text[131072]; size_t len = fread(text, 1, sizeof(text), stdin);
    File file = {.text = text, .size = len};
    if(argc == 1) { printf("%d\n", mode_enabled(&file)); return file.position ? 9 : 0; }
    uint32_t offsets[2048]; uint16_t count = 0; bool begin = true;
    for(size_t i = 0; i < len; i++) {
        if(begin) { if(count == 2048) return 4; offsets[count++] = (uint32_t)i; begin = false; }
        if(text[i] == '\n') begin = true;
    }
    BadUsbScript script = {.ducky3_file = &file, .ducky3_offsets = offsets, .ducky3_line_count = count};
    char out[1024];
    if(!read_line(&script, (uint16_t)atoi(argv[1]), out, sizeof(out))) return 2;
    printf("%s", out); return 0;
}
'''

class AdapterBoundaryTests(unittest.TestCase):
    @classmethod
    def setUpClass(cls):
        cls.temp = tempfile.TemporaryDirectory()
        directory = Path(cls.temp.name)
        production = (ROOT / 'applications/main/bad_usb/helpers/ducky3_adapter.c').read_text()
        start = production.index('static bool mode_enabled(')
        end = production.index('static bool read_builtin(')
        source = directory / 'adapter-boundary.c'
        source.write_text(PREFIX + production[start:end] + SUFFIX)
        cls.runner = directory / 'adapter-boundary'
        flags = ['-fsanitize=address,undefined', '-fno-omit-frame-pointer', '-no-pie'] if os.environ.get('SANITIZE') else []
        subprocess.run(['gcc', '-std=c11', '-O1', '-g', '-Wall', '-Wextra', '-Werror', *flags,
                        str(source), '-o', str(cls.runner)], check=True)
    @classmethod
    def tearDownClass(cls): cls.temp.cleanup()
    def run_source(self, text, line=None):
        return subprocess.run([str(self.runner), *([] if line is None else [str(line)])],
                              input=text, text=True, capture_output=True, timeout=5)
    def test_all_bundled_legacy_scripts_bypass_new_vm(self):
        scripts = list((ROOT / 'applications/main/bad_usb/resources/badusb/Demos').glob('*.txt'))
        self.assertGreaterEqual(len(scripts), 10)
        for script in scripts:
            with self.subTest(script=script.name):
                result = self.run_source(script.read_text())
                self.assertEqual(result.returncode, 0, result.stderr)
                self.assertEqual(result.stdout, '0\n')
    def test_marker_without_final_newline(self): self.assertEqual(self.run_source('REM DUCKY3').stdout, '1\n')
    def test_marker_crlf(self): self.assertEqual(self.run_source('REM DUCKY3\r\n').stdout, '1\n')
    def test_marker_after_id(self): self.assertEqual(self.run_source('ID 1234:5678\nREM DUCKY3\n').stdout, '1\n')
    def test_marker_with_long_whitespace(self): self.assertEqual(self.run_source(' ' * 300 + 'REM DUCKY3' + '\t' * 300).stdout, '1\n')
    def test_marker_at_read_buffer_boundary(self):
        for pad in range(115, 140):
            self.assertEqual(self.run_source('REM ' + 'a' * pad + '\nREM DUCKY3\n').stdout, '1\n')
    def test_literal_and_partial_markers_do_not_enable(self):
        for source in ('STRING REM DUCKY3\n', 'REM DUCKY3 other text\n', 'REM DUCKY30\n', 'REM ducky3\n', 'STRING $HOME #VALUE\n'):
            self.assertEqual(self.run_source(source).stdout, '0\n')
    def test_indexed_reader_preserves_whitespace(self):
        self.assertEqual(self.run_source('one\n\t  two  \r\nthree', 1).stdout, '\t  two  ')
    def test_indexed_reader_last_line(self): self.assertEqual(self.run_source('one\ntwo', 1).stdout, 'two')
    def test_indexed_reader_blank(self): self.assertEqual(self.run_source('one\n\nthree', 1).stdout, '')
    def test_indexed_reader_maximum_lf(self):
        result = self.run_source('a' * 1023 + '\n', 0)
        self.assertEqual(result.returncode, 0, result.stderr)
        self.assertEqual(result.stdout, 'a' * 1023)
    def test_indexed_reader_maximum_crlf(self):
        result = self.run_source('a' * 1023 + '\r\n', 0)
        self.assertEqual(result.returncode, 0, result.stderr)
        self.assertEqual(result.stdout, 'a' * 1023)
    def test_indexed_reader_overlong(self): self.assertEqual(self.run_source('a' * 1024 + '\n', 0).returncode, 2)
    def test_indexed_reader_out_of_range(self): self.assertEqual(self.run_source('one', 2).returncode, 2)

if __name__ == '__main__': unittest.main(verbosity=2)
