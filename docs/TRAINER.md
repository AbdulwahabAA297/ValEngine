# What this version adds

This is a modified version of [ValEngine](https://github.com/koalabrezo/ValEngine) by koalabrezo, under the same license (GPL-3.0). Nothing of the original was taken out. What is new lives in `src/trainer`;
in the other files, the lines it needs say `trainer`. To change something, read [CHANGE_IT.md](CHANGE_IT.md).

## 2.00 (January 2027)

Under PLAY, in the main menu:

- **TODAY** plans the training of the day for the time there is: what goes worst, what has to come back today and the main habit first. Each part opens by itself after the one before. Plans can be changed, kept and
  gone on with later. Here are also a warm-up, a check before ranked and a weekly test.
- **WHAT I NEED** reads one's own matches: the habits that cost fights, the maps and sides that are lost, and the places where one dies. Each one can be trained with a press: the angles one died to, the same place to hold,
  or that very fight again.
- **PREAIM**: every way into every site of every map, from level 0 to level 10. What counts is where the crosshair was before each angle opened. Two good rounds in a row go up one level.
- **AIM**: 53 scenarios with five levels and a card each, sets, scores, a scenario maker, Operator and holding an angle.
- **JETT**: what good players of her do on each map, where to dash and smoke, her lessons, and ledges to updraft to.
- **MATCHES**: real matches through the eyes of any player, with their abilities, slowly or fast, and fights of them to play again.
- **PROGRESS**: whether the training shows in real matches, every map in colours by where one wins and dies, what the program still waits for, and one file with everything of one's own.
- **LESSONS**: the program shows how it is done, one practises, and then comes the test.
- **MY FILES**: reading everything of the game at once, updating from a file, a full copy, and changes from a small text file.

On each map:

- Training modes with enemies where people really play: duels, repeek, entry, trade, retake, post-plant, clutch, defender, waves, pistol and eco rounds, beat the Operator, first kill, kit rounds, gun ladder, angle trainer,
  angle holding, steps behind a wall, quick look, think while you aim, turn from the flash and one try.
- Places to hold, whole attack routes, walls worth shooting through.
- **Deathmatch** against people who fight each other too, and a **full match** of one against five who play rounds of real matches.
- Drills can have a rank of their own, go up and down by themselves, bring weak places more often, start from several places, and have smokes, flashes, fires, slows and recons of the enemies. F7 plays the same round again.

In all of them: the fight report, the stop trainer and the graph of the shooting error, a burst limit, slow to full speed, one's own rounds to see again, one switch for every guide, and enemies who play like real people when
there is a file of habits. Without one, the bots of the original stay exactly as they were.

**Reyna** has her abilities, when she is chosen in the Collection. The program starts as Jett, and everything about her stays as it was.

In the rhythm mode, **songs from Spotify**: it hears what the PC plays, finds the beat, and knows the whole song the next time. Only the times of the hits are kept.

Nobody is named: players are "Jett 1", "Sova 2". Match files are never part of the repository or of a release, and updates never touch anything of the person. The program is never open at the same time as VALORANT, and
only looks at the names of the open programs to know it.

## With another program

Another program, such as Sightline, can write files for this one, read what it writes and ask it to open things. They never share code. [FORMATS.md](FORMATS.md) has every file and every order in full.

- **Files**: each folder has one kind, and [CHANGE_IT.md](CHANGE_IT.md) lists them. Everything is text, one thing per line.
- **Orders**: `ValEngine.exe --open <kind> <words>`. When the program is open already, it comes to the front and does it there. It ends with 0 when it opened, 2 when it cannot be opened, 3 when VALORANT is open, and
  4 when that map was never read.

| Order | What it does |
| --- | --- |
| `match <file> [round] [ms]` | watches it, from there |
| `situation <file>#<id>`, `situation <file>#at-<round>-<ms>` | plays that fight; the second one needs nothing written in the match |
| `route`, `drill`, `spots`, `hold`, `session` `<file>` | plays it |
| `training <map> <mode>` | a training mode |
| `training <map> preaim [way in]` | a way in, at the level one has there; without its name, the one that needs it most |
| `training <map> weak route\|hold attack\|defense <x> <y>` | what kills me near that place |
| `training <map> at preaim\|hold <x> <y> <z> [yaw] [side]` | a place somebody pointed at |
| `aim <scenario or set> [level n]`, `lesson <id> [demo\|practice\|test]`, `deathmatch <map> free\|team` | the same as in the menu |
| `today [minutes] [ranked] [start]` | with minutes or `start` it makes the plan and begins; alone, it opens the page |
| `ready`, `weekly` | the check before ranked, the weekly test |
| `page today\|need\|preaim\|aim\|jett\|maps\|modes\|matches\|progress\|lessons\|files` | opens that page |
| `do skip\|stop\|pause\|go\|again\|continue\|menu` | while something is played |
| `set help learn\|play\|test`, `set level auto\|learn\|fade\|test`, `set rank <name>`, `set speed 50-100`, `set stop off\|lock\|show\|test\|auto` | a setting |

- **`shared/now.txt`** says what goes on, and changes up to twice a second: `state` (`menu`, `walking`, `training`, `paused`, `watching` or `closed`), `map`, `title`, `order`, `mode`, `source`, `round`, `score`, `last` (how the last
  round went, and the mistake), `points`, `plan` and `left`.
- **`results/*.jsonl`** gets a line for each fight, angle and round as soon as it ends. **`shared/trainer.txt`** says the version, what it reads, the heights of the heads, and what it still waits for.
- The other way round, this program opens `Sightline.exe --open match <id> <round> <ms>` when that file is in the folder around its own.

## Where it comes from

- The engine, the bots, the drills, the editor and everything that is not in `src/trainer`: koalabrezo and the people of ValEngine.
- From pull requests of the original: the drills for the 13 maps, how often a place has somebody, ropes, teleporters, bots that stand still and faster collision by clayprod; opening a drill from outside and the
  fall zones by mxziino; practice sessions by luucabg.
- Reyna, with her rules, her tests and how she is read from the game, and keeping a place and a point with one key, come from the ValEngine of yank-machado.
- The aim scenarios were made for this program after the ideas of scenarios for KovaaK's by boON, quetucirujano, StarkLN, zip and others. None of their files is in here.
- The training modes are inspired by the ones of refrag.gg.
- What Jett does on each map is told in our own words after guides of Mobalytics, Dignitas, Sportskeeda, Dot Esports, Hotspawn, Red Bull, THESPIKE.GG and others; `src/trainer/ideas.cpp` has the address of each one.
