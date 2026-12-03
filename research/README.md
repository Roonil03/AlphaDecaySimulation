# Research tools

These local tools call the native executable's version 1 `--run` JSON interface. They do not implement a second physics solver.

## Batch scheduler

Build with `cd research/go && go build -o scheduler .`. Run `./scheduler -core /absolute/path/to/AlphaDecay -workers 4 -timeout 30s < ../astro/campaign.json > results.json`. Inputs contain a `cases` array with unique IDs and native requests. Output is an ordered array of IDs with either a native `response` or an `error`. A timeout or interrupt terminates active child processes. Individual failures remain in the result array; inspect them before using the data.

## Durable campaign runner

Requires Elixir 1.14+, Erlang and a compiled Go scheduler. Linux also requires `flock`. In `research/elixir`, run `mix deps.get`, then `sh campaign.sh /absolute/campaign-dir /absolute/manifest.json /absolute/scheduler /absolute/alpha-core`. On Windows, from the same directory use `./campaign.ps1 -CampaignDir C:\campaign -Manifest C:\manifest.json -Scheduler C:\scheduler.exe -Core C:\alpha-core.exe`. On Windows the launcher attaches its worker tree to a kill-on-close job before it starts, so forced wrapper termination stops workers; campaign paths cannot contain `%`, `!` or `"`. Only one runner owns a campaign directory; the kernel releases its lock when the process exits. Pause by creating `campaign-dir/paused`, and resume by deleting that file; a running case finishes before pausing. Restart the same command after interruption. Successful results are committed by atomic rename under `results/`, and `events.jsonl` records starts, successes, failures and completion. The runner reconstructs a missing success event if interrupted between result commit and journal append. Inputs cannot change on resume; use a new directory for a different manifest. The optional fifth Linux argument or Windows `-Workers` flag bounds concurrent single-case scheduler processes. Recoverable worker failures are retried automatically up to three total attempts per case; attempts survive restart. Native domain rejections are terminal and persisted. Start a new campaign directory after correcting rejected input. Results are not a substitute for provenance or scientific validation.

Campaign IDs must be nonempty ASCII letters, digits, underscores or hyphens,
and must be unique ignoring case on every platform. For example, `Po212` and
`po212` are rejected before scheduling either case, so a manifest is portable
to case-insensitive Windows volumes. Rename conflicting IDs and use a new
campaign directory. On resume, each stored result must contain its exact case
ID and a response; a mismatched or malformed result stops recovery instead of
being counted as complete. Preserve and investigate that directory before
starting a corrected campaign. The launcher monitors its child before starting
work, so replaying an already-completed campaign returns success while actual
worker failures retain a nonzero exit status.

## Analysis

Create a Python 3.12 virtual environment, install `python -m pip install --require-hashes --only-binary=:all: -r research/python/requirements.txt`, and run `python research/python/fit.py research/python/data/example-v1.json --core /absolute/alpha-core --output fit.json --plot fit.png`. To prepare a pre-split CSV, run `python research/python/prepare.py input.csv --version DATASET_VERSION --source CITATION --output dataset.json`; its columns are `id,split,log10_half_life_s,parent_z,parent_a,q_mev,l,radius_fm`. The sample is illustrative. Replace it with a versioned, sourced dataset and predeclare calibration/validation membership. The analysis fits only a common preformation factor in (0,1], holding assault frequency at 1e21 Hz, and calls the native core at unit preformation for every case. Validation cases do not affect the fitted factor. `python -m unittest` from `research/python` tests the split and normalization.

Only single spherical channels are accepted for this common-factor fit; channel overrides and deformed calculations are excluded. The resulting JSON preserves the dataset's source and description when supplied and can be loaded in the viewer under “Import Python calibration,” where each case retains its calibration or validation label.

## Proofs and design

In `research/lean`, `lake exe cache get && lake build` uses the pinned Lean/mathlib versions. Proofs concern mathematical conditions, not the accuracy of floating-point calculations or nuclear-model assumptions. The Astro language sketch and separate runnable campaign are described in `astro/README.md`.

The workflows pin actions and verify Hex/Elan archives before installation.
See [reviewed build inputs for v1.0.0](https://github.com/Roonil03/AlphaDecaySimulation/blob/v1.0.0/docs/build-inputs.md) for trusted digest sources,
the Python lock update procedure, and required review and validation.




