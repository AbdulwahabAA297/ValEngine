# The files and orders that Sightline and the Trainer share

Version 1 of every format, in its final edition. The two programs share files and orders only. They never share code, and neither one opens the other's database.

What to change it with is in [CHANGE_IT.md](CHANGE_IT.md). A new line in a format is one that older versions skip, and a new key in the results too.

---

## 0. Folders

The Trainer is in a folder of its own, which is called `Trainer` here. Sightline asks me once where it is (the folder with `ValEngine.exe`) and remembers it. Every path is relative to that.

| Folder or file | What | Written by | Read by |
| --- | --- | --- | --- |
| `Trainer\matches\*.match` | whole matches | Sightline | Trainer |
| `Trainer\matches\*.marks` | situations I marked myself in a match | Trainer | both |
| `Trainer\matches\*.sight` | who could see whom, worked out on the real map | Trainer | Sightline |
| `Trainer\habits\enemies.habits` | how real enemies play, per rank | Sightline | Trainer |
| `Trainer\habits\strafes.paths` | how real players strafe in a fight, step by step | Sightline | Trainer |
| `Trainer\routes\*.route` | preaim routes | both | both |
| `Trainer\spots\*.spots` | where to dash and smoke, one file per map | both | both |
| `Trainer\holds\*.holds` | where to stand on defense, one file per map | both | both |
| `Trainer\progress\real.progress` | my real numbers week by week, and those of Immortal players | Sightline | Trainer |
| `Trainer\places\*.places` | where I win and die, and where good players get the first kill, one file per map | Sightline | Trainer |
| `Trainer\sessions\*.session` | training sessions | both | both |
| `Trainer\drills\*.drill` | drills | both | both |
| `Trainer\results\YYYY-MM.jsonl` | my results | Trainer | Sightline |
| `Trainer\shared\trainer.txt` | version, head heights, installed maps, what is still missing | Trainer | Sightline |
| `Trainer\shared\now.txt` | what goes on in the Trainer at this moment | Trainer | Sightline |

These folders belong to the Trainer alone. Sightline never reads or writes them: `plans` (training plans I saved), `scenarios` (aim scenarios I made), `rounds` (my own rounds, in the shape of a match file, **never count them as real matches**), `pixels` (places I marked), `songs` (beats of songs), `content` (changes of texts and scenarios) and `backups`.

## 1. Rules for every file

1. **Text** in UTF-8 without BOM. One thing per line: a word that says what it is, then its values, separated by one space. Decimals use a dot. Lines end in `\n` (`\r\n` is accepted).
2. The **first line** is the format's name and version, such as `match 1`. A higher version than the reader knows: the file is refused with a message.
3. **Unknown lines are skipped**, so new lines can be added later without breaking anything. Empty lines and lines that start with `#` are skipped too.
4. A value that is not known is `-`. Never write 0 for "not known".
5. **Names of files:** letters, digits, `-` and `_` only, plus the extension.
6. **Writing:** write to `name.tmp` in the same folder, then rename it. A file with its final name is always whole. Results are the one exception (part 6).
7. **No names and no ids of players**, and no match id from Riot. Players are `Jett 1`, `Sova 2`. Sightline makes its own id for each match.

### Text that tells me what to do

These lines are optional in `.route`, `.drill`, `.session`, `.spots` and `.holds`. The Trainer shows them on a card before I start. Without them it writes the card itself.

| Line | Values |
| --- | --- |
| `goal` | what it is for, in one sentence |
| `todo` | one step of what to do. Up to 3, in order |
| `avoid` | the mistake to avoid, in one sentence |

- Each one is text until the end of the line, at most 160 characters. Plain words, in English.
- **Where:** in a route, a drill and a session at the top, before the first `angle`, `spot` or `item`. In spots and holds after the `spot` or `hold` they belong to.
- **Never say where an enemy is or will be.** In a drill I have to find that out myself. What a preaim route or a hold shows anyway is fine.

### Units

- **Places:** centimetres, in the coordinates of the game (X, Y, Z up). No conversion, no mirroring.
- **Yaw:** degrees, 0 looks along +X, 90 looks along +Y, from -180 to 180.
- **Pitch:** degrees, up is positive, from -90 to 90. If a replay says 350, write -10.
- **Time:** whole milliseconds since the round went live (the barriers dropped). The buy phase is negative.
- **Warning:** `.drill` files are older than these rules. In them the yaw is in **radians**. Everything else here is in degrees.

### Heights: read this before anything else

A standing body is 196 cm tall and a crouched one is 156 cm. The `z` of a replay is the middle of the body, so it is 98 above the feet when standing but only **78 when crouched**.

| File | Its z is | To get there from a replay |
| --- | --- | --- |
| `.match`, lines of players | **middle of the body**, exactly as in the replay | nothing: write it as it is |
| `.match`, lines of the spike and of ability objects | the object itself, as in the replay | nothing |
| `.drill`, `.route`, `.spots`, `.holds`, `.places`, `.jsonl` | **feet**, on the floor | standing: z - 98. Crouched: z - 78 |
| `.session`, `.habits`, `.paths`, `.progress`, `.sight`, `.marks` | no heights in them | |

- The Trainer turns match heights into feet itself. It checks them against the floor of the real map, says the difference it found, and refuses the file if that difference is not steady.
- While somebody is crouching down or standing up the middle is between the two. For a drill, a route, a spot or a hold use a moment when the player has been standing or crouched for at least 0.3 seconds.
- Never use a moment in the air for a drill, a route or the place to stand of a spot.
- A bot placed below the floor falls out of the map. The Trainer puts a place on the floor when it is up to 60 cm off, and refuses it with a message when it is farther.

### Maps

Always the name in the game files: `Ascent` (Ascent), `Bonsai` (Split), `Triad` (Haven), `Duality` (Bind), `Port` (Icebox), `Foxtrot` (Breeze), `Canyon` (Fracture), `Pitt` (Pearl), `Jam` (Lotus), `Juliett` (Sunset), `Infinity` (Abyss), `Rook` (Corrode), `Plummet` (Summit).

### Weapons

`Classic Shorty Frenzy Ghost Bandit Sheriff Stinger Spectre Bucky Judge Bulldog Guardian Phantom Vandal Warden Marshal Outlaw Operator Ares Odin Knife`

Anything else in the hands is `Spike` or `Ability`.

In `.drill` files a weapon is its place in this list, from 0 (Classic) to 19 (Odin), and -1 is any. Vandal is 13. There is no knife there.

### Agents

The name the game shows, without spaces: `Jett`, `KAY/O`, `Sova`.

---

## 2. Match file: `matches\<id>.match`

One whole match, exactly as it happened.

```text
match 1
id a7f3c21e
map Ascent
mode competitive
date 2027-01-02
player 1 1 Jett 1 Jett 1
player 2 1 Sova 0 Sova 1
player 6 2 Jett 0 Jett 2
player 7 2 Omen 0 Omen 2
round 1 2 104000
score 0 0
weapon -4000 1 Ghost
life -4000 1 100 50
track 1
-1000 4405.2 -4666.7 499.0 -66.52 -1.20 0
-969 4405.2 -4666.7 499.0 -64.10 -1.20 0
52100 5210.4 -5120.3 479.0 -58.31 -2.05 1
track 6
-1000 9120.0 -6210.5 599.0 120.00 0.00 0
52100 6503.6 -7342.2 599.0 118.42 1.10 0
shot 52100 1 Ghost -58.31 -2.05
hit 52100 1 6 Ghost head 105 0
kill 52100 1 6 Ghost 1 0
carry 1000 7
cast 31200 7 E Dark Cover
object 12 32100 47100 7 smoke 410 5210.0 -6120.0 620.0 Dark Cover
path 12 31200 4800.0 -5600.0 900.0
path 12 32100 5210.0 -6120.0 620.0
plantstart 60100 7
plant 64100 7 6204.0 -7010.5 501.0 90.00 A
defusestart 80100 1
defusestop 83200 1
defusestart 90000 1
defused 97000 1
won 1 defuse
situation S1 51000 53500 1 sightline Dry peek into A Main
end 5
```

