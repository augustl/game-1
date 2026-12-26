#pragma once
#include "flight.hpp"

struct Course {
    const char *code, *title;
    FlightRating needs, awards;
};
constexpr std::array courses{
    Course{"F1", "PALLET SHUTTLE", FlightRating::None, FlightRating::None},
    Course{"C1", "STATION KEEPING", FlightRating::None, FlightRating::C},
    Course{"C2", "FULL TURN + LAND", FlightRating::None, FlightRating::C},
    Course{"B1", "ORBITAL CAPTURE", FlightRating::C, FlightRating::B},
    Course{"A1", "TRANSFER BRAKING", FlightRating::B, FlightRating::A},
    Course{"A2", "HOME APPROACH", FlightRating::B, FlightRating::A}
};
static_assert(courses.size() == size_t(Lesson::Count));
inline bool unlocked(Lesson lesson, Licence licence) {
    return licence.flight >= courses[size_t(lesson)].needs;
}

struct TrainingView {
    Session session{};
    Lesson lesson{};
    std::bitset<courses.size()> passed{};
    std::string_view objective{}, hint{}, result{};
    double time{}, resultTime{}, progress{}, speed{}, height{}, throttle{}, power{}, spin{}, degrees{}, gap{};
    Vec position{}, pallet{};
    Rotation attitude{}, palletYaw{};
    bool carried{}, armed{}, reversing{}, moving{};
    bool operator==(const TrainingView &) const = default;
};
void train(State &s, const Controls &c);
TrainingView trainingView(const Training &t);
