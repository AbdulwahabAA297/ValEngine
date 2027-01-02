// The running application: owns every system and calls them in order, once per frame. Each group of methods lives in its own
// file (loadout.cpp, combat.cpp, simulation.cpp, drawing.cpp, hud.cpp, the ones in menu/ and test_run.cpp).
#pragma once
#include "app/drills/drill_editor.h"
#include "app/frame_clock.h"
#include "app/game_hud/game_hud.h"
#include "app/menu/menu_kit.h"
#include "app/menu/skin_pictures.h"
#include "app/options.h"
#include "app/program.h"
#include "app/rhythm/hit_sounds.h"
#include "app/rhythm/rhythm_stage.h"
#include "app/window.h"
#include "engine/audio/sound.h"
#include "engine/render/glass.h"
#include "engine/render/gpu_timer.h"
#include "engine/render/renderer.h"
#include "engine/render/scene.h"
#include "engine/render/sign.h"
#include "game/audio/narrator.h"
#include "game/audio/ambience.h"
#include "game/audio/surface_sounds.h"
#include "game/bots/bot_renderer.h"
#include "game/drills/drill.h"
#include "game/modes/scoreboard.h"
#include "game/maps/level.h"
#include "game/maps/map_parts.h"
#include "game/maps/portals.h"
#include "game/maps/map_use.h"
#include "game/maps/ways.h"
#include "game/modes/game_mode.h"
#include "game/settings/settings.h"
#include "game/abilities/ability_view.h"
#include "game/spike/spike_view.h"
#include "game/ui/chat_log.h"
#include "game/ui/countdown.h"
#include "game/ui/kill_banner.h"
#include "game/weapons/impacts.h"
#include "game/weapons/skins.h"
#include "game/weapons/weapon.h"
#include "trainer/crowd_drill.h"
#include "trainer/guides.h"
#include "trainer/hold_drill.h"
#include "trainer/full_match.h"
#include "trainer/aim_drill.h"
#include "trainer/content.h"
#include "trainer/modes.h"
#include "trainer/route_drill.h"
#include "trainer/walls.h"
#include "trainer/jett_room.h"
#include "trainer/order.h"
#include "trainer/shapes.h"
#include "trainer/stage.h"
#include "trainer/deathmatch.h"
#include "trainer/effects.h"
#include "trainer/training.h"
#include <atomic>
#include <array>
#include <filesystem>
#include <fstream>
#include <future>
#include <map>
#include <set>
#include <memory>
#include <string>
#include <vector>
#include <imgui.h>

std::string mapTitle(const std::wstring& map);  // the name people know it by, and not the one of its file
std::string mapName(const std::wstring& map);  // the same, as in a sentence

class App {
    friend std::vector<trainer::Kept> trainer::whatIsHere(const std::filesystem::path& data);  // trainer: knows the versions of the files
public:
    App(Options options, Program& program);
    int run(HINSTANCE instance);

private:
    // app.cpp
    void selectLanguage();
    std::string levelTitle() const;
    bool openWindow(HINSTANCE instance);
    bool loadLevel();
    void startGear();
    bool startRhythm();
    void findWays();
    void openBackdrop();
    void dropDrawnMap();
    void startClock();
    void whileLoading(const std::vector<std::function<void()>>& jobs);
    void drawLoading(float gap);  // gap: seconds since the one before
    void loadingPicture(float done, float alpha);
    void leaveLoading();
    std::atomic<float> loadingDone = 0;  // from 0 to 1, as each thing gets ready
    float loadingShown = 0, loadingLeft = 0;  // the bar, and how much of the picture is still over the place
    bool frame();  // false: the video failed
    void showScreen();  // between two frames: the resolution chosen in the menu
    void beginInterface();  // of a frame: the mouse and the size are the ones of the screen, not of the window
    void advanceClock();
    void close();
    void message(const std::string& text, const char* title, UINT icon) const;
    bool playing() const { return !ui.menuOpen && !guides.card && (ui.focused || test.on); }  // the card: trainer
    const Camera& viewCamera() const { return test.hasCamera ? test.camera : camera; }
    double elapsed() const { return time - startTime; }  // seconds since the match opened

    // loadout.cpp: weapons, skins and everything read from the game in the background
    void startWeapons();
    void startKnife();
    void startReaders();
    void readSavedLoadout();
    void saveLoadout();
    // Weapon or skin change. Empty color: standard look. take: puts it in the hand, or else only the look changes
    void use(const std::string& name, const std::string& color, bool take = true);
    void pollReaders();
    void pollSkinText();
    void pollRefresher();  // what an update changed in the files read from the game
    bool refreshes() const { return !test.on || test.refresh; }
    std::string skinName(const Skin& skin) const { return "skins/" + textOf(skinFile(dataFolder, skin).filename()); }
    void pollWeapons();
    void changeHand();
    static constexpr const char* kKnife = "Knife";  // its data file and its line in the loadout
    void requestKnife();
    void startHands();
    void useHands(const std::string& agent);  // by the name of its file
    void pollHands();
    const char* agentName() const;
    void connectImpacts();
    void connectSurfaces();
    void readStatsFile();
    std::vector<Skin>& skinsOf(const std::string& name);
    const Skin* findSkin(const std::string& name, const std::string& color);
    std::filesystem::path weaponFile(const std::string& name) const { return dataFolder / (name + ".weapon"); }
    friend class Setup;
    bool setup();  // setup.cpp
    std::string reading() const;  // what is still being read; empty: nothing
    std::string readingLine() const;  // the two things that may be going on, as the screen says them
    void drawReading();
    static bool isCurrent(const std::filesystem::path& file, const char* version = "TRAm");  // false for a file of another version
    static int slotOf(const std::string& name);