The numbers above are made up, to show the shape.

### Top of the file

| Line | Values |
| --- | --- |
| `id` | Sightline's own id of the match: letters and digits |
| `map` | see Maps |
| `mode` | `competitive`, `unrated`, `swiftplay` or `other`. Only five against five: no deathmatch |
| `date` | day it was played, `YYYY-MM-DD` |
| `player` | number 1 to 10, team 1 or 2, agent, 1 if it is me (otherwise 0), then the label until the end of the line |

Team 1 is always my team. In a match without me it is the team that defends first.

### Each round

A round starts with `round` and goes on until the next `round` or `end`.

| Line | Values |
| --- | --- |
| `round` | number from 1, team that attacks (1 or 2), length in ms |
| `score` | rounds won by team 1 and by team 2 **before** this round |
| `won` | team that won it, and how: `elimination`, `detonate`, `defuse`, `time` or `surrender` |
| `track` | number of a player. The lines after it that start with a number are its samples |

**A sample** is: `time x y z yaw pitch flags`

- `flags` is the sum of: 1 crouched, 2 scope or aiming down sights, 4 in the air, 8 walking silently, 16 **jumped here**.
- 16 means "do not slide from the sample before to this one". It is for teleporters, teleport abilities and coming back to life. Jett's dash is not one: it is fast, but it is a real path.
- Samples of one player go in order of time. One `track` per player and round, from at least 5 seconds before the round goes live until the player dies or the round ends. After coming back to life the same `track` goes on.
- Write every sample the replay has, up to 64 per second. If it has more, keep every second one. **Do not smooth, round off or fill gaps.** 20 per second is enough for walking, but flicks need more.
- For a gap in the replay longer than 250 ms, put 16 on the sample after it.

**Events**, in any order. `slot` is the number of a player.

| Line | Values |
| --- | --- |
| `weapon` | time, slot, weapon now in the hands |
| `life` | time, slot, health, armour. Once at the start of the round and after every change |
| `shot` | time, slot, weapon, yaw and pitch of the bullet (`-` `-` if only the view is known). One per trigger pull, so one for a shotgun |
| `hit` | time, shooter, who was hit, weapon, `head` `body` or `leg`, damage, 1 if through a wall |
| `kill` | time, killer (0 for nobody), who died, weapon or `Ability` `Spike` `Fall`, 1 if a headshot, 1 if through a wall |
| `revive` | time, slot |
| `carry` | time, slot that has the spike now, or 0 when it is on the ground |
| `plantstart` | time, slot |
| `plant` | time, slot, x y z of the spike on the ground, its yaw, site (`A`, `B` or `C`) |
| `defusestart`, `defusestop`, `defused` | time, slot |
| `exploded` | time |
| `cast` | time, slot, key (`C` `Q` `E` `X`), name of the ability until the end of the line |
| `object` | id, from, until, slot, kind, radius in cm, x y z, name until the end of the line |
| `path` | id of an object, time, x y z: where it was. For what moves, and for the points along a wall |

- `kind` is one of `smoke flash molly slow recon wall trap heal other`. What does not fit is `other`: it shows as a marker with its name.
- An object belongs to the round it is in. `from` is when it starts to work, and `until` when it ends. A flash: `until` is when it pops.
- `radius` is `-` when the replay does not say it. The Trainer then uses its own table.

**Situations** marked by Sightline, in the round they belong to:

`situation id from until slot who title...`

- `id`: `S1`, `S2`... never used twice in one match, in any round. Mine, in the `.marks` file, are `M1`, `M2`...
- `from` is when the fight begins (the first moment one of them could see the other, or the first shot) and `until` when it was decided. The Trainer adds the seconds before by itself.
- `slot` is the player whose place I take. `who` is `sightline` or `me`.

**The last line** is `end` and the number of samples in the file, all players and rounds together. Without it, or with another number, the file is refused as incomplete.

Size: about 13 MB at 20 samples a second and about 40 MB at 64, for 24 rounds.

### My own marks: `matches\<id>.marks`

The Trainer never changes a match file. What I mark goes next to it:

```text
marks 1
match a7f3c21e
mark 1 M1 51000 53500 1 me Lost this one on A Main
```

`mark round id from until slot who title...`: the same as `situation`, with the round first.

---

## 3. Habits file: `habits\enemies.habits`

How real enemies played, as **single real values**. No averages: the Trainer needs the spread.

```text
habits 1
date 2027-01-02
rank Gold 412
person 9
fight 14.2 265 1.8 -0.9 1 0 0 1
fight 22.0 340 -3.1 -2.4 0 1 0 0
burst Vandal 14.2 4 310
strafe 85 190
hold 2400
next repeek 900 1 0
next leave 400 0 1
swing 2 350
trade 1400 8.5 1
utility flash 620
op 31.5 340 1 elsewhere 1400
person 7
fight 9.0 210 0.4 0.2 1 0 1 1
end 2
```

- `rank` is the name of the rank and how many fights were measured in it. Ranks: `Iron Bronze Silver Gold Platinum Diamond Ascendant Immortal Radiant`.
- `person` starts **one enemy in one match** and says how many fights they had. No name, no number, nothing that says who it was. Everything until the next `person` is theirs. This matters: the Trainer gives each bot one whole person, so a fast and careless enemy stays fast and careless.
- `end` has the number of persons in the file.

| Line | Values | How to measure it |
| --- | --- | --- |
| `fight` | distance in m, reaction in ms, side and height of the aim in degrees, 1 if the first bullet hit, 1 if moving, 1 if crouched, 1 if already aiming there | one for each fight in which they shot |
| `burst` | weapon, distance in m, bullets, ms until the next burst (`-` if none) | bullets less than 200 ms apart are one burst |
| `strafe` | cm moved sideways, ms standing still after it | during a fight, each time they stop or turn back |
| `hold` | ms | how long they stayed within 50 cm and 10 degrees with nobody in sight, before doing something else |
| `next` | `hold` `repeek` `elsewhere` `leave` or `push`, ms until it began, 1 if from the same place (within 1 m), 1 if they had been hit | what they did after losing sight of somebody they were fighting |
| `swing` | how many came out together, ms between the first and the last | enemies within 8 m of each other who come into view within 1.5 s |
| `trade` | ms, distance in m, 1 if done | a teammate died within 20 m: until the killer died, or 5000 and 0 |
| `utility` | `flash` `smoke` `recon` `molly` or `slow`, ms | from when it started to work until somebody of that team came into view |
| `op` | distance in m, reaction in ms, 1 if it hit, then `hold` `repeek` `elsewhere` `leave` or `push` and the ms until it began | optional: one for each shot with an Operator at somebody in view. The last two mean the same as in `next`, counted from the shot |

Exact meanings, because the Trainer measures its bots the same way and compares the two:

