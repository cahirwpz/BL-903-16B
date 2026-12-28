# Working rules

Rules for everyone who changes this repository, human or agent.

## Concerns

**Table 1.** Where each concern lives

| Concern | Answers | Lives in |
| --- | --- | --- |
| Repository rules | How the repo is maintained | This file, `checks/` |
| Environment | Which tools exist and at which version | `activate`, `setup/` |
| Hardware & format | Board, flash, format and debug notes; open tasks | `docs/` |
| Console code | SDL2 shim, unit tests and sample apps | `src/`, `cmake/` |
| Third-party SDK | Pinned clean-room MIT submodules | `third_party/` |
| Utilities & tests | Tool index, contracts and synthetic tests | `tools/README.md`, docstrings |
| CI checks | Automated hooks and toolchain smoke tests | `.github/workflows/`, `.pre-commit-config.yaml` |

## Scope and copyright

Never commit firmware, dumps, extracted files, game names, artwork, audio,
vendor SDKs or serials. Treat the retail PCB as IP: commit no photos,
layouts, schematics, BOMs or designator/trace maps. Keep backups and
unpacked files outside Git (or in gitignored `extracted/`, `private/`,
`*.bin`).

All committed unit tests (`tools/*_tests.py`, `checks/*_tests.py`) must use
synthetic fixtures only. Never make automated tests depend on a local
`dump.bin`.

## Evidence and documentation

- Each fact has one owner page, listed in the
  [documentation guide](docs/README.md). Other pages link to it and do not
  repeat values.
- When a finding changes, update its owner. Then search `docs/` and the READMEs
  for the old value, and close any question it answers.
- Keep open tasks and questions only in [todo](docs/todo.md). Delete finished
  ones and record the result on the owner page.
- Mark findings with the labels in [references](docs/references.md):
  observed/measured, strong inference, candidate/reference or unknown.
- Cross-check external hardware claims against multiple sources and local
  data. Note exact source and commit or date provenance in every table.
- Keep every Markdown file within [cogload](checks/cogload.py) default limits;
  cut or split files instead of adding profiles.
- Verify relative links and anchors with [links](checks/links.py).

## Environment and checks

- Run `source ./activate` from the repository root in every new shell.
- Store binary assets listed in `.gitattributes` with Git LFS.
- Avoid `float`/`double` in `src/` (no FPU; see [cpu](docs/cpu.md)).
- Keep setup self-contained in `.venv`. `setup/check-packages.sh` checks host
  tools only and never installs system packages with `sudo`.
- Pin every external URL (commit or SHA-256) and Python requirement (`==`);
  [pins](checks/pins.py) enforces this.
- Keep `pre-commit` hooks green, including `shellcheck`, `cogload`, `links`,
  `pins`, and the `checks/` and `tools/` unit tests.

## Options and commits

- When presenting options, state pros and cons and mark the cleanest choice.
- Check pinned libraries before writing custom parsers or writers. Avoid
  adding unrequested features.
- Keep diffs minimal and split changes into focused commits by concern.
- Commit only with the user's approval. Never push without being asked.
