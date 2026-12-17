#!/usr/bin/env python3
"""Exercise the production C interpreter, not a Python reimplementation."""
import os
from pathlib import Path
import subprocess
import tempfile
import unittest

ROOT = Path(__file__).resolve().parents[2]
SOURCE = ROOT / 'applications/main/bad_usb/helpers'

class Ducky3Tests(unittest.TestCase):
    @classmethod
    def setUpClass(cls):
        cls.temp = tempfile.TemporaryDirectory()
        cls.runner = Path(cls.temp.name) / 'ducky3-runner'
        flags = ['-fsanitize=address,undefined', '-fno-omit-frame-pointer', '-no-pie'] if os.environ.get('SANITIZE') else []
        subprocess.run(['gcc', '-std=c11', '-O1', '-g', '-Wall', '-Wextra', '-Werror', '-Wconversion', *flags,
                        '-I', str(SOURCE), str(SOURCE / 'ducky3.c'), str(ROOT / 'tests/keyboard/ducky3_runner.c'),
                        '-o', str(cls.runner)], check=True)
    @classmethod
    def tearDownClass(cls):
        cls.temp.cleanup()
    def run_script(self, script, reset=False):
        return subprocess.run([str(self.runner), *(['reset'] if reset else [])], input=script,
                              text=True, capture_output=True, timeout=5)
    def output(self, script, expected, reset=False):
        result = self.run_script(script, reset)
        self.assertEqual(result.returncode, 0, result.stderr)
        self.assertEqual(result.stdout, expected)
    def error(self, script, message):
        result = self.run_script(script)
        self.assertEqual(result.returncode, 2, result.stderr)
        self.assertIn(message, result.stderr)
    def test_loop_and_interpolation(self):
        self.output('VAR $n = 3\nWHILE ($n > 0)\nSTRINGLN row $n\n$n = ($n - 1)\nEND_WHILE\n', 'STRINGLN row 3\nSTRINGLN row 2\nSTRINGLN row 1\n')
    def test_nested_conditions(self):
        self.output('VAR $x = 2\nIF ($x == 1) THEN\nSTRING wrong\nELSE IF ($x == 2) THEN\nIF TRUE THEN\nSTRING yes\nELSE\nSTRING wrong\nEND_IF\nELSE\nSTRING wrong\nEND_IF\n', 'STRING yes\n')
    def test_false_else(self):
        self.output('IF FALSE THEN\nSTRING wrong\nELSE\nSTRING yes\nEND_IF\n', 'STRING yes\n')
    def test_no_else(self):
        self.output('IF FALSE THEN\nSTRING wrong\nEND_IF\nSTRING yes\n', 'STRING yes\n')
    def test_many_else_ifs(self):
        self.output('IF FALSE THEN\nSTRING a\nELSE IF FALSE THEN\nSTRING b\nELSE IF TRUE THEN\nSTRING c\nELSE\nSTRING d\nEND_IF', 'STRING c\n')
    def test_nested_loops(self):
        self.output('VAR $i = 2\nVAR $j = 0\nWHILE ($i > 0)\n$j = 2\nWHILE ($j > 0)\nSTRING $i$j\n$j = ($j - 1)\nEND_WHILE\n$i = ($i - 1)\nEND_WHILE', 'STRING 22\nSTRING 21\nSTRING 12\nSTRING 11\n')
    def test_function_call_before_definition(self):
        self.output('HELLO()\nFUNCTION HELLO()\nSTRING hi\nEND_FUNCTION\nSTRING end', 'STRING hi\nSTRING end\n')
    def test_return_in_expression_with_output(self):
        self.output('FUNCTION COUNT()\nSTRING inside\nDELAY 20\nRETURN 7\nEND_FUNCTION\nVAR $x = (COUNT() + 3)\nSTRING $x', 'STRING inside\nDELAY 20\nSTRING 10\n')
    def test_nested_function_expressions(self):
        self.output('FUNCTION TWO()\nRETURN 2\nEND_FUNCTION\nFUNCTION FOUR()\nRETURN (TWO() * 2)\nEND_FUNCTION\nVAR $x = (FOUR() + TWO())\nSTRING $x', 'STRING 6\n')
    def test_function_return_in_if(self):
        self.output('FUNCTION YES()\nRETURN TRUE\nEND_FUNCTION\nIF (YES() == TRUE) THEN\nSTRING yes\nEND_IF', 'STRING yes\n')
    def test_early_return(self):
        self.output('FUNCTION F()\nIF TRUE THEN\nRETURN 5\nEND_IF\nSTRING wrong\nEND_FUNCTION\nVAR $x = F()\nSTRING $x', 'STRING 5\n')
    def test_implicit_return(self):
        self.output('FUNCTION F()\nSTRING hi\nEND_FUNCTION\nVAR $x = F()\nSTRING $x', 'STRING hi\nSTRING 0\n')
    def test_short_circuit(self):
        self.output('IF (FALSE && (1 / 0)) THEN\nSTRING wrong\nEND_IF\nIF (TRUE || (1 / 0)) THEN\nSTRING yes\nEND_IF', 'STRING yes\n')
    def test_short_circuit_function(self):
        self.output('FUNCTION F()\nSTRING wrong\nRETURN 1\nEND_FUNCTION\nIF (FALSE && F()) THEN\nSTRING wrong\nEND_IF\nSTRING yes', 'STRING yes\n')
    def test_operators(self):
        self.output('VAR $n = ((2 ^ 3) + (10 % 3))\nSTRING $n\n$n = ((0xFF & 15) | (1 << 8))\nSTRING $n\n$n = (8 >> 2)\nSTRING $n', 'STRING 9\nSTRING 271\nSTRING 2\n')
    def test_uint16_wrapping(self):
        self.output('VAR $x = (65535 + 1)\nSTRING $x\n$x = (0 - 1)\nSTRING $x\n$x = (65535 * 65535)\nSTRING $x', 'STRING 0\nSTRING 65535\nSTRING 1\n')
    def test_bool_unary(self):
        self.output('VAR $x = !FALSE\nSTRING $x\n$x = ~0\nSTRING $x\n$x = -1\nSTRING $x', 'STRING 1\nSTRING 65535\nSTRING 65535\n')
    def test_large_shift(self):
        self.output('VAR $x = (1 << 32)\nSTRING $x', 'STRING 0\n')
    def test_constants_forward_and_nested(self):
        self.output('STRING #TEXT\nDEFINE #TEXT Hello #WHO\nDEFINE #WHO World\nDEFINE #WAIT 30\nDELAY #WAIT', 'STRING Hello World\nDELAY 30\n')
    def test_block_comments(self):
        self.output('REM DUCKY3\nREM_BLOCK notes\nIF nonsense\nDEFINE #BAD x\nEND_REM\nSTRING good', 'STRING good\n')
    def test_string_blocks(self):
        self.output('STRING\n  a\n  b\nEND_STRING\nSTRINGLN\n\ta\n\tb\nEND_STRINGLN', 'STRING a\nSTRING b\nSTRINGLN a\nSTRINGLN b\n')
    def test_stringln_preserves_whitespace(self):
        self.output("STRINGLN\n\t  a  \n\t\tb\nEND_STRINGLN", "STRINGLN   a  \nSTRINGLN \tb\n")
    def test_string_block_keywords_are_literal(self):
        self.output('STRINGLN\nIF TRUE THEN\nDEFINE #FOO x\nEND_STRINGLN', 'STRINGLN IF TRUE THEN\nSTRINGLN DEFINE #FOO x\n')
    def test_literal_dollar_escape(self):
        self.output(r'STRING cost \$5 and \$HOME' + '\n', 'STRING cost $5 and $HOME\n')
    def test_random(self):
        self.output('$_RANDOM_MIN = 42\n$_RANDOM_MAX = 42\nVAR $x = $_RANDOM_INT\nSTRING $x\nRANDOM_NUMBER', 'STRING 42\nSTRING 7\n')
    def test_builtin(self):
        self.output('IF $_CAPSLOCK_ON THEN\nSTRING yes\nEND_IF', 'STRING yes\n')
    def test_delays_expressions(self):
        self.output('VAR $x = 20\nDELAY ($x * 2)\nDELAY 0', 'DELAY 40\n')
    def test_extension_wrapper(self):
        self.output('EXTENSION GREETING\nVERSION 1.0\nFUNCTION HELLO()\nSTRING hi\nEND_FUNCTION\nEND_EXTENSION\nHELLO()', 'STRING hi\n')
    def test_unterminated_extension(self): self.error('EXTENSION TEST\nSTRING hi', 'Unterminated block')
    def test_version_outside_extension(self): self.error('VERSION 1.0', 'outside an EXTENSION')
    def test_legacy_commands_pass_through(self):
        self.output('DEFAULT_DELAY 10\nGUI r\nSTRING hi\nREPEAT 2\nHOLD SHIFT\nRELEASE SHIFT\nMOUSEMOVE 2 -2', 'DEFAULT_DELAY 10\nGUI r\nSTRING hi\nREPEAT 2\nHOLD SHIFT\nRELEASE SHIFT\nMOUSEMOVE 2 -2\n')
    def test_reset_reinitialises_variables_and_calls(self):
        self.output('VAR $n = 2\nWHILE $n\nSTRING $n\n$n = ($n - 1)\nEND_WHILE', 'STRING 2\nSTRING 1\nSTRING 2\nSTRING 1\n', reset=True)
    def test_stop(self):
        self.output('STRING hi\nSTOP_PAYLOAD\nSTRING wrong', 'STRING hi\n')
    def test_reset_key_buffer_command(self):
        self.output('RESET', 'RELEASE_ALL\n')
    def test_unclosed_if(self): self.error('IF TRUE THEN\nSTRING a', 'Unterminated block')
    def test_wrong_end(self): self.error('WHILE TRUE\nEND_IF', 'Mismatched block')
    def test_duplicate_else(self): self.error('IF TRUE THEN\nELSE\nELSE\nEND_IF', 'ELSE without')
    def test_undefined_variable(self): self.error('STRING $missing', 'Undefined variable')
    def test_zero_division(self): self.error('VAR $x = (1 / 0)', 'Division by zero')
    def test_bad_expression(self): self.error('VAR $x = (1 +)', 'Expected integer')
    def test_recursion_limit(self): self.error('FUNCTION F()\nF()\nEND_FUNCTION\nF()', 'Function call depth')
    def test_unknown_function(self): self.error('UNKNOWN()', 'Unknown function')
    def test_unsupported_hardware(self): self.error('STRING before\nATTACKMODE HID STORAGE', 'Unsupported device command')
    def test_unsupported_internal_variable(self): self.error('VAR $x = $_EXFIL_MODE_ENABLED', 'Unsupported internal variable')
    def test_readonly_variable(self): self.error('$_CAPSLOCK_ON = 1', 'Read-only')
    def test_duplicate_constant(self): self.error('DEFINE #X a\nDEFINE #X b', 'Duplicate constant')
    def test_constant_cycle(self): self.error('DEFINE #X #X\nSTRING #X', 'Recursive constant')
    def test_nested_functions(self): self.error('FUNCTION A()\nFUNCTION B()\nEND_FUNCTION\nEND_FUNCTION', 'Nested function')
    def test_physical_error_line(self): self.error('\nREM hello\n\nVAR $x = (1 / 0)', 'Line 4:')
    def test_blank_and_crlf(self): self.output('\r\nREM hi\r\nSTRING yes\r\n', 'STRING yes\n')
    def test_overlong_line(self): self.error('STRING ' + 'x' * 1100, 'exceeds 1023 bytes')
    def test_expression_depth(self): self.error('VAR $x = ' + '(' * 20 + '1' + ')' * 20, 'nesting exceeds')
    def test_bounded_infinite_loop(self): self.assertEqual(self.run_script('WHILE TRUE\nEND_WHILE').returncode, 3)
    def test_variable_limit(self): self.error('\n'.join(f'VAR $x{i} = 1' for i in range(49)), 'Too many variables')
    def test_constant_limit(self): self.error('\n'.join(f'DEFINE #x{i} 1' for i in range(17)), 'Too many constants')
    def test_function_limit(self): self.error('\n'.join(f'FUNCTION F{i}()\nEND_FUNCTION' for i in range(17)), 'Too many functions')
    def test_duplicate_function(self): self.error('FUNCTION F()\nEND_FUNCTION\nFUNCTION F()\nEND_FUNCTION', 'Duplicate function')
    def test_block_depth_limit(self): self.error('IF TRUE THEN\n' * 33 + 'END_IF\n' * 33, 'nesting exceeds 32')
    def test_token_limit(self): self.error('VAR $x = ' + ' + '.join(['1'] * 34), 'exceeds 64 tokens')
    def test_constant_size_limit(self): self.error('DEFINE #X ' + 'x' * 128, 'exceeds 127 bytes')
    def test_name_size_limit(self): self.error('VAR $' + 'a' * 32 + ' = 1', 'Expected VAR')
    def test_expansion_size_limit(self): self.error('DEFINE #X ' + 'x' * 127 + '\nSTRING ' + '#X' * 17, 'exceeds 2047 bytes')
    def test_bad_random_range(self): self.error('$_RANDOM_MIN = 2\n$_RANDOM_MAX = 1\nVAR $x = $_RANDOM_INT', 'minimum exceeds')
    def test_current_vid(self): self.output('VAR $id = $_CURRENT_VID\nSTRING $id', 'STRING 27908\n')
    def test_bundled_variables_example(self):
        script = ROOT / 'applications/main/bad_usb/resources/badusb/Pro_Ducky3/variables-loops.txt'
        self.output(script.read_text(), 'DELAY 1000\nSTRINGLN Flipper Renewed: line 3\nSTRINGLN Flipper Renewed: line 2\nSTRINGLN Flipper Renewed: line 1\n')
    def test_bundled_functions_example(self):
        script = ROOT / 'applications/main/bad_usb/resources/badusb/Pro_Ducky3/functions.txt'
        self.output(script.read_text(), 'DELAY 1000\nSTRINGLN Function result: 6\n')
    def test_bundled_text_example(self):
        script = ROOT / 'applications/main/bad_usb/resources/badusb/Pro_Ducky3/text-blocks.txt'
        self.output(script.read_text(), 'DELAY 1000\nSTRINGLN Flipper Renewed text block\nSTRINGLN The second line preserves its indentation.\nSTRING Literal dollar sign: $HOME\nENTER\n')
    def test_return_outside_function(self): self.error('RETURN 1', 'outside a function')

if __name__ == '__main__': unittest.main(verbosity=2)
