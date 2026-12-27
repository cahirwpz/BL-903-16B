# Working rules

Rules for everyone who changes this repository, human or agent.

## Concerns

**Table 1.** Where each concern lives

| Concern | Answers | Lives in |
| --- | --- | --- |
| Repository rules | How the repo is maintained | This file, `checks/` |
| Environment | Which tools exist and at which version | `activate`, `setup/` |
| Hardware & format | Board, flash, format and debug notes | `docs/` |
| Utilities & tests | Flash tools and synthetic unit tests | `tools/` |
| CI checks | Automated hooks and toolchain smoke tests | `.github/workflows/`, `.pre-commit-config.yaml` |

Keep each fact in one place and link to it from elsewhere.

## Scope and copyright

Never commit firmware, dumps, extracted files, game names, artwork, audio,
vendor SDKs, serials or photos. Keep backups and unpacked files outside Git
(or in gitignored `extracted/`, `private/`, `*.bin`).

All committed unit tests (`tools/*_tests.py`, `checks/*_tests.py`) must use
synthetic fixtures only. Never make automated tests depend on a local
`dump.bin`.

## Evidence and documentation

- Mark findings with the labels in [references](docs/references.md):
  observed/measured, strong inference, candidate/reference or unknown.
- Keep every Markdown file within [cogload](checks/cogload.py) default limits;
  cut or split files instead of adding profiles.
- Verify relative links and anchors with [links](checks/links.py).

## Environment and checks

- Run `source ./activate` from the repository root in every new shell.
- Pin every external URL (commit or SHA-256) and Python requirement (`==`);
  [pins](checks/pins.py) enforces this.
- Keep `pre-commit` hooks green, including `shellcheck`, `cogload`, `links`,
  `pins`, and the `checks/` and `tools/` unit tests.

## Options and commits

- When presenting options, state pros and cons and mark the cleanest choice.
- Keep diffs minimal and split changes into focused commits by concern.
- Commit only with the user's approval. Never push without being asked.