- **Reaction:** from the first moment there is a clear line from their eyes to the other player's head or chest, inside 51 degrees to either side of where they look, until their first bullet. Nothing counts over 2000 ms.
- **Aim:** at the first bullet, from the middle of the other player's head. Side: right is positive. Height: above the head is positive.
- **Moving:** faster than 150 cm per second over the ground at the first bullet. That is where the rifles stop being accurate: 27% of their top speed.
- **Already aiming there:** less than 5 degrees to the side at the moment they could first see.
- **Eyes** are 175 cm above the feet, 135 when crouched.

A rank needs at least 300 fights and 30 persons. With less, that rank keeps the bots it has today. A person needs at least 5 fights.

**Matches I did not play in** count too, such as a friend's match that I downloaded. All ten players count as enemies there. The rank is the one of each player in that match. When it is not known, use the rank of the friend.

**Line of sight** needs the walls of the map, which are not in a replay. If Sightline does not have them, the Trainer writes them out: see part 8, `--sight`.

### Real strafes: `habits\strafes.paths`

The path of a real player while he strafes in a real fight. The Trainer makes an enemy move along it, so nothing is guessed. This is what makes the strafing enemies as good as Immortal players, as soon as there are Immortal matches.

```text
strafes 1
date 2027-01-02
rank Immortal 86
fight Vandal 18.4 won
0 0.0 0.0 0 0
47 6.1 0.2 0 0
94 21.8 0.5 0 0
391 96.4 2.1 0 0
438 97.0 2.1 1 1
547 97.0 2.1 1 1
843 61.3 1.8 0 0
1250 -44.9 1.2 0 2
end 1
```

- `rank` is the name of the rank and how many fights of it are in the file. Everything until the next `rank` belongs to it.
- `fight`: his weapon, the distance to the other player in m, and `won`, `lost` or `broke_off`.
- The lines after it are his samples: `ms right forward crouched shots`
  - `ms` from the start of the fight. The first sample is `0 0.0 0.0`.
  - `right` and `forward` in cm from where he started, **as he sees it**: `forward` is towards where the other player stood at the start, flat on the floor, and `right` is to his right. The direction stays the same for the whole fight.
  - `crouched` is 1 or 0. `shots` is how many bullets he shot since the sample before.
- `end` has the number of fights in the file.
- Write every sample the replay has, up to 64 per second. Do not smooth. 20 per second is enough: played back, the path is then at most 1.3 cm off.

**A fight goes in when all of this is true:**

1. Both could see each other, or shot at each other. It starts at that moment, and ends when one dies or after 1 second without seeing each other.
2. He stopped or changed direction at least twice.
3. It lasted at least 0.8 seconds.
4. He was on the ground all the time, without a dash or another ability that moves him, and the floor did not go up or down more than 30 cm.
5. He had a gun in his hands that is not an Operator.

Everybody counts except me. A rank needs at least 50 fights. Until then the Trainer uses its own strafes.

### `matches\<id>.sight`, written by the Trainer

```text
sight 1
match a7f3c21e
see 1 1 6 51820 52100
end 1
```

`see round who whom from until`: `who` had a clear line to the head or chest of `whom` during this time, with walls, closed doors and smokes counted. It does not say that they were looking that way: that comes from the yaw in the match.

---

## 4. Preaim route: `routes\<name>.route`

```text
route 1
title A Main to site
map Ascent
side attack
source sightline
goal Get your crosshair on each angle before it opens
todo Put the crosshair on the marker, at head height
todo Then step out, one angle at a time
avoid Stepping out first and aiming after
angle a1
stand 4405.2 -4666.7 401.0
enemy 6503.6 -7342.2 501.0 0
chance 60
weapon 13
callout A Generator
why You died here 6 times, 4 of them with the crosshair too low
angle a2
walk 4700.0 -4900.0 401.0
stand 5210.4 -5120.3 401.0
enemy 3526.1 -5721.3 401.0 1
chance 40
weapon 13
callout A Wine
why Close corner, clear it before you look at site
end 2
```

| Line | Values |
| --- | --- |
| `side` | `attack` or `defense` |
| `source` | `sightline`, `drill` or `editor` |
| `angle` | id of the angle: letters and digits. **It never changes once it was used**, because the results count by it |
| `stand` | where I stand, feet |
| `enemy` | where the head would be, given as the **feet** of whoever stands there, and 1 if crouched |
| `walk` | optional: points to walk through before this angle, feet, in order |
| `chance` | of each 100 times, how often a bot is there |
| `weapon` | of that bot, as in `.drill` files. -1 is any |
| `callout`, `why` | text until the end of the line. One line each |

`enemy` is the feet and not the head on purpose: the Trainer adds the real height of the head, so both programs always mean the same point.

Angles are done in the order of the file. From 1 to 40 of them. `end` has how many.

### Attack routes

The same file can hold the whole way of a real player from the barrier to the site. These lines are optional, and a route without them works as before.

```text
route 1
title A Main, smoke and dash to Generator
map Ascent
side attack
source sightline
kind attack
site A
alone 1
ghost a7f3c21e 12 3
used 5 3 4
angle a1
walk 4300.0 -4400.0 401.0
stand 4405.2 -4666.7 401.0
at 14200
enemy 6503.6 -7342.2 501.0 0
chance 60
weapon 13
callout A Generator
why Most defenders start here, so clear it before you throw the smoke
spot s1
angle a2
stand 5311.0 -5177.3 501.0
at 16900
enemy 3526.1 -5721.3 401.0 1
chance 40
weapon 13
callout A Wine
why You land with your back to it
after 5600.0 -6900.0 501.0 95.00
end 2
```

| Line | Where | Values |
| --- | --- | --- |
| `kind` | top | `attack`. Without it, it is a preaim route |
| `site` | top | `A`, `B` or `C` |
| `alone` | top | 1 when it worked without teammates: nobody of his team within 15 m, and no smoke or flash of theirs used for it in the 5 seconds before. Otherwise 0 |
| `ghost` | top | match, round and number of the player who runs ahead of me. His `.match` has to be in `matches` |
| `used` | top | how many times this way was taken, by how many different players, and how many times he was alive on the site 3 seconds after he came in |
| `at` | after an `angle` | ms since the barriers dropped, when he was there |
| `spot` | after an `angle` | id of a spot in `spots\<map>.spots`, done right after this angle |
| `after` | after the last `angle` | where to stand once the spike is down: feet and yaw |

Two ways are the same one when they go through the same named places in the same order and use the same spots. Keep the way of the round that went best, and count all of them in `used`. Show the ones with `alone 1` first: I mostly play alone.

---

## 5. Training session: `sessions\<name>.session`

```text
session 1
title Tuesday, crosshair height
source sightline
goal Crosshair on the head before they come out
item route 2 auto a-main-to-site.route
because Your crosshair was too low in 4 of your last 6 deaths here
item aim 5m - head-line
item drill 10 - a-site-retake.drill
item break 5m - -
item situation 3 - a7f3c21e.match#S1
end 5
```

`item kind rounds level what`, played in order. A session made by Sightline has 1 to 5 items. The long plans I make in the Trainer can have up to 60.

- `rounds` is a number, or **minutes** when it ends with `m`: `5m`. With minutes it goes on until the time is over, and the round I am in is finished first.
- `because` is optional, after an `item`: one sentence on why it is there, shown on its card. Use real numbers.
- `name` is optional, after an `item`: what this part is called. Without it the name comes from its file, its scenario or its mode.