    // combat.cpp: who hits whom
    void readBots();
    void startBots();
    void connectCombat();
    bool botsActive() const;
    void restartBots();
    void restartDrill();
    void drillKills();
    void backToStart();
    void respawn();
    void suffer(const Vec3& eye);
    void die(int region, const Vec3& dir);  // dir: where the blow goes
    BotGun gunInHand() const;
    void leaveBody();
    float darkness() const;  // of the end of the player, from 0 to 1
    void hearSteps(const Vec3& ear);
    float detourTo(const Vec3& at, const Vec3& ear) const;
    float sideOf(const Vec3& from, const Vec3& ear) const;  // from -1 (left) to 1 (right) of who looks ahead
    int surfaceUnder(const Vec3& feet, int otherwise) const;
    void playerShot(std::vector<Bullet>& bullets, const Damage& damage, bool isNew);
    void rhythmShot(std::vector<Bullet>& bullets);
    void rhythmKills();
    bool showsBanner() const;
    void celebrateKill(Weapon& by, bool head = false);
    void hitSound(Judgement judgement);
    void knifeSwing(const KnifeSwing& swing, int which);
    void feedKill(const Hit& hit, const std::string& weaponName, bool wall);

    // simulation.cpp: keys, movement and weapon
    void readKeys();
    void captureKey();
    Command handsCommand();
    Command testCommand();
    void simulate();
    void leaveFallZones();
    void dieOfMap(const std::string& by);
    void playSteps(const MovementSettings& mov);  // after each step of the movement
    void placeCamera();
    float zoomedFov() const;
    void updateWeapons();
    WeaponButtons handsButtons(bool fire) const;

    // spike_play.cpp
    Spike* spikeHere();  // null without one
    SpikeView::Ear spikeEar() const;
    void pollSpike();
    bool canDefuse();
    void holdDefuse(Command& c);
    void lookAhead(Command c, const MovementSettings& mov);
    void letDefuse();
    void dropDefuse(bool instant = true);  // the weapon comes back at once
    void pickStrongest();
    void feelExplosion();
    void seeSpike(bool runs);
    void hudSpike();

    // abilities.cpp
    bool usesAbilities() const;
    bool abilityInHand() const;  // the weapon is away
    void pollAbilities();
    void refillAbilities();
    void abilityKeys();
    void pushAbilities(Command& c, float step) const;
    void stepAbilities(const Command& c);
    void playAbilities();
    void applyAbilities();
    void abilityShot(const AbilityShot& shot);
    void hudAbilities();

    // map_parts.cpp: doors, glass and plates
    void resetParts();
    void placeParts();
    void stepParts();
    Vec3 partHeardAt(int part) const;
    void partSound(const std::string& name, int part, bool stops);
    void followParts();
    void hitParts(const std::vector<Bullet>& bullets, const Damage& damage);
    void hudUse();
    void drawUseAt(const Vec3& center, float unit, const std::string& what, bool ready);
    int useKey() const;
    SoundEvent* ropeSound(const std::string& name);
    const Rope* ropeAtHand() const;
    void ropeKey();
    void stepRopes();
    void stepPortals();
    void lightPortals();
    void showCrossings();
    void portalSound(size_t which, const Vec3& at, bool own);
    void endFall();
    const Rope* ropeHeld = nullptr;
    const char* ropeLoop = nullptr;  // the sound of going along it
    float windSince = -1;  // seconds since falling into the void; -1: not falling

    // drawing.cpp
    void renderWorld(bool advance);  // advance: effects only move while playing

