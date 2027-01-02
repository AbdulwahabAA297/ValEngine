#include "trainer/ideas.h"

namespace trainer {

namespace {
    constexpr const char *kPage1 = "https://mobalytics.gg/valorant/agent/jett/guide", *kPage2 = "https://mobalytics.gg/valorant/agent/jett/guide/2", *kPage3 = "https://mobalytics.gg/valorant/agent/jett/guide/3",
        *kAscent = "https://dignitas.gg/articles/blogs/valorant/15104/higher-and-higher-how-to-play-jett-on-ascent", *kAscentUp = "https://www.switchbladegaming.com/valorant/jett-ascent-guide/",
        *kUpdrafts = "https://mobalytics.gg/blog/valorant-essential-updraft-plays-jett-mains-should-know/", *kBind = "https://dignitas.gg/articles/blogs/valorant/14950/desert-breeze-how-to-play-jett-on-bind",
        *kAbyss = "https://sportskeeda.com/valorant/valorant-complete-jett-abyss-guide", *kSunset = "https://www.sportskeeda.com/valorant/valorant-complete-jett-sunset-guide", *kSmokes = "https://dotesports.com/valorant/news/best-smoke-spots-for-every-map-in-valorant",
        *kCombo = "https://gamersdecide.com/articles/valorant-jett-guide-how-to-play-jett", *kMaps = "https://www.hotspawn.com/?p=185209";

