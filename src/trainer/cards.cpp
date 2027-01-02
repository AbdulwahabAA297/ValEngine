#include "trainer/cards.h"
#include <algorithm>

namespace trainer {

namespace {
    struct Row { const char *id, *title, *todo, *avoid; };
    constexpr Row kRows[]{
    {"stop", "Stop trainer", "Strafe until a target shows. Let go of the key, wait one beat, fire one burst, strafe again. Click when the bar is green", "Clicking the moment you let go. You need another 0.13 seconds"},
    {"strafers", "Strafing duel", "Strafe too. When he stops or turns, stop yourself and shoot his head", "Chasing him with the mouse while you're both running"},
    {"op-hold", "Operator holds", "Scope in, stand still, and aim at chest height about 1 m past the edge. Shoot when he swings, then dash out at once, hit or miss", "Staying to see if it hit"},
    {"warm-up", "Warm-up", "Start slowly and stop before every shot. The score doesn't matter here", "Tiring yourself out before ranked"},
    {"weekly", "Weekly test", "Play it like a ranked round. No guides and no retries", "Playing it half asleep. It only means something if you try"},
    {"route", "Preaim route", "Walk along the line. Before an angle opens, put the crosshair on the marker, at the height of the line. Then step out", "Stepping out first and aiming after"},
    {"lesson", "Lessons", "Watch the bot do it, then do the same. Take the test when it feels easy", "Going to the test after one good try"},
    {"jett-dash-in", "Dash in", "Choose the side you'll clear first. Dash, and have the crosshair there as you land. Then clear the other side", "Landing with your crosshair on nothing"},
    {"jett-smoke-peek", "Smoke, then dash", "Press E so the dash is ready. Throw the smoke and dash into it in one move. It hides you for about 2.5 seconds", "Standing still between the smoke and the dash"},
    {"jett-smoke-kill", "Smoke after a kill", "Smoke yourself right after the kill, then leave or change place before it's gone", "Peeking again from the same place"},
    {"jett-peek-dash-out", "Peek, shoot, dash back", "Press E first. Peek, stop, shoot, and dash back, hit or miss", "Keeping the dash until you've already been hit"},
    {"jett-updraft", "Updraft, then dash", "Look at the place where you want to land before you go up. Updraft, then dash to it", "Looking for a place while you're in the air"},
    {"hold", "Places to hold", "Stand in the marked place and watch the red angles. Get a kill or a shot, then leave along the line on the floor", "Staying for a second kill"},
    {"attack-route", "Attack routes", "Follow the line from the barrier and clear each angle in order. Smoke and dash where it's marked, plant, then go to the last place", "Running past an angle because nobody was there last time"},
    {"sound", "Sound trainer", "Stand still and listen. Put the crosshair where he'll come out, at head height, before you see him", "Moving. Your own steps cover his"},
    {"nyx-strafe-tracking", "Nyx Strafe Tracking", "Hold fire and keep the crosshair on his upper body. Keep strafing yourself. React when he turns", "Guessing when he'll turn"},
    {"nyx-vandal-duel", "Nyx Vandal Duel", "Strafe, stop, two bullets at the head, strafe again", "Firing while you're still sliding to a stop"},
    {"nyx-guardian-duel", "Nyx Guardian Duel", "Strafe, stop, one bullet at the head, strafe again", "Shooting again before the gun has settled"},
    {"nyx-crouch-strafer", "Nyx Crouch Strafer", "Only heads count. Follow his head down when he crouches, and tap once at a time", "Rushing. Every miss lowers the whole score"},
    {"nyx-target-switch", "Nyx Target Switch", "Two bullets at the first one. Move to the other one while you reload, stop, shoot", "Waiting for the reload before you move the crosshair"},
    {"nyx-sheriff", "Nyx Sheriff", "Turn to the nearest one, stop fully, one bullet at the head. Then the next one", "Turning and shooting in the same moment"},
    {"micro", "Micro", "Move only a little, stop on the head, click once", "Clicking while the crosshair is still moving"},
    {"micro-sprint", "Micro sprint", "Go as fast as you can for 20 seconds, always to the nearest head. A few misses are fine here", "Playing it safe. That's what Micro is for"},
    {"wide-wall", "Wide wall", "One big move to get close, one small one onto the head, then click", "Trying to land it in one move"},
    {"head-line", "Head line", "Move only sideways. Near heads sit a little lower on your screen than far ones", "Looking at the floor or the sky between targets"},
    {"flick-and-back", "Flick and back", "Rest in the middle. Flick to the head, click, come back. Keep the same rhythm", "Waiting on the last head instead of coming back"},
    {"body-to-body", "Body to body", "Stay on him until he's dead, then go straight to the next one", "Leaving one bullet too early"},
    {"pressure", "Pressure", "Kill the closest one first, then the next closest", "Taking the easy one while another reaches you"},
    {"slow-drift", "Slow drift", "Follow the head until your crosshair moves with it. Then click", "Clicking as soon as you get near"},
    {"crowd", "Crowd", "Take the nearest one each time and keep a steady tempo", "Changing your mind halfway"},
    {"bouncers", "Bouncers", "Follow him and click at the top of his jump or right after he turns", "Chasing him when he's at his fastest"},
    {"track-and-switch", "Track and switch", "Stay on one until he's done, then move to the next in one clean move", "Leaving too early and having to come back"},
    {"runners", "Runners", "Hold the crosshair in front of him at head height and click when he gets there", "Following behind him"},
    {"first-move", "First move", "One shot at his head. He runs off, so follow him at once and finish him", "Watching the hit instead of where he goes"},
    {"opposite-strafe", "Opposite strafe", "When he goes left on your screen, you go right. Keep the crosshair on him the whole time", "Strafing the same way as him"},
    {"dodge-and-track", "Dodge and track", "Change side with short strafes so he can't stay on you, and keep your crosshair on him", "Always strafing in the same rhythm"},
    {"strafe-stop-tap", "Strafe, stop, tap", "Strafe to the next target, let go of the key, wait one beat, one bullet", "Shooting before you've stopped"},
    {"peek-and-tap", "Peek and tap", "Crosshair at head height before you peek. Out, stop, one bullet, back in", "Staying out for a second bullet"},
    {"all-around", "All around", "Turn to the nearest one, stop, shoot. If somebody comes with a knife, kill him first", "Staring at one side. Somebody is always behind you"},
    {"map-peekers", "Map peekers", "Aim where the next one can come out, not at the wall. After a kill, go to the next place at once", "Waiting where the last one came out"},
    {"spray-control", "Spray control", "Stand still. Pull down as the bullets climb, and follow him sideways", "Moving while you spray"},
    {"blade-storm", "Blade Storm", "Updraft, then throw one knife at a time at the head while you're in the air", "Throwing all the knives at once from far away"},
    {"find-the-shooter", "Find the shooter", "See who is aiming at you and kill him first. Then the others", "Shooting the first one you notice"},
    {"hold-the-corner", "Hold the corner", "Aim a little off the corner, at head height, and keep your hand still. If nobody comes, don't shoot", "Aiming right at the edge. He's past it before you click"},
    {"spray-transfer", "Spray transfer", "Two stand close together. Kill the first, keep spraying, and pull over to the second", "Moving on before the first one is dead"},
    {"gun-timing", "Gun timing", "Tap or burst, and wait until the ring closes before the next one. Later the ring is gone and you know the rhythm", "Shooting before the gun has settled"},
    {"fast-movers", "Fast movers", "Follow with your arm, and shoot when he lands or stops. That's where he's easiest to hit", "Spraying while he's at full speed"},
    {"high-and-low", "High and low", "Look at what he would stand on, and aim at head height above it before you step out", "Keeping the crosshair at the height of your own floor"},
    {"behind-you", "Behind you", "You hear a step. Turn in one move, stop, and shoot his head", "Turning in many small moves"},
    {"your-gap", "Your gap", "Aim at the mark and click the moment he shows. After each shot it tells you how far off the edge your own place is", "Moving the crosshair after him. Let him come to it"},
    {"doorway", "Doorway", "Aim at the middle of the gap at chest height. Click when he enters it. If he turns back, wait", "Following him with the scope"},
    {"real-or-bait", "Real or bait", "A shoulder isn't a target. Shoot when his whole body comes out", "Shooting at the first thing that moves"},
    {"long-line", "Long line", "Only his head and shoulder show. Put the crosshair just over the box and wait", "Scoping in and out"},
    {"op-peek", "Op peek", "Put the crosshair on the place before you step out. Let go and scope in together, one shot, back behind cover", "Staying out to look for him"},
    {"quick-scope", "Quick scope", "Walk without the scope. When he shows: let go, scope and shoot in one move", "Scoping first and stopping after"},
    {"op-duel", "Op duel", "Show a shoulder so he shoots. Peek right after his shot. He can't shoot again for 1.7 seconds", "Peeking before he has shot"},
    {"shoot-and-leave", "Shoot and leave", "One shot, then dash or step out of sight at once, even if you missed", "Waiting for the next bullet in the open"},
    {"shoot-and-swap", "Shoot and swap", "Shoot the first one. Swap to the pistol right away and finish the second", "Waiting 1.7 seconds for the next Operator bullet"},
    {"shot-dash-shot", "Shot, dash, shot", "Shoot, dash, turn back while you land, scope in and hit the one who follows", "Landing with your back to him"},
    {"new-angle", "New angle", "After each shot, go to one of the other two places before you scope in again", "Shooting twice from the same place"},
    {"five-bullets", "Five bullets", "Five enemies, five bullets, one life. Take only the shots you're sure of", "Rushing because there are five of them"},
    {"angle-trainer", "Angle Trainer", "Clear every angle on the path, the near one before the far one. Crosshair first, then step out", "Opening two angles with one step"},
    {"duels", "Duels", "One enemy is ahead, in a place people really use. Get close, stop, and shoot first", "Running into the fight"},
    {"post-plant", "Post-plant", "The spike is yours and time is on your side. Stay where you can hear it, and peek when somebody starts to defuse", "Looking for a fight you don't need"},
    {"quickfire", "Quickfire", "Stay in your place. After each kill, put the crosshair back where the next one can come from", "Reloading after one kill"},
    {"repeek", "Repeek", "Peek for a moment to see where he is, then go back. Swing again with the crosshair already on him", "Peeking twice in the same way"},
    {"retake", "Retake", "Clear the site from one side to the other. Then hold 4 for 7 seconds to defuse, and watch the clock", "Skipping a corner to reach the spike"},
    {"blitz", "Blitz", "Five of them come fast. Kill the one in front and step back behind cover after every kill", "Standing in the open against all five"},
    {"defender", "Defender", "Watch the main way in, but know the second one. After one or two kills, change place", "Looking at one side only"},
    {"waves", "Waves", "They don't stop coming. Short bursts, and reload only behind cover", "Emptying the whole magazine into one"},
    {"clutch", "Clutch", "Turn it into one fight after another. Stand where only one of them can see you", "Fighting two at the same time"},
    {"entry", "Entry", "Smoke the first angle and dash in. Clear the near side, then the far side, and keep going until the site is yours", "Stopping in the open after the dash"},
    {"trade", "Trade", "Stay right behind your teammate. When he dies, swing at once and kill the one who did it. You have 2 seconds", "Waiting to see what happens"},
    {"pistol", "Pistol round", "Buy what you'd buy in a real match. Aim at the head, and stop before every shot", "Firing fast while you run"},
    {"eliminate-100", "Eliminate 100", "100 kills with taps or two bullets. Stop before each one and keep the same rhythm", "Turning it into spraying"},
    {"gun-ladder", "Gun ladder", "Each kill gives you a new gun. Just have fun", "None. It doesn't count"},
    {"beat-operator", "Beat the Operator", "Don't walk into his angle. Show a shoulder and peek after his shot, smoke him off, or dash past", "Peeking the same angle again after he missed once"},
    {"first-kill", "First kill of the round", "Go to the marked place when the barrier drops. Dash ready, one fight, then back or away", "Staying for a second fight when you're alone"},
    {"blade-storm-round", "Blade Storm round", "Knives out before you go in. Updraft or dash, one knife at a time at the head, and land behind cover", "Landing in the open with no knives left"},
    {"eco-round", "Their eco round", "They have pistols and shotguns. Stay far away, clear the close corners first, and fight one at a time", "Running in because it should be easy"},
    {"slow", "Slow to full speed", "Do everything cleanly at half speed. It gets faster by itself after each clean round", "Asking for more speed while you still make the same mistake"},
    {"think", "Think while you aim", "Clear the route as usual and answer the questions. Your crosshair stays at head height the whole time", "Letting it drop while you think"},
    {"one-try", "One try", "Five rounds, once a day, and they count. Play them like the last rounds of a ranked match", "Saying it was only practice"},
    {"kit-rounds", "Kit rounds", "Read the job before the round starts, and decide where you'll do it. The round only counts with the job done", "Using the ability just to get rid of it"},
    {"flash-turn", "Turn from the flash", "When you see or hear it, turn away. Turn back at once, with the crosshair where he peeks", "Looking at the flash to see where it goes"},
    {"quick-look", "Quick look", "Look from one side to the other, not at one point. Then mark who stood where", "Looking only at the first one you see"},
    {"updraft", "Where to updraft", "Stand in the mark, go up, land, and look at the first angle before you do anything else", "Staying up there after the first shot"},
    {"walls", "Through walls and smoke", "Aim at the mark. When you hear him behind it, shoot a short burst, then move", "Shooting without having heard or seen anything"},
    {"ready", "Ready for ranked?", "Two minutes, as you normally play. It compares you with yourself, not with others", "Trying harder than usual to get a yes"},
    {"situation", "A situation from a match", "The card says what was known at that moment: the score, who is alive, the spike and the time. Then it says what wins the round", "Forgetting the clock"},
    {"deathmatch", "Deathmatch", "Pick one thing to work on, such as stopping before you shoot. After a kill, go to another angle", "Counting kills instead of clean fights"},
    {"rhythm", "Rhythm", "Shoot each orb when its ring closes. On the long ones, keep firing until they're gone", "Shooting as soon as you see the orb"},
    {"full-match", "Full match against five", "Make it one fight at a time. Get one, leave with the dash, and show up somewhere else. On attack, listen before you choose a site", "Holding the same place every round. They remember it"},
    };