    // hud.cpp: what is over the image while playing
    // trainer/show_match.cpp: watching a real match
    std::filesystem::path matchesFolder() const;
    std::filesystem::path sharedFolder() const;
    void openMatch();
    bool startMatch();
    bool seatIsMine(int seat) const;
    GameHud::Fighter matchFighter(int seat) const;
    void castAgents();
    void placeSeat(int k, double ms, bool quiet);
    void matchEvents(double after, double until);
    void jumpToMoment();
    void stepMatch(bool quiet);
    void watchFrame(bool isPlaying);
    void watchCamera();
    void seeMatchSpike(bool runs);
    int nextMoment() const;
    void askMoment(int which);
    void answerMoment(int said);
    std::string matchReport() const;
    void saveReport();
    void drawWatchHud();
    void drawPeople();
    void watchPage();
    void matchesPage();
    void myRoundsRows();
    void markFight();
    void fightsPage();
    std::vector<trainer::Situation> situationsOf(int round) const;
    // trainer/crowds.cpp
    trainer::CrowdDrill* crowd() const;
    std::shared_ptr<const trainer::Habits> habitsNow();
    struct { std::filesystem::file_time_type when; std::shared_ptr<const trainer::Habits> now; std::string error; } habits;
    void lendGun(int thing);
    void returnGun();
    struct Lent { std::string wanted; std::array<std::string, 2> loadout; int hand = 0; };
    std::optional<Lent> lent;  // what I carry, while a training gives me another gun
    void stepUtility();
    struct {
        trainer::Effects now;
        std::vector<trainer::Object> things, before;  // of a drill of always: what its enemies use in this round
        std::vector<Vec3> owners;
        double ms = 0, toldAt = -9;
        float slow = 1;
    } effects;
    void drawUses();
    void stepEffects(trainer::Exercise* x);
    void drawEffects();
    void pollCrowd();
    GameHud::Fighter crowdFighter(int which) const;
    void castFor(const std::vector<std::string>& agents);
    void dropCast();
    bool castByDrill = false;
    bool startSituation(const trainer::Order& order);
    std::unique_ptr<Drill> realDrill(const DrillPlan& plan, const std::filesystem::path& file);
    // trainer/place_page.cpp
    struct PlaceGuide {
        bool asked = false, ownAsked = false, hasPro = false, wallsDone = false;
        std::future<std::shared_ptr<const trainer::MapData>> reading;
        std::shared_ptr<const trainer::MapData> data;
        trainer::Shelf<trainer::Holds> shelf;
        std::future<trainer::Holds> looking;
        trainer::Holds pro;  // where professionals stand
        std::unique_ptr<trainer::WallFinder> finder;
        std::vector<trainer::WallSpot> walls;
    } place;
    std::vector<std::filesystem::path> drillFolders() const;
    trainer::PlanDrill::Team teamNow();
    std::shared_ptr<const trainer::MapData> mapNow(bool waits);
    void pollPlaces();
    const trainer::Holds* holdsOfFile(const std::string& map, std::string* error = nullptr);
    const std::map<std::string, trainer::Known>& roundLevelsFor(const std::string& mode);
    bool startHold(const trainer::Order& order);
    bool startMode(const trainer::Order& order);
    bool startAngles(bool sound = false);
    void dressRoute(trainer::RouteDrill& drill);
    void modeRows(const std::string& map, std::optional<trainer::Order>& opens);
    void holdRows(const std::string& map, std::optional<trainer::Order>& opens);
    void attackRows(const std::string& map, std::optional<trainer::Order>& opens);
    void wallRows(const std::string& map, std::optional<trainer::Order>& opens);
    // trainer/full_page.cpp
    struct Full {
        std::string waits, again, map;  // waits: until the list of the matches is there
        std::future<std::shared_ptr<trainer::RealRounds>> reading;
        std::shared_ptr<const trainer::Match> cast;  // whose bodies there are now
        std::vector<BombSite> sites;
        std::vector<std::string> report;
        int rifle = -1, pistol = -1, told = -1;
    } full;
    trainer::FullMatch* fullMatch() const;
    bool startFull(const std::string& again);
    void pollFull();
    bool mayBuy(const std::string& name);
    void drawPurse();
    bool holdPlant(Command& c);
    bool hudPlant();
    void drawFull();
    std::vector<std::string> fullReport(const trainer::FullMatch& match);
    void fullRows(const std::string& map, std::optional<trainer::Order>& opens);
    // trainer/aim_page.cpp
    struct Aim {
        std::string set, open;  // the set being played; the row that shows more
        size_t at = 0;  // which one of the set
        trainer::Shelf<trainer::Scenario> mine;
        std::shared_ptr<const trainer::Strafes> strafes;
        std::filesystem::file_time_type strafesWhen;
        std::string strafesError;
        std::set<std::string> back;  // the ones in which they shoot
        std::map<std::string, int> fixed;  // levels I chose
        std::map<std::string, std::pair<size_t, trainer::AimScores>> known;
        bool choicesRead = false, ended = false, keysUp = false, levels = false;
        trainer::AimScores scores;  // of the run that ended
        int next = 1;
        float total = 0;
        std::optional<trainer::Scenario> draft;
        std::filesystem::path draftFile;
    } aim;
    trainer::AimDrill* aimDrill() const;
    std::shared_ptr<const trainer::Strafes> strafesNow();
    void readAimChoices();
    void saveAimChoices();
    std::optional<trainer::Scenario> aimNamed(const std::string& name, std::string* file);
    std::string aimOf(const trainer::Order& order, size_t* at = nullptr) const;
    std::string aimPlace(const trainer::Order& order) const;
    bool startAim(const trainer::Order& order);
    void pollAim();
    void drawAim();
    void aimPage();
    void aimRows(std::optional<trainer::Order>& opens);
    void scenarioRows(const trainer::Scenario& s, const std::string& key, const trainer::AimScores& now);
    void makerRows(std::optional<trainer::Order>& opens);
    // trainer/need_page.cpp
    struct MyNeed {
        size_t roundsFrom = 0;
        std::vector<trainer::PreaimRound> rounds;
        std::string map;  // open in the page
        struct Preaim { trainer::Entry entry; int level = 0, times = 0; std::optional<trainer::PreaimLevel> told; double toldAt = 0; };
        std::optional<Preaim> preaim;  // the one being played
    } need;
    std::vector<std::string> mapsNow() const;
    const trainer::Mine* mineNow();
    const std::vector<trainer::PreaimRound>& preaimNow();
    bool startPreaim(const std::string& id);
    const trainer::Weak* weakNear(const std::string& map, bool attack, const Vec3& at);
    bool startWeak(const trainer::Order& order);
    bool answersUp = false;  // the keys of the answers were let go
    void answerKeys();
    void drawQuestion();
    void pollPreaim();
    void drawPreaim();
    void preaimRows(const std::string& map, std::optional<trainer::Order>& opens);
    void preaimPage();
    std::string weakTitle(const trainer::Mine& mine, const trainer::Weak& w) const;
    trainer::Order cureOf(const std::string& habit) const;
    void needPage();
    // trainer/today_page.cpp
    struct TodayPage {
        int open = -1;
        bool parts = false;
        char name[48]{};
        trainer::Shelf<trainer::DayPlan> sessions, saved;
    } todayView;
    struct { bool has = false; std::filesystem::file_time_type when; trainer::RealProgress now; std::string error; } realNumbers;
    struct { bool is = false; trainer::Ready now; } rankedCheck;  // the check before ranked that just ended
    std::string dayWas;  // the order that was started last
    double dayEndsAt = 0;
    std::pair<std::string, std::string> mainHabit();
    const trainer::RealProgress* realProgress();
    std::vector<trainer::Choice> dayChoices();
    void makeDay();
    trainer::DayPlan warmUp();
    void dayNames(trainer::DayPlan& plan) const;
    void dayStart(trainer::DayPlan plan, size_t at);
    void daySave();
    void dayGo();
    void dayDone();
    std::string dayResult();
    void dayNext(bool skipped);
    void pollDay();
    void dayRound();
    void drawDay();
    bool daySide();
    void todayPage();
    // trainer/progress_page.cpp
    struct ProgressPage { int map = 0, share = 0; std::string jett; char find[48]{}; bool all = false; } progressView;
    void progressPage();
    struct { std::future<std::filesystem::path> choice; bool saves = true; std::string notice; } backup;
    void drawColours(const std::string& map, const trainer::Mine* mine);
    void jettPage();
    void findRows(std::optional<trainer::Order>& opens);
    // trainer/drill_page.cpp
    int drillRank = -1;  // of the drill that is open; -1: the one of the settings
    bool drillLadder = false, drillClimbs = false, retryDown = false;
    std::vector<DrillStart> drillStarts;
    int rankNow() const;
    void dressDrill(DrillPlan& plan, const std::filesystem::path& file);
    void climb();
    void pickStart();
    void retryRound();
    bool extraRows(DrillPlan& plan);
    void drawPlanExtras();
    // trainer/game_page.cpp
    bool startGame(const trainer::Order& order);
    trainer::Deathmatch* deathmatch() const;
    void gameRows(const std::string& map, std::optional<trainer::Order>& opens);
    void drawGame();
    void pollGame();
    bool gameKeys = false;
    int burstShots = 0;
    bool burstAllows(bool wants);
    struct {
        bool read = false;
        std::map<std::string, std::pair<int, bool>> of;  // of each training: the ammo, and whether the abilities never end
        std::pair<int, bool> home, was;
        std::string now;
    } choices;
    std::string choiceKey() const;
    void readChoices();
    void pollChoices();
    void keepChoices();
    // trainer/link.cpp
    static int playSubOf(const std::string& name);
    std::optional<bool> command(const trainer::Order& order);
    void tellNow(bool closes);
    std::filesystem::path sightlineFile();
    void seeInSightline(const std::string& match, int round, double ms);
    std::filesystem::path sightline;
    double sightlineAskedAt = -1;
    std::string told;
    double toldAt = -9;
    // trainer/texts.cpp
    struct Texts {
        double next = 0;
        bool read = false;
        std::string state, notice;
        std::vector<trainer::ContentFile> files;
        std::future<std::filesystem::path> choice;
    } texts;
    void pollTexts();
    void textRows();
    struct Given { int gun = -1, round = -1; } given;  // the gun a training gave, and in which round
    // trainer/show_eyes.cpp
    std::string agentFileOf(const std::string& name) const;
    bool askFor(const std::string& weapon, bool mine);
    void wearHandsOf(const std::string& agent);
    void watchHands(bool isPlaying);
    bool seesHands() const;
    void leaveEyes();
    void drawProps(const Light& light);
    void nameProps();
    bool onScreen(const Vec3& p, ImVec2& at) const;
    void hudOfWatched(const trainer::Seen& who);
    void drawRoster();
    void drawTimeline();
    trainer::Shapes shapes;
    // trainer/report.cpp
    bool records() const;
    trainer::StopTrainer::Mode stopMode() const;
    bool tooFast() const;
    bool stopAllows(bool wants);
    void freshRound();
    void freshVisit();
    void recordStep();
    bool recordShot();
    void pollRounds();
    void drawTraining();
    void drawErrorGraph();
    void drawSummary();
    void reportPage();
    void trainerRows();
    trainer::Training training;
    void writeResults(const std::string& now, const std::vector<std::string>& lines);
    void growSpeed(bool clean);
    void noteHit(const Hit& hit, int thing, bool wall);
    void noteShotAtMe(const BotShot& shot);
    void noteHurt(const BotShot& shot);
    // trainer/exercises.cpp
    trainer::Exercise* exercise() const;
    trainer::Exercise* anyExercise() const;  // also a drill of always with other bots
    const trainer::History& past();
    std::shared_ptr<const Ways> waysNow() const;
    std::optional<trainer::Grade> fixedLevel() const;
    const std::map<std::string, trainer::Known>& levelsFor(const std::string& kind, const std::string& source, const std::string& key);
    bool isShown() const;
    bool walksByItself(Command& c);
    bool startOrder(const trainer::Order& order);
    bool startOf(const trainer::Order& order);
    void startExercise(std::unique_ptr<trainer::Exercise> e);
    void standAtStart();
    void showCard();
    void cardKeys();
    trainer::Recorder::Me meNow() const;
    bool puppetPlays(Command& c);
    int thingInHand() const;
    void startFilm();
    void stepFilm();
    void endFilm(bool won, const std::string& how);
    void openFilm(std::shared_ptr<const trainer::Match> match, const std::array<int, trainer::kSeats>* slots, int round, double ms, int seat, const std::string& name);
    void closeFilm();
    void seeFight(size_t report, const trainer::Fight& fight, bool his);
    void findGhost(const trainer::Angle& angle, bool mine);
    void pollGhost();
    void loadPixels();
    void savePixels();
    void keepPixel();
    void notify(const std::string& notice);
    void newRoute();
    void markAngle();
    void saveDraft();
    std::string calloutAt(const Vec3& feet) const;
    void routeFromDrill();
    // trainer/show_guides.cpp
    bool project(const Vec3& p, ImVec2& at, float* depth = nullptr) const;
    bool guidesOn() const;
    void drawGuides();
    void drawHeadLine();
    void drawNextAngle();
    void drawHint(const trainer::Hint& h);
    void drawPixels();
    void drawDraft();
    void drawStep();
    void drawCard();
    float guideView[16]{};
    trainer::Guides guides;
    // trainer/jett_page.cpp
    std::filesystem::path spotsFile() const;
    bool isJett() const;
    void pollAreas();
    void followJett();
    void keepSpot();
    void drawJettGuide();
    void findSpots();
    void spotRows(const std::string& map, std::optional<trainer::Order>& opens);
    bool startSpots(const trainer::Order& order);
    trainer::JettGuide jett;
    // trainer/train_page.cpp
    void open(const trainer::Order& order);
    void trainRows(const std::string& map);
    void guideRows();
    void exercisePage();
    void lessonsPage();
    // trainer/my_files.cpp
    std::filesystem::path rootFolder() const;
    void pollMyFiles();
    void myFilesPage();
    void tellTrainer();
    std::vector<trainer::Need> needs();
    bool follow(const trainer::Order& order);
    std::future<std::filesystem::path> packageChoice, folderChoice;
    std::string packNotice;
    double filesPolled = 0;
    void watchMatch(const std::filesystem::path& file, const std::string& map);
    bool closesForValorant();
    std::unique_ptr<trainer::Stage> watch;  // null: nobody is watching a match
    trainer::MatchList matchList, roundList;
    std::future<std::filesystem::path> matchChoice;
    std::pair<std::wstring, std::filesystem::path> matchWaits;  // for its map to be read
    std::string matchNotice;
    double valorantLooked = 0;