| Kind | `rounds` means | `level` | `what` |
| --- | --- | --- | --- |
| `route` | times through it | `auto`, `learn`, `fade` or `test` | file in `routes` |
| `drill` | rounds | `-` | file in `drills` |
| `situation` | tries | `-` | match file, `#` and the id of the situation |
| `lesson` | tries | `demo`, `practice` or `test` | id of the lesson |
| `deathmatch` | minutes | `free` or `team` | name of the map, such as `Ascent` |
| `aim` | runs | `-`, or `1` to `5` for a fixed level of the scenario | id of a scenario, or of a set |
| `training` | rounds | `auto`, `learn`, `fade` or `test` | map, `#` and the mode, such as `Ascent#retake` |
| `spots` | times through them | `auto`, `learn`, `fade` or `test` | file in `spots`, or one spot of it: `Ascent.spots#s1` |
| `hold` | rounds | `auto`, `learn`, `fade` or `test` | file in `holds`, or one place of it: `Ascent.holds#h1` |
| `weekly` | 1 | `-` | `-` |
| `ready` | 1 | `-` | `-`. The two minutes before ranked |
| `break` | always minutes | `-` | `-` |

**Aim scenarios:**

- Nyx: `nyx-strafe-tracking`, `nyx-vandal-duel`, `nyx-guardian-duel`, `nyx-crouch-strafer`, `nyx-target-switch`, `nyx-sheriff`.
- Flicks and tracking: `micro`, `micro-sprint`, `wide-wall`, `head-line`, `flick-and-back`, `body-to-body`, `pressure`, `slow-drift`, `crowd`, `bouncers`, `track-and-switch`, `runners`, `first-move`.
- Moving yourself: `opposite-strafe`, `dodge-and-track`, `strafe-stop-tap`.
- Real fights: `peek-and-tap`, `all-around`, `map-peekers`, `spray-control`, `blade-storm`, `find-the-shooter`, `hold-the-corner`, `spray-transfer`, `gun-timing`, `fast-movers`, `high-and-low`, `behind-you`.
- Operator: `your-gap`, `doorway`, `real-or-bait`, `long-line`, `op-peek`, `quick-scope`, `op-duel`, `shoot-and-leave`, `shoot-and-swap`, `shot-dash-shot`, `new-angle`, `five-bullets`.

**Aim sets:** `set` (the short one), `control`, `dynamic`, `main`, `static`, `movement`, `oping`.

**Training modes**, all written as map, `#` and the mode:

- `angle-trainer`, `duels`, `post-plant`, `quickfire`, `repeek`, `retake`, `blitz`, `defender`, `waves`, `clutch`, `entry`, `trade`, `pistol`, `eliminate-100`, `gun-ladder`.
- `beat-operator`, `first-kill`, `blade-storm-round`, `eco-round`.
- `sound`, `think`, `one-try`, `kit-rounds`, `flash-turn`, `quick-look`, `updraft`, `walls`.

Lessons: `slice`, `jiggle`, `shoulder`, `wide`, `repeek`, `stop`, `isolate`, `jett-dash-in`, `jett-peek-dash-out`, `jett-smoke-peek`, `jett-updraft`, `strafers`, `op-hold`, `op-dash`.

---

## 6. Results: `results\YYYY-MM.jsonl`

JSON Lines: one object per line. **Lines are only added, never changed or removed.** A new file starts each month.

- Every object is flat: only text, numbers, `true`, `false` and `null`. No lists, no objects inside.
- `null` means it did not apply or could not be measured. It never means 0.
- Reading while the Trainer runs: a last line without `\n` is not finished yet. Read it the next time.
- Keys and kinds can be added later. Skip the ones you do not know.

### In every line

| Key | What |
| --- | --- |
| `v` | 1 |
| `kind` | `round`, `fight`, `angle`, `game`, `aim`, `spot`, `answer` or `ready` |
| `time` | when it ended, with the time zone: `2027-01-02T21:14:05+02:00` |
| `run` | id of this visit: the same in every line until I leave the drill, route, lesson or situation |
| `session` | file of the training session, or `null` |
| `map` | see Maps. `null` in the aim scenarios that are in an empty room |
| `mode` | `drill`, `route`, `lesson`, `situation`, `deathmatch`, `aim`, `training`, `spots`, `hold` or `ready` |
| `source` | file name of the drill or route, id of the lesson, `a7f3c21e.match#S1`, `free` or `team` for a deathmatch, id of the aim scenario or of the training mode, `my-scenario.scenario` for one I made, `Ascent.spots#s1` or `Ascent.holds#h1` |
| `round` | number in this run, from 1. In a deathmatch it counts my lives |
| `retry` | `true` when it was a retry. **Leave these out of every average** |
| `rank` | rank of the bots, or `null` |
| `habits` | `true` when the bots used the habits file |
| `weapon` | the one in my hands |
| `ammo` | `match`, `reserve` (never runs out, but I reload) or `magazine` (never reload) |
| `abilities` | `match`, `unlimited` or `off` |
| `burst_limit` | most bullets in one burst, when that limit was on, or `null` |
| `stop_trainer` | `lock`, `show`, `test` or `null` when it was off |
| `weekly` | the week, such as `2026-W53`, when this was part of the weekly test, or `null`. The test is the same 20 fights each week, so compare it only with itself |
| `plan` | name of the plan of the day it was part of, or `null` |
| `help` | `learn` when the guides could show, `play` or `test` when they could not |
| `game_speed` | 100 is real speed. 50 is half speed. **Leave everything below 100 out of every average** |
| `agent` | who I played, such as `Jett` |

Compare like with like: results with unlimited abilities, a magazine that never empties the stop trainer on `lock` or `show`, or `help` on `learn` do not belong in the same average as the rest.

### `round`

```json
{"v":1,"kind":"round","time":"2027-01-02T21:14:05+02:00","run":"k3v9","session":null,"map":"Ascent","mode":"drill","source":"a-site-retake.drill","round":4,"retry":false,"rank":"Platinum","habits":true,"weapon":"Vandal","ammo":"reserve","abilities":"match","burst_limit":null,"stop_trainer":null,"weekly":null,"plan":null,"help":"play","game_speed":100,"agent":"Jett","result":"lost","ended":"died","seconds":18.4,"bots":5,"kills":2,"fights":3,"job":null,"job_done":null,"mistake":"open_to_two"}
```

| Key | What |
| --- | --- |
| `result` | `won` or `lost` |
| `ended` | `cleared`, `died`, `time`, `defused`, `exploded`, `decided`, `walked`, or `left` when I got away from a place alive, after a kill or a shot |
| `seconds`, `bots`, `kills`, `fights` | numbers of the round |
| `job` | in `kit-rounds`: what I had to do, `smoke_after_kill`, `smoke_then_dash`, `dash_out`, `updraft_peek` or `smoke_to_leave`. Otherwise `null` |
| `job_done` | whether I did it, or `null` |
| `mistake` | the most common one of the round: `too_high`, `too_low`, `wide_of_it`, `shot_moving`, `clicked_early`, `slow_first_bullet`, `open_to_two`, `did_not_clear`, `same_peek_twice`, `skipped_angle`, `reloading`, `crouching`, `dash_unused`, or `null` |

### `fight`

