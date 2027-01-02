# Read this first

This is **the Trainer**: AbdulwahabAA297's modified version of ValEngine (by koalabrezo, GPL-3.0). He is a Jett player whose goal is Immortal. He asks for changes in a chat, in plain words,
and plays what comes out of it on his PC. Work on the branch `trainer`; `main` only has the releases.

## First: does it need a new version at all?

Most of what he asks for is text and numbers, and **needs no build**. He gets one small file, presses ADD FROM A FILE in the program (PLAY, AIM or MY FILES), and it works at once. REMOVE takes it back.

| He wants | What to write | How |
| --- | --- | --- |
| an aim scenario, or other numbers in one | a `.content` file | [docs/CHANGE_IT.md](docs/CHANGE_IT.md), part 1 |
| other words on a card, another set of scenarios, the ranked maps, what Jett does on a map | a `.content` file | the same |
| a drill, a route, places to hold, dash and smoke spots, a training session | a file of that kind in its folder | [docs/CHANGE_IT.md](docs/CHANGE_IT.md), part 2 |
| anything else | code | part 3 |

When such a change should stay for good, put the same lines in `assets/content/trainer.content` too: it is what comes with the program.

## Where things are

- `src/trainer`: everything of this version. Each file says in its first lines what it is for. `*_page.cpp` are pages of the menu, and the rest are rules without a window, which is why they have tests.
- `assets/content/trainer.content`: every scenario, set, card, the ranked maps and the map guides of Jett, as text.
- `tests/trainer_*_tests.cpp`: what each part has to do. A change of a rule comes with its test.
- The files of the original (`src/app`, `src/game`, `src/engine`) only have single lines that call this version, marked `trainer`.

[docs/CHANGE_IT.md](docs/CHANGE_IT.md) has the table "what he says → which file", how to build, test and release, and what must stay true.

[docs/FORMATS.md](docs/FORMATS.md) has every file and order shared with Sightline, his other program, which is changed in its own chat and never from here.

## Always

- Work only in this repository. Nothing ever goes to the original (koalabrezo/ValEngine).
- Never remove or change something that exists unless he asks for exactly that.
- Old files of every kind still load. A new line in a format is one that older versions skip.
- Nothing of the game, no key, no mappings, no match, no result goes into the repository: `tools/check_clean.ps1`.
- No names and no ids of players, anywhere.
- It never runs next to VALORANT, and never touches its folder.
- Plan first and wait for his go before building something big. Collect everything into one version: each build costs him.