    void drawHud();
    float squeeze() const;
    void hudCrosshair();
    void hudHitboxes();
    void loadHud();
    void roundSounds();
    void stopRoundSounds();
    void narrate();  // narration.cpp: once per frame, while playing
    void narrateKill(const Hit& hit, bool knifed, int later = 0);
    bool narrates() const { return hasSound && settings.narration > 0 && !rhythm && !editor && !watch; }
    void pollVoices();
    void hudTop();
    void hudBoard();
    std::pair<float, float> lifeAndArmor() const;
    void hudGame();  // the panels of the game
    std::string nameOf(const std::string& agentFile) const;
    void hitEffect(const Hit& hit, const Vec3& at, const Vec3& dir, float falloff);  // blood or sparks, which follow the body
    GameHud::Fighter fighter(int agent) const;  // of a bot; -1: the player
    void hudInfo();
    bool weaponInHand() const { return weapon.ready() && hand != 2 && defuse.since < 0 && !abilityInHand(); }

    // chat.cpp: what the program tells whoever plays, in the chat of the game
    void startChat();
    void updateChat();  // once per frame
    void chatReaders();
    void chatErrors();
    void chatRounds();
    void chatMatch();
    void chatDrill();
    void chatDeath(const BotShot& shot);
    std::string chatNumbers(double seconds) const;
    bool chatShows() const;
    bool chatPopups() const;
    void hudChat();