```json
{"v":1,"kind":"fight","time":"2027-01-02T21:13:58+02:00","run":"k3v9","session":null,"map":"Ascent","mode":"drill","source":"a-site-retake.drill","round":4,"retry":false,"rank":"Platinum","habits":true,"weapon":"Vandal","ammo":"reserve","abilities":"match","burst_limit":null,"stop_trainer":null,"weekly":null,"plan":null,"help":"play","game_speed":100,"agent":"Jett","fight":2,"enemy_x":6503.6,"enemy_y":-7342.2,"enemy_z":501.0,"enemy_crouched":false,"my_x":5210.4,"my_y":-5120.3,"my_z":401.0,"callout":null,"distance_m":25.7,"height_deg":-1.3,"side_deg":3.8,"height_cm":-58.3,"first_bullet_ms":412,"bullets":6,"moving_bullets":4,"moving":true,"speed":412,"stop_ms":-95,"strafe":"right","aim_off_deg":2.6,"aim_speed":140,"click":"early","result":"lost","open_to":2,"did_not_clear":false,"same_peek_twice":false,"one_at_a_time":false,"peek":"wide","angles_open":2,"seen_before_shot_ms":390,"stopped":false,"back_to_cover":false,"dash_ready":true,"enemy_weapon":"Phantom","he_saw_first_ms":120,"body_shown":64,"crouched":false,"crouch_cost":false,"reload_bullets_left":null,"through":null}
```

| Key | What |
| --- | --- |
| `fight` | number in the round, from 1 |
| `enemy_x` ... `my_z` | places of both when the enemy first came into view, **feet** |
| `enemy_crouched` | whether he was crouched at that moment |
| `distance_m` | from my eyes to the middle of his head, in metres |
| `callout` | name of the place, when the file said one |
| `height_deg`, `side_deg` | from his head to my crosshair when he first came into view. Above the head and right of it are positive |
| `height_cm` | the same height, in cm at his distance |
| `first_bullet_ms` | from when he came into view to my first bullet. `null` if I never shot |
| `bullets` | how many I shot |
| `moving_bullets` | how many of them while too fast to be accurate |
| `moving` | whether I was too fast at my first bullet for this weapon to be accurate. For the Vandal that is over 148 cm per second |
| `speed` | my speed at the first bullet, in cm per second |
| `stop_ms` | my first bullet next to the moment I became accurate: -80 is 80 ms too early, 120 is 120 ms after it. `null` if I was already standing |
| `strafe` | which way I was going before it: `left`, `right`, `other` or `null` |
| `aim_off_deg` | how far my crosshair was from his head at the first bullet |
| `aim_speed` | how fast it was still turning then, in degrees per second |
| `click` | `early` when I shot before my crosshair arrived: it was off his head, and still moving towards it faster than 20 degrees per second. Otherwise `settled`. `null` if I never shot |
| `result` | `won`, `lost` or `broke_off` |
| `open_to` | how many enemies had a clear line to me when I was first hit, or at the worst moment if I never was |
| `did_not_clear` | killed from a place I had walked into view of and never aimed within 10 degrees of |
| `same_peek_twice` | the same angle again within 5 seconds of shooting from it, without moving 1 m |
| `one_at_a_time` | a good one: two or more were near, and I was only ever open to one |
| `peek` | `slice`, `jiggle`, `shoulder`, `wide`, `dash`, `updraft`, `held` (he came to me) or `none` |
| `angles_open` | places where somebody could stand that came into view at the same moment |
| `seen_before_shot_ms` | how long he could see me before I shot |
| `stopped` | whether I had stopped at my first bullet |
| `back_to_cover` | whether I was out of sight within 1 second of the end of the fight or of my last bullet |
| `dash_ready` | in a fight I lost: whether my dash was still unused. `null` without abilities |
| `enemy_weapon` | what he had in his hands |
| `he_saw_first_ms` | how long he could see me before I could see him. Below 0: I could see him first |
| `body_shown` | how much of my body he could see when I shot my first bullet, or when I died without shooting: 0 to 100 |
| `crouched` | whether I was crouched at my first bullet. `null` if I never shot |
| `crouch_cost` | `true` when I lost because of it: the bullet that killed me hit my head while I was crouched, and would have missed the head of somebody standing |
| `reload_bullets_left` | when I died while reloading: how many bullets were still in the magazine. Otherwise `null` |
| `through` | what my last bullet that hit him went through: `wall`, `smoke` or `null` |

In a deathmatch there is one of these for each fight, and no `round` lines.

### `angle`

```json
{"v":1,"kind":"angle","time":"2027-01-02T21:20:11+02:00","run":"k4a1","session":null,"map":"Ascent","mode":"route","source":"a-main-to-site.route","round":1,"retry":false,"rank":"Platinum","habits":false,"weapon":"Vandal","ammo":"reserve","abilities":"match","burst_limit":null,"stop_trainer":null,"weekly":null,"plan":null,"help":"play","game_speed":100,"agent":"Jett","angle":"a1","level":"fade","enemy_x":6503.6,"enemy_y":-7342.2,"enemy_z":501.0,"callout":"A Generator","distance_m":34.0,"height_deg":0.2,"side_deg":1.4,"height_cm":11.9,"aimed":"before","ms_late":null,"bot_there":false,"good":true,"peek":"slice","angles_open":1,"seen_before_shot_ms":null,"stopped":null,"back_to_cover":null}
```

| Key | What |
| --- | --- |
| `angle` | id from the route |
| `level` | `learn`, `fade` or `test` |
| `aimed` | `before` I came into view of it, `after`, or `skipped` |
| `ms_late` | with `after`: how long after |
| `bot_there` | whether somebody was there this time |
| `good` | within 15 cm of the height of the head and 5 degrees to the side, before or up to 200 ms after coming into view |

The other keys mean the same as in `fight`.

### `game`

One line at the end of each deathmatch.

```json
{"v":1,"kind":"game","time":"2027-01-02T21:41:30+02:00","run":"k5d2","session":null,"map":"Ascent","mode":"deathmatch","source":"free","round":23,"retry":false,"rank":"Platinum","habits":true,"weapon":"Vandal","ammo":"match","abilities":"off","burst_limit":4,"stop_trainer":"test","weekly":null,"plan":null,"help":"play","game_speed":100,"agent":"Jett","result":"lost","place":3,"kills":34,"deaths":22,"seconds":540.0,"enemies":13,"fights":56,"bullets":402,"moving_bullets":61,"bursts":148,"burst_mean":2.7,"first_bullets_moving":19,"hits_head":41,"hits_body":72,"hits_leg":9,"height_deg":-0.8,"side_deg":4.1,"mistake":"too_low"}
```

| Key | What |
| --- | --- |
| `result` | `won`, `lost` or `left` |
| `place` | my place in a free for all, or `null` with teams |
| `kills`, `deaths`, `seconds`, `enemies`, `fights` | numbers of the whole game |
| `bullets`, `moving_bullets` | shot, and shot while too fast to be accurate |
| `bursts`, `burst_mean` | how many, and bullets in each one on average. Less than 200 ms apart is one burst |
| `first_bullets_moving` | bursts whose first bullet was shot while too fast |
| `hits_head`, `hits_body`, `hits_leg` | bullets that hit |
| `height_deg` | middle value of the same key in the fights: below 0 is too low |
| `side_deg` | middle value of how far to the side, whichever side it was |
| `mistake` | the most common one, as in `round` |

### `aim`

One line for each run of an aim scenario. There are no `round` or `fight` lines for these.

