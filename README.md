# Sensus Radio Validation

Apps for SPAppstore, the app installer for the head unit.

## Add this repository

In SPAppstore, open **Repositories**, press **Add repository** and type this
repository's GitHub name, `user/repo`, or the web address of this folder.

## For the maintainer

`repo-tool.py` is in the `tools` folder of SPAppstore; `docs/repositories.md` there explains it.

    python repo-tool.py add    . path/to/app-folder --version 1.0.0 --summary "What it does"
    python repo-tool.py check  .
    python repo-tool.py test   .        # installs every app with the real Store service, on a PC
    python repo-tool.py remove . "App name"

Commit `spappstore.json` and `packages/` and push: the Store reads the published files.

## Source

Browse the corresponding Sensus Radio 0.2.7 source in
[`source/SensusRadioNative/`](source/SensusRadioNative/), or download
[`sources/SensusRadio-0.2.7-source.zip`](sources/SensusRadio-0.2.7-source.zip).

## Development notes

The project handoff and technical learnings are in
[`SensusRadio_skills.md`](SensusRadio_skills.md). Private playlist URLs and
configuration files are intentionally excluded.
