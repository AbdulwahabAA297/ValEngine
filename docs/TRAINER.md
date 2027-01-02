# What this version adds

This is a modified version of [ValEngine](https://github.com/koalabrezo/ValEngine) by koalabrezo, under the same license. Nothing of the original was taken out.
What is new lives in `src/trainer`; in the other files, the lines it needs say `trainer`.

## 2.00 (January 2027)

- **PLAY, MATCHES**: real matches, from `.match` files in the folder `matches`, on the map where they were played. Everybody where they were, what they aimed at, every shot, hit and
  kill, the spike, the score and who is alive. Through the eyes of any of the ten players or with a free camera, stopping, slower, faster, and round by round.
- **CHECK**, in the Esc menu of a match: ten moments to look at and answer yes or no, and what the program measures by itself: the feet on the floor, the aim on who is killed, no wall
  in between, the spike where it was planted. Both go to `shared/<match>.check.txt`.
- The program is never open at the same time as VALORANT. It looks only at the names of the open programs.
- The update button reads the releases of this repository.

Nobody is named: players are "Jett 1", "Sova 2". Match files are never part of the repository or of a release, and updates never touch `matches` or `shared`.

## The code

| File | What it does |
| --- | --- |
| `match_file` | reads a match and refuses one that is not whole |
| `match_play` | who is where, looks where and holds what at any moment |
| `match_check` | the measures and the ten moments |
| `viewer` | the time that runs, stops and jumps, the eyes and the free camera |
| `show_match` | all of it on the screen, and the menus |
| `valorant_guard` | closes the program when VALORANT is open |

The rules have tests with a made-up match, in `tests/trainer_match_tests.cpp`, which also writes one to look at: `trainer_match_tests --write <file>`.
