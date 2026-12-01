"""Download reviewed build bootstraps, verifying bytes before installation."""
import argparse
import hashlib
import hmac
from pathlib import Path
import tempfile
from urllib.request import urlopen


# Sources and update procedure: docs/build-inputs.md. Never discover a digest at runtime.
TOOLS = {
    'hex': (
        'https://builds.hex.pm/installs/1.18.0/hex-2.2.1.ez',
        'sha512',
        '0e8a62c7234acf7a32a1d121b6ae1336e749356bbba2fee85e7bb5b4a2d1781a395c'
        'f8933148df4b2d37f2bb539d69b8a5476a983911fa28680657158a03e778',
    ),
    'elan': (
        'https://github.com/leanprover/elan/releases/download/v4.2.4/'
        'elan-x86_64-unknown-linux-gnu.tar.gz',
        'sha256',
        '42b94d4244e8353142c456ec0e4ca6528fd898a6c604d4059f494e706e431f63',
    ),
}


def download(tool, output):
    url, algorithm, expected = TOOLS[tool]
    output = Path(output)
    output.parent.mkdir(parents=True, exist_ok=True)
    temporary = None
    try:
        with tempfile.NamedTemporaryFile(dir=output.parent, delete=False) as target:
            temporary = Path(target.name)
            digest = hashlib.new(algorithm)
            with urlopen(url, timeout=120) as source:
                for chunk in iter(lambda: source.read(1024 * 1024), b''):
                    digest.update(chunk)
                    target.write(chunk)
        if not hmac.compare_digest(digest.hexdigest(), expected):
            raise ValueError(f'{tool}: {algorithm} digest mismatch; refusing installation')
        temporary.replace(output)
    finally:
        if temporary is not None:
            temporary.unlink(missing_ok=True)


if __name__ == '__main__':
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('tool', choices=TOOLS)
    parser.add_argument('output', type=Path)
    args = parser.parse_args()
    download(args.tool, args.output)
