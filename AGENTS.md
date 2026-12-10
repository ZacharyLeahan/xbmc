# Working on the original Xbox port

This fork tracks Team Kodi’s `Omega` maintenance branch. Its default branch is `codex/omega-original-xbox`. XODK builds the primary Xbox player. The patched NXDK build gives us a second implementation to compare. Check the [SDK revisions](README.md#xbox-sdk-revisions) for the current pins.

## Find the source the Xbox compiles

- For a Kodi source or skin path, look for the same relative path under `xbox/port/` first. For example, the Xbox database wrapper is `xbox/port/xbmc/dbwrappers/Database.cpp`.
- A path listed in `xbox/shared-files.txt` comes from the repository root. When introducing an Xbox override for a shared file, remove its shared-list entry. Each staged path has one source.
- Edit the tracked input. The build runs `xbox/prepare.py` to assemble the tree under `xbox/build/`. For a generated asset such as the boot splash, edit the generator or its inputs. [Source layout](xbox/README.md#source-layout) · [Staging script](xbox/prepare.py)

## Sync and verify

Use SDK updates to review local runtime patches and identify fixes that other projects could use. The [NXDK improvement ledger](xbox/port/docs/NXDK-IMPROVEMENT-LEDGER.md) records component ownership and evidence for potential upstream patches. For UI and launcher changes, follow the [design principles](README.md#design-principles).

When merging upstream Omega, compare the changed upstream paths with `xbox/port/`. Review overlapping changes hunk by hunk and carry applicable fixes into the Xbox copy. For example, the movie-set SQL fix reached the shared video database through the merge, while the database wrapper and SQLite overrides needed the same quoting fix applied locally.

Build the SDK path affected by the change and exercise the user-visible workflow. The two build recipes and their dependencies live in the [XODK player guide](xbox/README.md#xodk-application) and the [NXDK build guide](xbox/README.md#build-the-xbox-application). For test evidence, attribution, and parity updates, follow the [Xbox contributor guide](xbox/CONTRIBUTING.md).

## Continuing parity work

Start with the matching [reference comparison](README.md#feature-comparisons). Keep the observed user-visible result and the open acceptance test in the report. Link detailed measurements beside their fixtures, and distinguish source inspection, xemu and physical Xbox results. A dashboard return alone cannot establish that a probe passed.