    constexpr Idea kIdeas[]{
        {"Ascent", "attack", "A Main", "A Site", "A Rafters|A Heaven", false, false, "A Main onto the site, Heaven hidden", "The smoke takes Heaven away, so only the ground can fight you when you land", kPage1},
        {"Ascent", "attack", "A Main", "A Site", "", false, false, "A Main into your own smoke", "You bring your own cover onto the site and clear it side by side from there", kAscent},
        {"Ascent", "attack", "B Main", "B Site", "Mid Market|B Market|B Link", false, false, "B Main onto the site, Market hidden", "Nobody at the Market door sees you cross", kPage2},
        {"Ascent", "attack", "B Main", "B Site", "", false, false, "B Main into your own smoke", "They hold this site with traps and close corners. In the smoke you choose which corner comes first", kAscent},
        {"Ascent", "attack", "A Main", "A Site", "-", true, false, "Over the boxes of A", "From above you see Heaven and the corner behind Generator at once. Smoke first if somebody already aims there", kAscentUp},
        {"Ascent", "defense", "A Tree|A Garden|A Window", "A Main", "-", false, true, "One shot down A Main, and away", "With an Operator: one shot, then the dash takes you behind the wall", kUpdrafts},
        {"Ascent", "defense", "B Main", "B Lobby", "-", false, true, "Close in B Main, and away", "They clear this corner often, and the dash gets you out when they do", kAscent},
        {"Bonsai", "attack", "A Main", "A Site", "A Rafters|A Heaven|A Tower", false, false, "A Main onto the site, Heaven hidden", "Heaven sees the whole crossing. Without it only the site is left", kPage1},
        {"Bonsai", "attack", "B Main", "B Site", "B Rafters|B Heaven|B Tower", false, false, "B Main onto the site, Heaven hidden", "There is no exact place for this smoke: practise it until it lands by itself", kPage2},
        {"Bonsai", "attack", "Mid Top|Mid Bottom", "Mid Mail", "Mid Vent", false, false, "Across Mid to Mail", "The smoke closes the corridor while you cross", kPage2},
        {"Bonsai", "attack", "A Main", "A Rafters|A Heaven", "-", true, false, "Up to Heaven from A Main", "Once A Main is yours, up and over is faster than the ramp", kUpdrafts},
        {"Triad", "attack", "A Long", "A Site", "A Tower|A Heaven", false, false, "A Long onto the site, Heaven hidden", "Heaven is the place that stops this entry", kPage1},
        {"Triad", "attack", "A Short|A Sewer|A Lobby", "A Site", "A Tower|A Heaven", false, false, "Short onto the site, Heaven hidden", "Short is quick, and Heaven looks straight into it", kPage1},
        {"Triad", "attack", "C Long", "C Site", "C Garage|Mid Garage|C Window|C Link", false, false, "C Long past Garage", "The smoke takes Garage away while you run past it", kPage2},
        {"Triad", "attack", "C Long", "C Site", "", false, false, "C Long into your own smoke", "Smoke on the site, dash into it, and clear what is close first", kPage2},
        {"Triad", "attack", "Mid Courtyard|Mid Doors|B Lobby|Attackers Grass", "B Site", "", false, false, "Into the middle site", "The site is small. In the smoke they have to guess which side you come out of", kPage1},
        {"Triad", "defense", "C Site|C Window", "C Long", "-", false, true, "One shot down C Long, and away", "A long hold where the dash gives you the way out", kMaps},
        {"Triad", "defense", "A Site|A Tower", "A Long", "-", false, true, "One shot down A Long, and away", "A long hold where the dash gives you the way out", kMaps},
        {"Duality", "attack", "A Short", "A Site", "A Lamps|A Tower|A Heaven", false, false, "Short onto A, the back hidden", "You cross the open part without the back of the site", kBind},
        {"Duality", "attack", "A Bath|A Hall|A Uhall", "A Site", "A Tower|A Heaven|A Lamps", false, false, "Showers onto A", "From Showers the first fight is close, and the smoke keeps it one fight", kBind},
        {"Duality", "attack", "B Window|B Hookah", "B Site", "B Elbow|B Garden|B Hall", false, false, "Out of Hookah", "Jumping out of the window everybody hears you. The dash and the smoke take you past that moment", kBind},
        {"Duality", "attack", "B Long", "B Site", "B Elbow|B Garden", false, false, "B Long onto the site", "B Long is long. The smoke takes the one who waits at its end", kSmokes},
        {"Port", "attack", "A Belt|A Lobby|A Main", "A Site", "A Rafters|A Nest", false, false, "Belt onto A, Rafters hidden", "Rafters looks down on all of the site", kPage3},
        {"Port", "attack", "B Green|B Garage|B Main", "B Yellow|B Site", "B Back|B Snowman", false, false, "Onto Yellow", "After the sound of a dash nobody looks up at the container", kPage2},
        {"Port", "defense", "B Site|B Back", "B Green|B Garage", "-", false, true, "One shot down B Long, and away", "High ground and a way out", kPage3},
        {"Foxtrot", "attack", "A Cave|A Hall|A Lobby", "A Site", "A Bridge|Mid Nest", false, false, "Cave onto A, Bridge hidden", "The site is wide open. Without Bridge only the pyramids are left to clear", kUpdrafts},
        {"Foxtrot", "attack", "B Main", "B Site", "B Tunnel", false, false, "B Main onto the site, Tunnel hidden", "Tunnel looks across the whole entry", kPage2},
        {"Foxtrot", "defense", "B Site|B Back", "B Main", "-", false, true, "One shot down B Main, and away", "Breeze is the map for an Operator, and the dash is your way out", kUpdrafts},
        {"Canyon", "attack", "B Arcade|B Main", "B Site", "B Tower", false, false, "Arcade onto B, Tower hidden", "Tower sees both ways into the site", kPage2},
        {"Canyon", "attack", "B Main", "B Site", "", false, false, "B Main into your own smoke", "They look at two entrances, and you decide when this one opens", kCombo},
        {"Canyon", "attack", "A Main|A Hall", "A Site", "A Dish|A Link|A Rope", false, false, "A Main onto the site, Dish hidden", "Who comes from Dish sees the back of everybody on the site", kPage2},
        {"Pitt", "attack", "A Main", "A Site", "A Flowers|A Link", false, false, "A Main onto the site, Flowers hidden", "Flowers and Link are the two long looks at this entry", kPage2},
        {"Pitt", "attack", "B Main|B Ramp", "B Site", "B Tower|B Hall|B Screen", false, false, "B Main onto the site", "The way in is long and straight: smoke, dash, and behind the screen", kPage1},
        {"Pitt", "defense", "B Site|B Tower", "B Main", "-", false, true, "One shot down B Main, and away", "The longest look of the map, with a way out", kMaps},
        {"Jam", "attack", "A Main|A Root", "A Site|A Rubble", "A Top|A Tree", false, false, "Main to Rubble", "The smoke lets you cross to Rubble, and from there you fight upwards", kPage2},
        {"Jam", "attack", "B Main|B Pillars", "B Site|B Upper", "", false, false, "Through the middle of B", "You go through your own smoke to the back of the site, behind who holds the front", kPage2},
        {"Jam", "attack", "C Main|C Mound", "C Site", "C Waterfall|C Link|C Hall", false, false, "Mound onto C", "Waterfall looks down on the whole crossing", kPage2},
        {"Juliett", "attack", "A Main", "A Site", "A Elbow|A Alley", false, false, "A Main onto the site, Elbow hidden", "Two places hold A Main. Take one away and fight the other", kSunset},
        {"Juliett", "attack", "B Main", "B Site", "B Boba|B Market", false, false, "B Main onto the site, Market hidden", "The site is narrow. In the smoke you get to the back of it", kPage2},
        {"Infinity", "attack", "A Main", "A Site", "A Tower|A Bridge", false, false, "A Main onto the site", "Over the gap they do not expect you", kAbyss},
        {"Infinity", "attack", "B Main", "B Site", "B Danger|B Under|B Tower", false, false, "B Main onto the site, Under hidden", "With the place below smoked off it is one fight", kAbyss},
        {"Infinity", "attack", "B Main", "B Tower|B Nest", "", true, false, "Up to the platform by Tower", "Smoke on top, up, and dash into it", kAbyss},
        {"Rook", "attack", "A Main", "A Site", "", false, false, "A Main into your own smoke", "Her best way into any site: a smoke on it, and the dash into the smoke", kCombo},
        {"Rook", "attack", "B Main", "B Site", "", false, false, "B Main into your own smoke", "Her best way into any site: a smoke on it, and the dash into the smoke", kCombo},
        {"Plummet", "attack", "A Main", "A Site", "", false, false, "A Main into your own smoke", "Her best way into any site: a smoke on it, and the dash into the smoke", kCombo},
        {"Plummet", "attack", "B Main", "B Site", "", false, false, "B Main into your own smoke", "Her best way into any site: a smoke on it, and the dash into the smoke", kCombo},
    };
}

std::vector<const Idea*> ideasFor(const std::string& map) {
    std::vector<const Idea*> r;
    for (const Idea& i : kIdeas)
        if (map == i.map) r.push_back(&i);
    return r;
}

}