```json
{"v":1,"kind":"aim","time":"2027-01-02T22:03:10+02:00","run":"k6f7","session":null,"map":null,"mode":"aim","source":"nyx-vandal-duel","round":1,"retry":false,"rank":"Immortal","habits":false,"weapon":"Vandal","ammo":"magazine","abilities":"off","burst_limit":null,"stop_trainer":null,"weekly":null,"plan":null,"help":"play","game_speed":100,"agent":"Jett","strafes":"real","shoots_back":false,"finished":true,"seconds":45.0,"score":2480,"bullets":96,"moving_bullets":14,"first_bullets":48,"first_bullets_moving":9,"clicked_early":12,"hits_head":21,"hits_body":33,"hits_leg":4,"kills":null,"deaths":null,"on_target_ms":null,"aim_level":3,"guard":2,"reaction_ms":null,"shot_early":null,"shot_late":null,"shot_scoping":null,"edge_cm":null}
```

| Key | What |
| --- | --- |
| `rank` | rank whose strafes the enemy used, or `null` |
| `strafes` | `real` from `strafes.paths`, or `own` when that file had too few fights |
| `shoots_back` | whether I had ticked that he shoots. Compare only runs with the same value |
| `finished` | `false` when I left before the end. Leave those out of every average |
| `score` | points of the Trainer. Compare only within the same scenario, never with KovaaK's |
| `first_bullets`, `first_bullets_moving` | bursts, and how many of them started while I was too fast |
| `clicked_early` | how many first bullets were `early`, as in `fight` |
| `kills`, `deaths` | `null` in a scenario where nobody can die |
| `on_target_ms` | only in scenarios where I stay on him, such as `nyx-strafe-tracking`: how long I was on him |
| `aim_level` | 1 to 5. Compare only within the same level |
| `guard` | how many times the screen went black because I clicked without aiming, or `null` when that was off |
| `reaction_ms` | middle value of the time from when he showed to my click, or `null` when it does not apply |
| `shot_early`, `shot_late`, `shot_scoping` | only with the Operator: shots before he was in the crosshair, after he had passed it, and before the scope was open |
| `edge_cm` | only with the Operator: how far from the edge I aimed, middle value |

### `spot`

One line each time I try a spot from a `.spots` file.

```json
{"v":1,"kind":"spot","time":"2027-01-02T22:20:41+02:00","run":"k7b3","session":null,"map":"Ascent","mode":"spots","source":"Ascent.spots#s1","round":1,"retry":false,"rank":null,"habits":false,"weapon":"Vandal","ammo":"match","abilities":"unlimited","burst_limit":null,"stop_trainer":null,"weekly":null,"plan":null,"help":"play","game_speed":100,"agent":"Jett","level":"fade","did":"smoke_dash","land_off_cm":64.0,"smoke_off_cm":110.0,"open_to_places":1,"smoke_blocks":3,"smoke_leaves_open":1,"smoke_left_ms":900,"first_side_ms":410,"second_side_ms":980,"good":true}
```

| Key | What |
| --- | --- |
| `level` | `learn`, `fade` or `test` |
| `did` | `dash`, `smoke` or `smoke_dash` |
| `land_off_cm`, `smoke_off_cm` | how far my dash and my smoke landed from where the spot wants them |
| `open_to_places` | places where somebody could stand and see me where I landed |
| `smoke_blocks`, `smoke_leaves_open` | of the places that could see my path, how many the smoke hid and how many it did not |
| `smoke_left_ms` | how long the smoke still lasted when I crossed |
| `first_side_ms`, `second_side_ms` | how long after landing I aimed at the first and the second place to clear |
| `good` | landed within 150 cm, smoke within 150 cm, and the first place cleared within 600 ms |

What was not part of the try is `null`.

### `answer`

One line for each question of `think`, `quick-look` and `sound`.

```json
{"v":1,"kind":"answer","time":"2027-01-02T22:31:07+02:00","run":"k8c4","session":null,"map":"Ascent","mode":"training","source":"think","round":2,"retry":false,"rank":"Platinum","habits":true,"weapon":"Vandal","ammo":"match","abilities":"match","burst_limit":null,"stop_trainer":null,"weekly":null,"plan":null,"help":"play","game_speed":100,"agent":"Jett","asked":"alive","right":true,"answer_ms":1840,"height_deg":-2.6,"off_deg":null,"off_cm":null,"there":null,"found":null}
```

| Key | What |
| --- | --- |
| `asked` | `alive`, `time` or `last_seen` in `think`, `who_where` in `quick-look`, `where` in `sound` |
| `right` | whether the answer was right |
| `answer_ms` | how long I took |
| `height_deg` | only in `think`: middle value of how far my crosshair was from head height while I was thinking. Below 0 is too low |
| `off_deg` | only in `sound`: from my crosshair to where his head came out |
| `off_cm` | only in `quick-look`: how far my marks were from where they stood, on average |
| `there`, `found` | only in `quick-look`: how many enemies there were, and how many I marked within 3 m |

### `ready`

One line for each check before ranked.

```json
{"v":1,"kind":"ready","time":"2027-01-02T22:40:12+02:00","run":"k9d8","session":null,"map":"Ascent","mode":"ready","source":"ready","round":1,"retry":false,"rank":"Platinum","habits":true,"weapon":"Vandal","ammo":"match","abilities":"off","burst_limit":null,"stop_trainer":null,"weekly":null,"plan":null,"help":"test","game_speed":100,"agent":"Jett","verdict":"play","checks_before":14,"first_bullet_ms":388,"height_deg":-0.4,"side_deg":2.9,"first_bullets":20,"first_bullets_moving":3,"good_minutes":75}
```

| Key | What |
| --- | --- |
| `verdict` | `play`, `warm_up` or `later`. `null` for the first 5 checks, because there is no normal yet |
| `checks_before` | how many earlier checks it was compared with |
| `first_bullet_ms`, `height_deg`, `side_deg` | middle values of this check, the same meaning as in `game` |
| `first_bullets`, `first_bullets_moving` | as in `aim` |
| `good_minutes` | after how many minutes of training on one day my shots usually get worse, or `null` when that is not known yet |

---

## 7. What is new in `.drill` files

Old files load exactly as before. All of these lines are optional, and so are `goal`, `todo` and `avoid` from part 1. The original ValEngine skips all of them and still opens the drill.

| Line | Where | Values |
| --- | --- | --- |
| `still 1` | top | bots stay at their marks |
| `rank 4` | top | rank of the bots of this drill, 0 Iron to 8 Radiant. Without it: the general setting |
| `ladder 1` | top | up a rank after winning 8 of 10 rounds, down after losing 8 of 10 |
| `weak 1` | top | places I do badly at come back more often |
| `also x y z yaw` | top | one more place to start from. Feet, and yaw in radians, like `start`. Up to 8 |
| `often 20` | after a `spot` | how often that place has a bot next to the others, 1 to 100 |
| `utility kind x y z from vary lasts spot` | top | kind is `smoke` `flash` `recon` `molly` or `slow`. Place where it works, on the floor. Seconds into the round, how many seconds more or less, and how long it lasts. `spot` is the place in the list of spots, from 0, of the bot that uses it, or `-` |

A drill made by Sightline needs at least: `drill 1`, `title`, `map`, `site`, `seconds`, `fill`, `start` and one `spot` for each place.

```text
drill 1
title You keep dying here
goal Clear this place without being open to two angles at once
todo Clear the near side first
todo Stop before you shoot
avoid Opening both sides with one step
map Ascent
site A
seconds 60
fill 40 70
rank 4
weak 1
start 4405.152 -4666.726 401.000 -1.161
also 4700.000 -4900.000 401.000 -0.900
utility flash 5210.000 -5120.000 401.000 6 3 1.5 0
spot 6503.598 -7342.183 501.000 2.106 13 0 0
often 6
spot 3526.050 -5721.311 401.000 2.108 13 1 0
```