    // menu/buy_menu.cpp: only changes the weapon
    void drawShop();
    void shopStats(const std::string& viewed, ImVec2 at);
    void shopDamage(const Shot& shot, ImVec2 at, const std::string& title);
    bool shopTile(const WeaponInfo& weapon, ImVec2 at, ImVec2 size, bool& over);
    void buy(const std::string& weaponName);

    // menu/pause_menu.cpp: the menu over the match, which is also the main menu
    enum Page { MatchPage, CollectionPage, GeneralPage, ControlsPage, CrosshairPage, VideoPage, AudioPage, kPages };
    void drawMenu();
    void say(MenuKit::Cue cue);
    void menuSounds();  // once per frame: the volume, and what opens and closes
    void matchPage();
    void matchSide();
    void abilityRow();
    void rangeRows();
    void skinTestRows();
    void restartMatch();
    void go(const std::wstring& map, const std::filesystem::path& drill = {});  // closes this place and opens another

    // menu/main_menu.cpp
    void playPage();
    bool placeCard(const std::wstring& map, ImVec2 at, ImVec2 size, const std::string& title, const std::string& about, bool isChosen = false, bool isHere = true);
    void mapsPage();
    void mapDrills(const std::wstring& map, const std::string& title);
    void addMap(const std::wstring& map, ImVec2 at, ImVec2 size);
    bool updates(const std::wstring& map) const;
    enum class CardPress { None, Play, Share };
    CardPress drillCard(ImVec2 at, ImVec2 size, const SavedDrill& drill);

