# Reviewed build inputs

Changes to workflow action SHAs, bootstrap URLs/digests, and Python locks require
maintainer review in a pull request. Do not replace a pin with a moving tag,
branch, latest-version lookup, or a checksum downloaded during the build.
[CODEOWNERS](../.github/CODEOWNERS) routes these changes to `@Roonil03`;
enforcing approval requires GitHub branch protection or a ruleset with required
code-owner review. CODEOWNERS alone does not enforce approval.

## GitHub Actions

Both [native](../.github/workflows/ci.yml) and
[research](../.github/workflows/research.yml) workflows use full commit SHAs.
Inline comments record release versions. The Rust action has no release tag;
its comment records the reviewed `stable` branch snapshot date. The Rust
toolchain selector remains `stable`, as before.

To update an action, review the upstream release notes and changes from the
current commit, then resolve the tag in the action's own repository:

```sh
git ls-remote https://github.com/OWNER/ACTION.git refs/tags/VERSION 'refs/tags/VERSION^{}'
```

Use the peeled `^{}` commit for an annotated tag, not the tag object. Update
the SHA and version comment together. For an action without release tags,
resolve `refs/heads/stable` and record the review date. The initial pins were
resolved against the upstream repositories on 2026-12-01.

## Hex and Elan

[research/bootstrap.py](../research/bootstrap.py) contains the trusted input
URLs and digests. It downloads into a temporary file, verifies its digest,
then publishes the verified archive for installation. Errors and mismatches
stop the workflow before an installer can run. Its tests exercise both real
pins with tampered payloads and verify that no installable file remains.

Hex is **2.2.1**, built against **Elixir 1.18.0**, compatible with the workflow's
Elixir 1.18.4. The SHA-512 is from the publisher's
[version/checksum index](https://builds.hex.pm/installs/hex-1.x.csv), row
`2.2.1,...,1.18.0`. Review upstream changes and the publisher's index when
updating it; download the archive separately and verify the recorded checksum
before committing a new pin. The build never runs `mix local.hex` to discover
a changing bootstrap. Elixir library dependencies retain their checksummed
`mix.lock`. `setup-beam` has both automatic Hex and Rebar installation disabled;
the current Jason dependency builds with Mix and does not require Rebar.

Elan is **4.2.4**, using the `elan-x86_64-unknown-linux-gnu.tar.gz` release
asset. Its trusted SHA-256 is the `digest` field from the publisher's
[release API](https://api.github.com/repos/leanprover/elan/releases/tags/v4.2.4).
The archive was downloaded and checked against this field before pinning.
Review the [release](https://github.com/leanprover/elan/releases/tag/v4.2.4)
and verify the new asset digest when updating. This pins the installer binary
itself, avoiding a shell bootstrap that subsequently selects a moving release.
Lean and mathlib retain the versions in `lean-toolchain` and `lake-manifest.json`.

## Python analysis

The supported locked build environment is **Python 3.12** on Windows and Linux.
`requirements.in` lists direct requirements; `requirements.txt` locks the full
resolved dependency graph and distribution SHA-256 hashes from PyPI. Install
with:

```sh
python -m pip install --require-hashes --only-binary=:all: -r research/python/requirements.txt
```

Requiring wheels avoids running an unpinned source-build dependency chain.
To refresh the lock in a separate Python 3.12 environment:

```sh
python -m pip install pip-tools==7.5.2
python -m piptools compile --generate-hashes --strip-extras --output-file research/python/requirements.txt research/python/requirements.in
```

Use `--upgrade` only for an intentional dependency update. Review every changed
version and its PyPI release metadata/hashes, including transitive changes.
Check hash-enforced wheel installation for Windows and Linux. Before merging
any input update, require the native and research build/package matrices
(including isolated artifact checks) and the pinned Lean proof build to pass.
