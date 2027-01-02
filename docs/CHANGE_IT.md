# How to change it

For whoever changes this version, a person or a chat. Start at the top: the first two parts need no build.

## 1. Text and numbers: one `.content` file

The program reads `assets/content/trainer.content`, which is inside of it, and then every file of the folder `content` next to it, in the order of their names. What has the same name takes the place of what was
there. Press ADD FROM A FILE, or put it in the folder: it works at once, without closing anything. Lines that start with `#` are notes.

```text
content 1
title Harder corners

# A new scenario that starts as another one, and only says what is different
scenario corner-far
like hold-the-corner
title Hold the corner, far away
near 24 24
far 34 40

card corner-far
title Hold the corner, far away
goal Your first bullet when he comes out, from far away
todo Wait with the crosshair one step away from the edge
todo Shoot when he is in it
avoid Following him with the mouse

set holding
like holding
has corner-far

pool Infinity Duality Rook Triad Jam Pitt Plummet

guide Ascent
attack Smoke Heaven, and then dash onto the site
defense One Operator shot at A Main, and away
```

- A name has small letters, numbers and `-`. `like` can only take what is already there.
- Two numbers are level 1 and level 5: `near 12 20` begins at 12 m and ends at 20 m. Everything a scenario can say is in `src/trainer/aim.h`, and every one that exists, in `assets/content/trainer.content`.
- `guide` takes the place of all the lines of that map. `pool` has the names of the files of the maps: Haven is Triad, Lotus is Jam, Bind is Duality, Abyss is Infinity, Sunset is Juliett, Corrode is Rook,
  Summit is Plummet, Split is Bonsai, Fracture is Canyon, Breeze is Foxtrot, Pearl is Pitt, Icebox is Port, and Ascent is Ascent.
- A file with a mistake changes nothing, and its line says what is wrong.

To try one before sending it: `build/…/trainer_aim_tests` loads the one of the program; or copy the lines into `assets/content/trainer.content` and run that test.

## 2. Files for one map

| Folder | What | First line | Where it is read |
| --- | --- | --- | --- |
| `drills` | a drill, with the enemies and when they use what | `drill 1` | `src/game/drills/drill_plan.cpp` |
| `routes` | angles to preaim, in order | `route 1` | `src/trainer/route.cpp` |
| `holds` | where to stand | `holds 1` | `src/trainer/holds.cpp` |
| `spots` | where to dash and smoke | `spots 1` | `src/trainer/spots.cpp` |
| `sessions` | several trainings, one after the other | `session 1` | `src/trainer/today.cpp` |
| `scenarios` | an aim scenario made in the program | `scenario 1` | `src/trainer/aim.cpp` |
| `habits`, `progress`, `places` | what Sightline says about real matches | `habits 1`… | `habits.cpp`, `today.cpp`, `places.cpp` |

Everything is one thing per line: a word, and its values. Places are in Unreal units (cm) with the feet on the floor, and angles in degrees, except in `drills`, where they are in radians.
The reader of each one is short and says every line it knows, and [FORMATS.md](FORMATS.md) explains all of them.

## 3. Code

### What he says → which file

| He talks about | File |
| --- | --- |
| TODAY, the plan, breaks, warm-up, sessions | `today.cpp` (rules), `today_page.cpp` |
| WHAT I NEED, where I die, my habits | `weak.cpp` (rules), `need_page.cpp` |
| PREAIM, its levels and scores | `preaim.cpp` (rules), `need_page.cpp` |
| the aim scenarios | `aim_drill.cpp` (how they move and count), `aim_page.cpp`, and the texts in `trainer.content` |
| training modes on a map (retake, duels, defender…) | `modes.cpp`, rows in `place_page.cpp` |
| holding an angle, places to hold | `hold_drill.cpp`, `holds.cpp` |
| steps behind a wall, quick look, think while you aim | `senses.cpp` |
| deathmatch | `deathmatch.cpp`, `game_page.cpp` |
| full match, money | `full_match.cpp`, `real_rounds.cpp`, `full_page.cpp` |
| enemies who play like real people | `mind.cpp` (one of them), `crowd.cpp` (all of them), `habits.cpp` |
| enemy smokes, flashes, fires, recons | `effects.cpp` (what they do), `utility.cpp` (what they look like), `crowds.cpp` |
| the fight report and the line after a round | `recorder.cpp` (what happened), `report.cpp` |
| stop trainer, burst limit | `stop_trainer.cpp`, `game_page.cpp` |
| watching a match | `viewer.cpp`, `show_match.cpp`, `show_eyes.cpp` |
| playing a real fight again | `situation.cpp` |
| Jett's dash and smoke | `jett_plan.cpp`, `spot_finder.cpp`, `spot_drill.cpp`, `jett_page.cpp` |
| lessons | `lesson.cpp` |
| progress, my maps in colours, search | `progress_page.cpp` |
| one file with everything of mine | `backup.cpp` |
| what Sightline can ask for, and what it is told | `link.cpp`, `order.cpp` |
| songs from Spotify | `live_song.cpp` (the beat), `src/app/rhythm/rhythm_live.cpp`, `ear.cpp` |
| the results files | `results.cpp` (written), `history.cpp` (read) |
| a setting | `src/game/settings/settings.{h,cpp}`, and the row in the page it belongs to |

### A new training mode

1. Its name in `modes()` of `modes.cpp`, and its card in `trainer.content`.
2. `make()` decides who is where; `watch`, `decide` and `killed` what wins it; `summary` what it says afterwards.
3. `trainer_crowd_tests` plays every mode of the list for a minute by itself. Add what this one has to do.

### Build and test

On Windows: `tools/dev.ps1 build`, and then `tools/dev.ps1 test`. Without Windows, push to the branch `trainer`: GitHub builds it, runs every test, opens it with a made-up match and leaves the results in the branch
`trainer-results` (`status.txt`, `build.txt`, `test.txt` and a picture of each page). It takes about half an hour, and a new push stops the one before.

The rules have no Windows in them, so their tests also run on Linux: compile `val_rules` (the list is in `CMakeLists.txt`) with g++ and C++20, without the few files that include `windows.h`.

To see one page or one training without a hand: `VAL_TAB`, `VAL_SUBTAB` and `VAL_OPEN`, in [TESTING.md](TESTING.md). `tools/look_at_match.ps1` has an example of each one.

### A release

1. Everything above is right in `trainer-results`, and the pictures look right.
2. `VERSION` gets the next number, `docs/NEWS.md` says what is new in a few lines, `docs/TRAINER.md` stays right, and `trainer` goes into `main`.
3. A tag such as `v2.01.00` on `main` makes the release. The Update button of the program brings it to him.

[MY_VERSION.md](MY_VERSION.md) says how the changes of the original come in.
