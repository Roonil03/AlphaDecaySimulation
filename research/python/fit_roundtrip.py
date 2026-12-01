"""Exercise the actual fitter/core/viewer importer boundary with version defaults."""
import json
import subprocess
import sys
from pathlib import Path
from tempfile import TemporaryDirectory

core, importer = map(str, map(Path, sys.argv[1:3]))
source = Path(__file__).parent
with TemporaryDirectory() as temp:
    dataset = Path(temp) / "dataset.json"
    report = Path(temp) / "fit.json"
    data = json.loads((source / "data/example-v1.json").read_text(encoding="utf-8"))
    # Cover both explicitly versioned and omitted-version case requests.
    data["cases"][0]["request"]["schema_version"] = 1
    dataset.write_text(json.dumps(data), encoding="utf-8")
    subprocess.run([sys.executable, str(source / "fit.py"), str(dataset),
                    "--core", core, "--output", str(report)], check=True, timeout=60)
    saved = json.loads(report.read_text(encoding="utf-8"))
    assert all(type(row["request"]["schema_version"]) is int and
               row["request"]["schema_version"] == 1 for row in saved["cases"])
    subprocess.run([importer, str(report)], check=True, timeout=30)
    # Rejection must precede prediction: deliberately point at a missing core.
    data["cases"][-1]["request"]["schema_version"] = 2
    dataset.write_text(json.dumps(data), encoding="utf-8")
    before = report.read_bytes()
    run = subprocess.run([sys.executable, str(source / "fit.py"), str(dataset),
                          "--core", str(Path(temp) / "missing-core"), "--output", str(report)],
                         text=True, capture_output=True, timeout=30)
    assert run.returncode != 0 and "request schema_version" in run.stderr, run.stderr
    assert report.read_bytes() == before
print("fitter/core/viewer import round trip passed")
