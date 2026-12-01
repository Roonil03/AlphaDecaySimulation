import json
import subprocess
import sys

exe = sys.argv[1]
base = dict(schema_version=1, parent_z=84, parent_a=212, q_mev=26.3,
            l=0, radius_fm=9, preformation=.1, assault_hz=1e21,
            potential_model="square_well")

def raw(text):
    return subprocess.run([exe, "--run"], input=text, text=True,
                          capture_output=True, timeout=40)

def run(request):
    return raw(json.dumps(request))

def rejected(result, category):
    assert result.returncode != 0 and not result.stdout, result
    assert json.loads(result.stderr)["error"] == "request budget exceeded: " + category, result.stderr

# The byte cap applies while reading, including otherwise harmless whitespace.
body = json.dumps(base)
at = raw(body + " " * (1024 * 1024 - len(body)))
assert at.returncode == 0, at.stderr
rejected(raw(body + " " * (1024 * 1024 + 1 - len(body))), "input bytes")
closed = dict(l=0, excitation_mev=100)
at = run(dict(base, channels=[closed] * 128))
assert at.returncode == 0 and len(json.loads(at.stdout)["channels"]) == 128, at.stderr
rejected(run(dict(base, channels=[closed] * 129)), "channel count")

# All draws here are cheap above-barrier results. Two channels share 10,000
# draws; 5,001 draws each fits alone but exceeds the total allowance.
ground = dict(name="ground", l=0)
at = run(dict(base, channels=[ground] * 2, uncertainty=dict(sample_count=5000)))
assert at.returncode == 0, at.stderr
assert all(row["numerical_analysis"]["uncertainty"]["sample_count"] == 5000
           for row in json.loads(at.stdout)["channels"])
alone = run(dict(base, channels=[ground], uncertainty=dict(sample_count=5001)))
assert alone.returncode == 0, alone.stderr
rejected(run(dict(base, channels=[ground] * 2, uncertainty=dict(sample_count=5001))), "samples")
rejected(run(dict(base, uncertainty=dict(sample_count=10001))), "samples")

# Retained rows share a byte allowance independently of the bounded input.
large = dict(name="n" * 7900, l=0, excitation_mev=100)
alone = run(dict(base, channels=[large]))
assert alone.returncode == 0, alone.stderr
combined = dict(base, channels=[large] * 128)
assert len(json.dumps(combined)) < 1024 * 1024
rejected(run(combined), "retained results")

# Above-barrier nominal channels still retain valid sampled finite-rate draws.
request = dict(base, uncertainty=dict(seed=1, sample_count=64,
                                     standard_deviations=[.5, 0, 0, 0]))
spherical = run(request)
channel = run(dict(request, channels=[ground]))
assert spherical.returncode == channel.returncode == 0, (spherical.stderr, channel.stderr)
spherical = json.loads(spherical.stdout)
row = json.loads(channel.stdout)["channels"][0]
assert row["status"] == spherical["status"] == "above_barrier"
assert row["numerical_analysis"]["scope"] == "spherical_channel_reference"
assert row["numerical_analysis"]["uncertainty"] == spherical["uncertainty"]
assert spherical["uncertainty"]["accepted"] > 0
assert spherical["uncertainty"]["rejected"] > 0

# Unselected, closed, and forbidden channels do not receive a reference.
result = run(dict(base, channels=[closed, {}, dict(l=1, daughter_spin=dict(twice_j=0, parity=1))],
                  parent_spin=dict(twice_j=0, parity=1), uncertainty=dict(sample_count=1)))
assert result.returncode == 0, result.stderr
assert all("numerical_analysis" not in row for row in json.loads(result.stdout)["channels"])