    // menu/settings_tabs.cpp and menu/crosshair_tab.cpp
    void generalPage();
    void importValorantSettings();
    void controlsPage();
    void videoPage();
    void resolutionRow();
    void audioPage();
    void keyRow(Action action);
    void crosshairPage();
    void crosshairPreview(const Crosshair& profile);
    void crosshairProfiles();

    // menu/collection.cpp: the only place where a skin is chosen
    void collectionPage();
    void collectionGrid();
    void collectionSlot(const std::string& weaponName, ImVec2 at, ImVec2 size);
    void collectionSkins();
    void collectionAgents();
    void collectionReading(ImVec2 at, float wide);
    void collectionCard(ImVec2 at, ImVec2 size, const std::string& name);
    void collectionSquare(ImVec2 at, const std::string& weaponName, const Skin* look, bool isOpen, bool isWorn);
    void deleteAllSkins();
    void deleteAllMaps();

    // menu/showcase.cpp: the skin being looked at
    void showSkin(const std::string& weaponName, const std::string& color, ImVec2 at, ImVec2 size);
    void renderShowcase(float exposure);
    void swingShowcase();
    static constexpr float kMenuCover = .95f;

    // drills/drills_tab.cpp: the drills made in the editor
    bool takesDrills() const;
    std::filesystem::path drillsFolder() const;
    void changeMatch(const DrillPlan* plan);
    void playDrill(const std::filesystem::path& file);
    void editDrill(const std::filesystem::path& file);
    void newDrill(bool defense);
    void leaveDrill();
    void drillKeys();
    void editorFrame();
    void drillRows();  // what whoever plays chooses, in any drill
    void drillsPage();
    void planRows();
    const std::vector<SavedDrill>& drillsOf(const std::string& map);
    void drillList(bool defense);
    void shareDrill(const std::filesystem::path& file);  // its code goes to the clipboard
    const DrillPlan* importDrill();  // the one of the code in the clipboard, already saved; null: there is none, and the notice says why
    void tellOfDrills(const std::string& text) { drillNotice = text, drillNoticeAt = time; }
    bool drillNoticeShows() const { return !drillNotice.empty() && time - drillNoticeAt < 10; }
    void loadoutCard(ImVec2 at);
    bool updateReady();  // a new version is in play/next: downloaded, or left there by tools/dev.ps1 publish
    void startUpdater();
    void pollUpdater();
    void updateButton(bool isSide);  // in the main menu, or in the column of the Esc menu
    void openUpdate(const std::wstring& map);  // closes this one, puts the new version in and opens it

    // test_run.cpp: only with --test
    void testSettings();
    void testHunt();
    void testClicks();
    void testRhythm();
    bool testFires() const;
    WeaponButtons testButtons(bool fire);
    void testSequence();
    void testSound();
    void testMatch();
    void testStrip();
    void testTour();
    void testFinish();

    const Options options;
    TestOptions test;

    Program& program;
    Renderer& renderer;
    Settings settings;
    std::filesystem::path settingsFile;
    HWND window = nullptr;
    float dpi = 1;
    Level level;
    std::shared_future<std::shared_ptr<const Ways>> ways;
    std::unique_ptr<GameMode> mode;
    Scene scene;
    MapParts parts;
    Portals portals;
    MapUse mapUse;  // of the bots
    Sign sign;
    Glass glass;
    std::unique_ptr<RhythmStage> rhythm;  // only in the rhythm room
    std::unique_ptr<Drill> drill;  // only in a drill of a map
    std::string drillTitle, drillNotice, settingsNotice;
    double drillNoticeAt = 0, drillSharedAt = -9, settingsNoticeAt = -99;
    DrillPlan importedDrill;
    std::unique_ptr<DrillEditor> editor;  // instead of the drill, while it is being made
    std::filesystem::path drillShared;
    std::filesystem::path drillFile, drillToDelete;  // drillFile: the one open, made in the editor
    struct DrillList {
        std::vector<SavedDrill> drills;
        double read = 0;
    };
    std::map<std::string, DrillList> drillLists;  // of each map, read again every second
    std::vector<MapCard> mapCards;
    double mapsRead = 0;
    int mapsEnded = 0;  // MapReads::ended, when they were looked for
    bool drillKeyDown = false;
    std::optional<std::pair<Player, float>> drillHome;  // where one starts in the map without a drill
    int drillStreak = 0;  // the last one seen
    Weapon weapon;
    std::string weaponError;
    HitSounds hitSounds;
    std::vector<std::pair<int, size_t>> partsHeard;  // a part of the map and one of its sounds
    Ambience ambience;  // before sound, which plays from its memory
    Sound sound;
    std::string soundError;
    bool hasSound = false;
    float sunVisible = 1, sunTarget = 1;
    Vec3 sunFrom{1e9f, 0, 0};  // where the player was when the sun was last looked for

