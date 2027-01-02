// What is kept of Jett while a place is open, and her lessons, which are spots of the room.
#pragma once
#include "trainer/areas.h"
#include "trainer/jett_plan.h"
#include "trainer/ledges.h"
#include "trainer/places.h"
#include "trainer/shelf.h"
#include "trainer/spot_finder.h"
#include "trainer/spots.h"
#include <future>
#include <memory>

namespace trainer {

struct JettGuide {
    JettPlan plan;
    Areas areas;
    KnownPlaces places;
    std::future<KnownPlaces> reading;
    bool asked = false, readsAreas = false, known = false, spread = false;
    // the last look ahead
    double planned = 0;
    DashPlan dash;
    SmokePlan smoke;
    int seen = 0;
    // what was done last, to keep it
    struct Done {
        Vec3 stand;
        float yaw = 0, pitch = 0;
        std::vector<Vec3> smokes;
        std::optional<Vec3> land;
        double at = 0;
        int lastSmoke = 0, lastCloud = 0, waiting = 0;
        bool dashing = false, up = false;
    } done;
    Shelf<Spots> shelf;
    std::unique_ptr<SpotFinder> finder;
    std::unique_ptr<LedgeFinder> ledges;
    bool ledgesDone = false;
    std::vector<Spot> tries;  // a ledge to try in the next frame
};

struct JettLesson { const char *id, *title, *what; };
const std::vector<JettLesson>& jettLessons();
std::optional<Spot> jettLesson(const std::string& id, const World& room);

}
