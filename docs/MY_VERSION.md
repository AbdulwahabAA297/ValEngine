# Keeping this version

How the original's new versions come in, and what has to stay true.

## Where things are

- New code is in `src/trainer`, and its tests are `tests/trainer_*_tests.cpp`.
- The files of the original only have the lines that call it, each with the word `trainer`. To see them all: `git diff original/main -- src ':!src/trainer'`.
- `main` has the releases, and `trainer` the work that goes on.

## Bringing in the original's changes

```powershell
git remote add original https://github.com/koalabrezo/ValEngine.git   # once
git remote set-url --push original no-push-to-the-original            # so that nothing can go there by mistake
git fetch original
git checkout -b from-original trainer
git merge original/main
```

1. Conflicts are nearly always in a line next to one that says `trainer`. Keep both: what the original changed, and the line that calls this version.
2. `README.md`, `VERSION` and `src/update/download.h` stay as they are here.
3. Run `tools/dev.ps1 build`, then `test`. Push the branch `trainer`: GitHub builds and tests it on Windows, and leaves the pictures of a made-up match in `trainer-results`.
4. Look at a match, a drill and the Collection before a release.

## Rules

- **Files of the person are never touched by an update.** An update only writes in `play` and to the few files next to the launcher (`placeOf` in `src/update/package.cpp`). A new folder of
  the person goes into the list of `tests/update_tests.cpp`.
- **What an older version read must still open.** If the format of a file read from the game changes, the reader of the older one stays. The program must open with what is there when
  VALORANT, its key or the internet are gone.
- **A change of the extractor** has to say which files it affects, with `tools/affected.ps1`.
- **Nothing of the game, no key, no match and no result goes into the repository.** `tools/check_clean.ps1` looks for them.
- **No names and no ids of players**, anywhere.
- **The bots of the original do not change** unless there is a habits file.

## A release

`VERSION` gets a new number and `docs/NEWS.md` says what is new, in a few lines. A tag such as `v2.01.00` on `main` builds the .zip, tests it and makes the release. The update button reads only these releases.