`spot x y z yaw weapon crouched way`: feet, yaw in **radians**, weapon by number, 1 if crouched, and how it comes out (0 runs, 1 walks, 2 jumps, 3 crouches). `site` is `A`, `B`, `C`, `Mid` or empty. At most 60 spots.

---

## 8. Starting the Trainer from Sightline

Always through `Trainer\ValEngine.exe`, never the one in `play`.

| Command | What it opens |
| --- | --- |
| `ValEngine.exe --open match a7f3c21e.match 12 51000` | the viewer, at round 12 and that time. Both are optional |
| `ValEngine.exe --open situation a7f3c21e.match#S1` | straight into playing it |
| `ValEngine.exe --open drill a-site-retake.drill` | the drill |
| `ValEngine.exe --open route a-main-to-site.route` | the route |
| `ValEngine.exe --open lesson slice` | the lesson |
| `ValEngine.exe --open session tuesday.session` | the session |
| `ValEngine.exe --open deathmatch Ascent free` | a deathmatch there, `free` or `team` |
| `ValEngine.exe --open aim nyx-vandal-duel` | that aim scenario, or a set, such as `set` or `oping` |
| `ValEngine.exe --open training Ascent retake` | that training mode on that map |
| `ValEngine.exe --open spots Ascent.spots#s1` | that spot, or all of them without `#s1` |
| `ValEngine.exe --open hold Ascent.holds#h1` | that place to hold, or all of them without `#h1` |
| `ValEngine.exe --open weekly` | the weekly test |
| `ValEngine.exe --open today 60` | makes the plan of the day for 60 minutes and starts it. `today` alone opens the page, and `today 60 ranked` ends with an easy warm-up |
| `ValEngine.exe --open ready` | the two minutes before ranked |
| `ValEngine.exe --open situation a7f3c21e.match#at-12-51000` | the fight at that round and time, from my place. Nothing has to be marked in the match |
| `ValEngine.exe --open training Ascent at preaim 5210 -5120 401 118 attack` | preaims the places around this one: feet, then the yaw and my side, which can be left out |
| `ValEngine.exe --open training Ascent at hold 6503 -7342 501 120 defense` | holds this place |
| `ValEngine.exe --open training Ascent weak route attack 5210 -5120` | a route through the angles I died to near there. `weak hold defense x y` is the same with the places I held and died |
| `ValEngine.exe --open training Ascent preaim c-main` | preaims one way into a site, at the level I have there. Without the last word, the one that needs it most |
| `ValEngine.exe --open page need` | opens a page: `today`, `need`, `preaim`, `aim`, `jett`, `maps`, `modes`, `matches`, `progress`, `lessons` or `files` |
| `ValEngine.exe --open do skip` | while something is played: `skip`, `stop`, `pause`, `go`, `again`, `continue` or `menu` |
| `ValEngine.exe --open set help play` | a setting: `help learn`, `play` or `test`, `level auto`, `learn`, `fade` or `test`, `rank Immortal`, `speed 50` to `100`, `stop off`, `lock`, `show`, `test` or `auto` |
| `ValEngine.exe --check a7f3c21e.match` | no window: writes `shared\check.txt`, with every problem found and its line |
| `ValEngine.exe --sight a7f3c21e.match` | no window: writes `matches\a7f3c21e.sight` |

Only the name of the file, never a path: each kind is looked for in its own folder.

It ends with 0 when it opened, 2 when the file is missing or wrong, 3 when VALORANT is running, and 4 when that map was never read from the game. When the Trainer is already open, the open one goes there.

### `shared\now.txt`, what goes on right now

Written when something changes, at most twice a second, and always whole (rule 6).

```text
now 1
state training
map Ascent
title Duels
order training Ascent duels
mode training
source duels
round 4
score 3 1
last lost 4 shot_moving You shot while moving
plan 3 9 on Duels on Ascent
left 212 seconds
end
```

| Line | Values |
| --- | --- |
| `state` | `menu`, `walking`, `training`, `paused`, `watching` a match, or `closed` |
| `map`, `title`, `mode`, `source` | the same as in the results |
| `order` | what opened it, so that it can be asked for again |
| `round`, `score` | the round that is being played, and how many were won and lost |
| `last` | `won` or `lost`, how many rounds ended so far, the mistake (`-` for none) and the mistake in words |
| `points` | in an aim scenario |
| `plan` | which part of the plan of the day, of how many, `on` or `waits`, and its name |
| `left` | of this part: `212 seconds`, or `4 rounds` |

A line that does not apply is left out. When the program was closed by force the file stays as it was, so look at its date too: after 10 minutes without a change, ask Windows whether `ValEngine.exe` is open.

### From the Trainer to Sightline

`shared\sightline.txt` has one line, written by Sightline each time it opens: the whole path of `Sightline.exe`. Without that file the Trainer looks in the folder around its own. When it finds it, it has a button SEE IT IN SIGHTLINE, which runs `Sightline.exe --open match a7f3c21e 12 51000`: that match, that round and that time.

### `shared\trainer.txt`, written each time the Trainer opens

```text
trainer 1
version 2.00.01.6051900
reads match 1
reads habits 1
reads strafes 1
reads route 1
reads spots 1
reads holds 1
reads session 1
reads progress 1
reads places 1
writes results 1
head 155.0 115.0
eyes 175.0 135.0
body 196.0 156.0
limit Vandal 148
limit Phantom 148
need habits Immortal 120 300
need strafes Immortal 12 50
need holds Ascent 4 6
map Ascent
map Triad
end 2
```

`head` is the height of the middle of the head above the feet, standing and then crouched, measured from the model of the game on this PC. The numbers above are only the fallback of the program. **Sightline should take its head height from here**, for Angle Walk too, so that both teach the same height.

- `limit` has one line for each gun: the speed in cm per second above which its first bullet is no longer accurate, measured with the real numbers of the game. Use it for `moving` in part 12. Until the Trainer has run once, use 148 for the Vandal and the Phantom, and leave the other guns out.
- `need` says what the Trainer is still waiting for: the file, for which rank or map, how many it has, and how many it wants. Show it if you like, such as "120 of 300 Immortal fights". `end` counts only the `map` lines.

---

## 9. What to write, and what not

- Every match I play becomes a `.match` file, and the ones I download from better players too. In those the Trainer finds no "me": they count for the habits, the strafes, the spots, the attack routes, the places to hold, the `first` lines of part 13 and the `players` blocks of part 12, and never for anything about me.
- The Trainer works out by itself, from the `.match` files, where I die on each map, side and place, and shows it in WHAT I NEED. What another program writes comes next to it, with its reason.
- What a program made, only that program changes: a file whose `source` is `me` or `guide` is mine.

---

## 10. Dash and smoke spots: `spots\<map>.spots`

Where a Jett dashes and smokes. Ideas from guides, what good Jetts did in real matches, and places I saved.

```text
spots 1
map Ascent
spot s1
title Through the middle of B
side attack
source sightline
from B Main
to B Site
why You land behind the boxes, and only one place can see you
goal Get onto the site without crossing the open middle
todo Press E first, so the dash is ready
todo Throw the smoke and dash into it in one move
avoid Standing still between the smoke and the dash
smoke 5210.4 -5120.3 501.0
dash 5311.0 -5177.3 501.0
updraft 0
stand 4405.2 -4666.7 501.0 -29.40 2.10
clear 5900.0 -5200.0 501.0
clear 5300.0 -6100.0 501.0
end 1
```

The numbers above are made up, to show the shape.

