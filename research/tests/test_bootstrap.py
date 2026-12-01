"""Bootstraps must fail closed before untrusted bytes reach installers."""
import hashlib
import importlib.util
import io
from pathlib import Path
import tempfile
import unittest
from unittest.mock import patch


spec = importlib.util.spec_from_file_location('bootstrap', Path(__file__).parents[1] / 'bootstrap.py')
bootstrap = importlib.util.module_from_spec(spec)
spec.loader.exec_module(bootstrap)


class BootstrapTests(unittest.TestCase):
    def test_verified_bytes_are_published(self):
        payload = b'reviewed installer'
        for algorithm in ('sha256', 'sha512'):
            with self.subTest(algorithm=algorithm), tempfile.TemporaryDirectory() as tmp:
                output = Path(tmp) / 'installer'
                pin = ('https://example.invalid/installer', algorithm,
                       hashlib.new(algorithm, payload).hexdigest())
                with patch.dict(bootstrap.TOOLS, {'test': pin}), \
                     patch.object(bootstrap, 'urlopen', return_value=io.BytesIO(payload)):
                    bootstrap.download('test', output)
                self.assertEqual(output.read_bytes(), payload)
                self.assertEqual(list(Path(tmp).iterdir()), [output])

    def test_each_real_pin_rejects_tampered_bytes(self):
        for tool in bootstrap.TOOLS:
            with self.subTest(tool=tool), tempfile.TemporaryDirectory() as tmp:
                output = Path(tmp) / 'installer'
                with patch.object(bootstrap, 'urlopen', return_value=io.BytesIO(b'tampered')):
                    with self.assertRaisesRegex(ValueError, 'digest mismatch'):
                        bootstrap.download(tool, output)
                self.assertFalse(output.exists())
                self.assertEqual(list(Path(tmp).iterdir()), [])

    def test_download_error_leaves_no_installable_file(self):
        with tempfile.TemporaryDirectory() as tmp:
            with patch.object(bootstrap, 'urlopen', side_effect=OSError('network failure')):
                with self.assertRaises(OSError):
                    bootstrap.download('elan', Path(tmp) / 'installer')
            self.assertEqual(list(Path(tmp).iterdir()), [])


if __name__ == '__main__':
    unittest.main()