    // Weapons and skins live next to the map. Whatever was not read from the game yet is read once, when requested, and kept in
    // this PC's data folder.
    const std::filesystem::path dataFolder;
    GameReader reader;
    GameReader skinTextReader;
    bool triedSkinText = false;
    double checkedSkinText = 0;
    size_t skinTextLines = 0;
    GameReader& extractor;
    Progress& extraction;
    int& extracting;
    Refresher& refresher;
    MapReads& mapReads;
    int refreshFailures = 0;  // already told in the chat
    double extractionChecked = 0, readChecked = 0;
    std::map<std::string, std::vector<Skin>> skins;
    // What each weapon rolled when it was born, for the skins whose pieces vary: it stays until another one is bought or it changes skin.
    struct Born {
        std::string color;
        unsigned grip = 0, side = 0;
    };
    std::map<std::string, Born> born;
    std::map<std::string, std::string> skinInUse;  // weapon -> path of the skin in use

    struct Request {
        std::string weapon, color;
        bool reading = false, take = true;
    } request;

    std::string wantedWeapon = "Vandal", weaponNotice;
    std::array<std::string, 2> loadout{"Vandal", "Classic"};  // primary and secondary
    int hand = 0;  // 0 primary, 1 secondary, 2 knife
    int previousHand = 0, lastHand = 1;
    int abilityHand = 0;  // what was in the hand when the ability took its place
    bool hasWeapons = false;
    char filter[192]{};
    std::string previousFilter;
    std::ofstream traceFile;

    // The skin on display in the Collection. It is another copy of the weapon: the one in the hand goes on as it is.
    struct Showcase {
        Weapon weapon;
        Weapon::Display view;
        std::string key, error;  // key: what is on display
        bool opened = false, asked = false, ready = false;
        bool onStage = false;  // a skin is being looked at
        ImVec2 turned, speed, pull;  // how far from its pose, in radians, and how much the mouse has pulled
        float zoom = 1, zoomWanted = 1;
        float open = 0;  // while it is being turned the menu goes away, and it takes the middle of the screen
        bool held = false;
        double since = 0, checked = 0;
        std::string behind, behindWanted;  // the color whose wallpaper is seen
        float panels = 0, platform = 0;  // of the room, on their way to what it asks for
        Renderer::Room room;  // behind every page of the menu
        float coverWanted = 1;
    } showcase;

    // Knife: a weapon of its own, always loaded, to draw instantly. The file is read from the game once, in the background.
    Weapon knife;
    std::string knifeError;
    GameReader knifeReader;
    bool readingKnife = false;
    Vec3 knifeEye, knifeDir;

    // Bots: the file also lives next to the map. They spawn at points where one can stand, reached from the player's spawn.
    Bots bots;
    BotRenderer botRenderer;
    BotSkeleton botSkeleton;  // read and not in use yet
    std::string botsError;
    float drawAlpha = 1;  // fraction of the step between the last two states

    Impacts impacts;
    bool impactsRead = false;
    std::string bulletLog;  // what each bullet of a test went through
    std::string impactsError;
    const std::filesystem::path impactsFile;
    GameReader impactsReader;
    bool readingImpacts = false;
    GameReader skyReader;  // of the skins map
    bool readingSky = false, skyRead = false;

    // The spike of the drills that have one, and the player defusing it.
    SpikeView spikeView;
    std::string spikeError;
    const std::filesystem::path spikeFile;
    GameReader spikeReader;
    bool readingSpike = false;
    struct Defuse {
        float since = -1, leaves = -1;  // seconds since it began and since it was let go; below 0: no
    } defuse;

    // The abilities of the agent in use; null: it has none yet.
    std::unique_ptr<AbilityKit> abilities;
    AbilityView abilityView;
    AbilityInput abilityClicks;  // since the last step
    std::string abilitiesOf, abilitiesError;
    GameReader abilitiesReader;
    bool readingAbilities = false, abilityTook = false, abilityKill = false;  // took: the hands; kill: the one being celebrated

    // Steps of the agent in use and bullets on walls, by the material.
    SurfaceSounds surfaceSounds;
    Footsteps footsteps;
    int groundSurface = 1;  // of the last ground stepped on
    const std::filesystem::path surfacesFolder;
    GameReader surfacesReader;
    bool readingSurfaces = false;

    // The announcer and the voices of the agents.
    Narration narration;
    Narrator narrator;
    GameReader voicesReader;
    bool narrated = false, toldWin = false;  // narrated: in the last frame
    bool readingVoices = false, voicesAsked = false, waitsToStart = true;  // waitsToStart: the round that is about to begin has no line yet

    // Stats of the 20 weapons, for the shop's price and damage table: read from the game once.
    const std::filesystem::path statsFile;
    std::map<std::string, WeaponStats> statsOf;
    GameReader statsReader;
    GameReader areasReader;  // trainer
    bool readingStats = false;

