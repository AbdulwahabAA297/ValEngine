# Drill pack

201 drills for 11 maps. Copy the `.drill` files into `drills/`, next to `data/`: each map lists its own.

| Name | What it trains |
| --- | --- |
| Pre-aim from ... | clearing a site or mid: 12 to 15 bots a round, drawn from up to 60 places defenders held |
| Rare corners from ... | the same, with the next places, less used |
| Retake 1v3, 1v4 | the spike is down and the bots are where attackers stayed after a plant |
| Aim - ... | microflicks, a target crossing, switching between targets, and stopping to shoot |

The places come from the positions of players in official matches of 2023 and 2024 (VCT International, Game Changers and Challengers, from the data Riot publishes),
16 to 38 matches a map, grouped so that each mark is a place used by several of them. They are only coordinates: nothing here is read from
the files of the game. A map that changed since then may have places nobody uses anymore. Corrode and Summit are not in those matches.

Files are named after the map in the game: Bonsai is Split, Canyon Fracture, Duality Bind, Foxtrot Breeze, Infinity Abyss, Jam Lotus,
Juliett Sunset, Pitt Pearl, Port Icebox and Triad Haven.

The line `still 1` keeps the bots at their marks. A version of ValEngine that does not know it ignores it, and they move as usual.