| Line | Values |
| --- | --- |
| `spot` | id: letters and digits. **It never changes once it was used**, because the results count by it |
| `side` | `attack` or `defense` |
| `source` | `sightline`, `me`, or `guide` and the address of its page |
| `from`, `to` | names of the places, as the game calls them |
| `title`, `why` | text until the end of the line. One line each |
| `stand` | where I stand, feet, then yaw and pitch of the view when it starts, in degrees |
| `smoke` | the middle of the smoke where it lands. None, one or two of these, in order |
| `dash` | where the dash ends, feet |
| `updraft` | 1 when an updraft comes before the dash |
| `clear` | feet of whoever could stand there. Up to 5, in the order to look |

- A line that is not known is left out. A guide only has `from` and `to`, and the Trainer works out the rest.
- From a real match, Sightline writes a spot when a Jett dashed, or smoked and dashed within 3 seconds, and was still alive 3 seconds later. Spots less than 2 m apart, with landings less than 2 m apart, are the same one: keep the one that was used most.
- At most 60 spots in a file. `end` has how many.
- **Both programs write these files.** Sightline only adds spots and only changes its own. It never touches one whose source is `me` or `guide`.

---

## 11. Places to hold: `holds\<map>.holds`

Where to stand on defense, and after a plant on attack.

```text
holds 1
map Ascent
hold h1
title Generator, close to the wall
side defense
site A
source sightline
stand 6503.6 -7342.2 501.0 120.00 0.00
crouched 0
gun any
watch 5210.4 -5120.3 501.0
watch 5900.0 -5200.0 501.0
leave 6900.0 -8100.0 501.0
dash 1
used 21 6 9
ended 8 5 8
mine 12 3 7
why Only one way in can see you, and your dash takes you behind the wall
end 1
```

The numbers above are made up, to show the shape.

| Line | Values |
| --- | --- |
| `hold` | id: letters and digits. **It never changes once it was used**, because the results count by it |
| `side` | `defense`, or `attack` for a place after the plant |
| `source` | `sightline`, `me`, or `guide` and the address of its page |
| `stand` | where he stood, feet, then yaw and pitch of his view, in degrees |
| `crouched` | 1 when he was crouched most of the time |
| `gun` | `Operator` when it was mostly held with one, otherwise `any` |
| `watch` | feet of where enemies came into view from there. Up to 5, the most common first |
| `leave` | where he was 3 seconds after he left, feet. The most common one |
| `dash` | 1 when he mostly left with a dash |
| `used` | how many times it was held, by how many different players, and how many of those times by a Jett |
| `ended` | of those times: he got the first kill, he died first, neither. The three add up to the first number of `used` |
| `mine` | how many times **I** held it, how many times I got the first kill there, and how many times I died first. Left out when I never did |
| `title`, `why` | text until the end of the line. One line each |

**When somebody holds a place:** he stayed within 1.5 m for at least 3 seconds, on the ground, with nobody in sight, after the barriers dropped and before the plant. For `side attack` it is after the plant. It ends when he shoots, is hit, or walks away.

- Two places are the same one when they are less than 1.5 m apart and the views less than 45 degrees apart.
- Everything except `mine` comes from **Immortal and Radiant players**. My teammates and enemies at my own rank do not count.
- **Places I hold that good players do not** go in too, with `used 0 0 0`, `ended 0 0 0` and my own numbers, when I held them at least 5 times.
- `why` says what good players did there. Never call a place good or bad because of `ended` when it was held fewer than 20 times.
- The Trainer adds the places of professional matches itself, and works out from the real map how many places can see each one. Sightline does not have to.
- At most 60 in a file. `end` has how many. The same rule as for spots: Sightline only adds and only changes its own.

---

## 12. Progress: `progress\real.progress`

My real numbers, week by week, and the same numbers of better players. The Trainer puts them next to what I do in here, so I see whether the training carries over. It also takes my main habit from here for the plan of the day.

```text
progress 1
date 2027-01-02
habit shot_moving Stop before the first bullet
me 2026-W52 competitive 9 184
share moving 61 166
share same_peek_twice 22 184
share dash_unused 31 88
middle height_deg -1.9 166
middle side_deg 4.2 166
middle first_bullet_ms 455 166
me 2026-W53 competitive 7 142
share moving 41 130
middle height_deg -1.4 130
players Immortal Jett 14 402
share moving 38 377
middle height_deg -0.3 377
end 3
```

The numbers above are made up, to show the shape.

| Line | Values |
| --- | --- |
| `habit` | the one I work on now, then the same in words until the end of the line. Write `-` for the first one when none of them fits |
| `me` | week, mode, how many matches, how many fights. One block for each week and mode, the newest 12 weeks |
| `players` | rank, `Jett` or `all`, how many matches, how many fights. Only from matches of part 9, number 5 |
| `share` | name, how many times it happened, out of how many. It belongs to the block above it |
| `middle` | name, the middle value (median), out of how many. It belongs to the block above it |

- `mode` is `competitive`, `unrated`, `swiftplay` or `deathmatch`. Never put two together.
- `habit` is one of: `shot_moving`, `clicked_early`, `too_low`, `too_high`, `wide_of_it`, `slow_first_bullet`, `open_to_two`, `did_not_clear`, `same_peek_twice`, `skipped_angle`, `dash_unused`, `reloading`, `crouching`, `long_spray`, `stood_too_long`.
- Leave out what cannot be measured. **Never write a guess and never write 0 for it.**
- `end` has the number of `me` and `players` blocks.

The names mean exactly the same as in part 6, so the two can be compared:

| Name | Counted out of |
| --- | --- |
| `moving`, `crouched` | fights in which I shot |
| `clicked_early` | fights in which I shot. Only from replays with at least 60 samples a second |
| `open_to_two`, `same_peek_twice` | all fights. `open_to_two` needs the `.sight` file of that match |
| `did_not_clear`, `dash_unused` | deaths |
| `headshot` | bullets that hit, and how many of them were on the head |
| `height_deg`, `side_deg`, `first_bullet_ms`, `seen_before_shot_ms`, `distance_m` | fights in which I shot. For `side_deg` the side does not matter |

---

## 13. Places: `places\<map>.places`

Where I win and where I die, for a map in colours, and where good players get the first kill of a round, so that I can practise exactly those fights.

```text
places 1
map Ascent
date 2027-01-02
fight 2026-12-28 competitive attack 31200 lost Vandal 4405.2 -4666.7 401.0 6503.6 -7342.2 501.0
fight 2026-12-28 competitive defense 18400 won Operator 6503.6 -7342.2 501.0 5210.4 -5120.3 401.0
first Jett defense 9800 Operator 7100.0 -8300.0 501.0 6503.6 -7342.2 501.0 5210.4 -5120.3 401.0 1
end 3
```

The numbers above are made up, to show the shape.

| Line | Values |
| --- | --- |
| `fight` | day, mode, my side, ms since the barriers dropped, `won` or `lost`, my weapon, my feet, his feet |
| `first` | agent who got the first kill, his side, ms since the barriers dropped, his weapon, his feet when the barriers dropped, his feet at the kill, feet of who died, 1 if he dashed away within 3 seconds after it |

- `fight`: only mine, and only fights in five against five that ended with one of us dead. Both places at the moment of the kill. The newest 1,500 of each map.
- `first`: only from Immortal and Radiant matches, and only kills in the first 30 seconds of a round. Both teams count. At most 1,500 for each map.
- Somebody in the air: take the last moment on the ground.
- `end` has the number of `fight` and `first` lines.