    // Kill banners: those of all collections are read once, in the background. For a skin not in the list yet (weapon read
    // later), only the list is rebuilt.
    KillBanner banner;
    std::string bannerError;
    const std::filesystem::path bannersFolder;
    GameReader bannerReader;
    bool readingBanners = false, readingSkull = false, listRebuilt = false;

    // The HUD of the game: its drawings and fonts are read once.
    GameHud gameHud;
    Countdown countdown;
    bool roundEnded = false;  // the end of this round was already heard
    std::string hudError;
    const std::filesystem::path hudFile;
    GameReader hudReader;
    bool readingHud = false;

    // The chat. What was already told is kept, to tell only what changes.
    ChatLog chat;
    bool chatOpen = false, chatUpdate = false;
    struct ChatJob {
        int line = 0;  // of the chat; 0: nothing being read
        double since = 0;
        std::string name;
        double told = 0;
    };
    std::map<std::string, ChatJob> chatJobs;
    std::map<std::string, std::string> chatTold;
    int chatSkins = 0, chatHeard = 0;  // the line of the reading of all skins; the last line that was heard
    struct {
        Scoreboard board;  // when the round began
        double at = 0;
        bool waits = false, songEnded = false;
        std::string news;
    } chatFrom;
    double chatTick = -99, chatCalm = 0, chatStopped = -99, chatSkinFailed = -99;
    double frameGap = 0;  // seconds of the last frame, however long

    // First person hands of the agents: a look of its own, the same for every weapon and knife.
    const std::filesystem::path handsFolder;
    GameReader handsReader;
    GameReader agentsReader;  // whole bodies, for the bots
    bool readingAgents = false;
    void pollAgents();
    Scoreboard scoreboard;
    bool readingHands = false;
    std::vector<Agent> agents;
    std::string agentInUse = "Wushu", agentLoading;  // Wushu: the name Jett has in the files
    std::future<std::shared_ptr<const Hands>> handsLoad;

    // Player
    Player player, previousPlayer;
    Player shown;  // the player now, between two steps: what the camera follows
    float yaw = 0, pitch = 0;
    Camera camera;
    float life = kFullLife, mended = 0;  // mended: what came back since it was last full
    bool alive = true;  // decided once per frame, before the bots shoot
    int deaths = 0;
    double diedAt = 0;
    double matchTime = 0;  // seconds played since the match began
    bool triggerReleased = true, jumpRequested = false;

    // Keys: the current state, with the wheel valid for one frame.
    std::array<bool, kKeyCount> pressed{};
    // held: without the wheel, which the game presses and releases at once. It jumps, but it does not hold the jump.
    std::array<bool, kActionCount> valid{}, held{}, clicked{}, wasValid{};
    long mouseX = 0, mouseY = 0;  // counts of this frame
    bool hands = true;  // false: a test without keys or mouse walks by itself
    bool windowWasOpen = false;
    Toggle crouches, walks;
    bool slowly = false;  // walking, not running
    float handsPace = 0;  // with an ability in them: the share of the speed of how the player moves

    // Menus
    MenuKit kit{gameHud.art};
    SkinPictures pictures;
    int page = MatchPage;
    std::array<int, kPages> subpage{};
    struct Shelf {
        std::string weapon, color;  // open in the Collection, and the skin being looked at
        bool agents = false;
        std::string agent;
    } shelf;
    // What the menu shows. When something else is chosen, this one goes away before the other comes.
    struct View {
        int page = 0;
        std::array<int, kPages> subpage{};
        Shelf shelf;
        std::string whole() const { return std::to_string(page) + '/' + shelf.weapon + (shelf.agents ? "/agents" : ""); }
        std::string key() const { return whole() + '/' + std::to_string(subpage[size_t(page)]); }
    } seen;
    double seenAt = -9, leftAt = -1;  // the last frame of the menu; since when it goes away, -1: it does not
    bool keepsSubtabs = false;  // the last change was between two pages of the same tab
    bool menuWasOpen = false, shopWasOpen = false;
    std::string cuesSaid;  // measured by the test, as the next one
    float menuPeak = 0;
    std::string bought;  // being read from the game: the buy menu waits for it
    std::string crosshairNotice;

    // Clock
    Limiter limiter;
    double time = 0, startTime = 0, previousTime = 0, stepTime = 0;  // stepTime: time still to simulate
    float dt = 0;
    std::vector<float> durations;
    float averageFps = 0, worstFps = 0;
    double infoAt = 0;

    // Milliseconds of each part of the frame, and the memory of the program. The screen shows the average of the last half second.
    struct FrameCost { double game = 0, render = 0, gpu = 0; } costSum, cost;
    double frameStart = 0;
    float memoryMb = 0;
    GpuTimer gpuTimer;

    // Measured by the test
    struct Measures {
        long frames = 0;
        int maxVoices = 0, swaps = 0, shotsAgainst = 0;
        float soundPeak = 0, peakSpeed = 0, longestFrame = 0, damageTaken = 0;
        double drawMs = 0, stepMs = 0, pointsMs = 0, openingMs = 0;  // opening: from the call until the place can be played
        Vec3 handMin{1e9f, 1e9f, 1e9f}, handMax{-1e9f, -1e9f, -1e9f};
    } measures;

    bool testReloaded = false, testMatchSet = false;
    size_t testStep = 0;
};