    // One sentence, one step.
    std::vector<std::string> steps(const std::string& text) {
        std::vector<std::string> r;
        for (size_t at = 0; at < text.size();) {
            size_t end = text.find(". ", at);
            end = end == text.npos ? text.size() : end + 1;
            std::string s = text.substr(at, end - at);
            if (!s.empty() && s.back() == '.') s.pop_back();
            r.push_back(std::move(s));
            at = end + 1;
        }
        return r;
    }

    const std::vector<Card>& all() {
        static const std::vector<Card> cards = [] {
            std::vector<Card> r;
            for (const Row& q : kRows) r.push_back({q.id, q.title, {{}, q.avoid, steps(q.todo)}, {}});
            return r;
        }();
        return cards;
    }
}

const Card* findCard(std::string_view id) {
    const auto at = std::find_if(all().begin(), all().end(), [&](const Card& c) { return c.id == id; });
    return at == all().end() ? nullptr : &*at;
}

Card cardFor(std::string_view id, const std::string& title, const Advice& own) {
    Card c;
    if (const Card* known = findCard(id)) c = *known;
    c.id = id;
    if (!title.empty()) c.title = title;
    if (!own.goal.empty()) c.advice.goal = own.goal;
    if (!own.todo.empty()) c.advice.todo = own.todo;
    if (!own.avoid.empty()) c.advice.avoid = own.avoid;
    return c;
}

Advice adviceFor(const DrillFacts& f) {
    Advice a;
    const std::string where = f.site.empty() ? "" : " on " + f.site, at = f.site.empty() ? "the place" : f.site;
    if (f.defense && f.spike) {
        a.goal = "Their spike is down" + where + ".";
        a.todo = {"Get to it and hold 4 for 7 seconds to defuse it"};
        a.avoid = "Defusing before you know where they are";
    } else if (f.defense) {
        a.goal = "Hold this place. They keep coming, up to " + std::to_string(f.atOnce) + " at a time.";
        a.todo = {"Stay alive as long as you can"};
        a.avoid = "Standing where two of them can see you";
    } else if (f.spike) {
        a.goal = "Your spike is down" + where + ".";
        a.todo = {"Don't let them defuse it", "You win if it explodes or everybody is dead"};
        a.avoid = "Looking for a fight you don't need";
    } else {
        a.goal = "Clear " + at + (f.seconds ? " in " + std::to_string(f.seconds) + " seconds." : ".");
        a.todo = {"Crosshair first, then step out", "You win when everybody is dead"};
        a.avoid = "Opening two angles with one step";
    }
    return a;
}

}
