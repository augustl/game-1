#pragma once
#include "flight.hpp"

struct Course {
    const char *code, *title;
    ShipRating needs, awards;
};
constexpr std::array courses{
    Course{"F1", "PALLET SHUTTLE", ShipRating::None, ShipRating::None},
    Course{"T1", "MAINTENANCE BAYS", ShipRating::None, ShipRating::T},
    Course{"C1", "STATION KEEPING", ShipRating::None, ShipRating::C},
    Course{"C2", "FULL TURN + LAND", ShipRating::None, ShipRating::C},
    Course{"B1", "ORBITAL CAPTURE", ShipRating::C, ShipRating::B},
    Course{"A1", "TRANSFER BRAKING", ShipRating::B, ShipRating::A},
    Course{"A2", "HOME APPROACH", ShipRating::B, ShipRating::A}
};
static_assert(courses.size() == size_t(Lesson::Count));
inline bool unlocked(Lesson lesson, Licence licence) {
    return licence.ship >= courses[size_t(lesson)].needs;
}

constexpr Vec taxiStart{-8,0,12}, taxiGate{8,0,-10}, taxiBay{8,0,12};
constexpr double taxiGateHalfWidth = 4;

inline bool inExercise(Session session) {
    return session == Session::Ready || session == Session::Running;
}

inline const State &controlledVehicle(const State &s) {
    const auto &t = s.training;
    return inExercise(t.session) && !t.paused ? t.worlds.front() : s;
}

struct TrainingView {
    Session session{};
    Lesson lesson{};
    std::bitset<courses.size()> passed{};
    std::string_view objective{}, hint{}, result{};
    double time{}, resultTime{}, progress{}, speed{}, height{}, throttle{}, power{}, spin{}, degrees{}, gap{};
    Vec position{}, pallet{};
    Rotation attitude{}, palletYaw{};
    bool paused{}, parking{}, reached{}, carried{}, armed{}, reversing{}, moving{};
    bool operator==(const TrainingView &) const = default;
};
inline bool liveExercise(const TrainingView &view) { return inExercise(view.session) && !view.paused; }
inline bool schoolDesktop(const TrainingView &view) { return view.session != Session::Off && !liveExercise(view); }
void train(State *s, const Controls &c);
TrainingView trainingView(const Training &t);
