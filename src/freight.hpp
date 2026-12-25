#pragma once
#include "flight.hpp"

// Warehouse coordinates in metres. All counter fronts face the loading floor.
constexpr Vec badge{5.28, 1.40, -2.78}, tray{6.49, 1.09, -2.92};
constexpr Vec shelf(int i) { return {-5.85 + (i - 1) * .78, 1.16, -2.92}; }
constexpr Vec cellSocket{2.12, 1.68, hatch + .18};
constexpr Vec rack(int i) { return {3.93 + i * .55, 1.06, -3.42}; }
constexpr Vec cartonHalf{.255, .145, .19};
constexpr std::string_view clerk(Depot site) { return site == Central ? "S. ITO" : "M. DAHL"; }
constexpr std::string_view pickBin(Item item) {
    return item == Item::Pump ? "A-12-2" : item == Item::Valve ? "B-24-3" : "C-06-2";
}
constexpr std::string_view dropBin(Item item) { return item == Item::Samples ? "DESK TRAY" : "A-12-1"; }
inline bool paid(const Phone &p) { return p.order && p.paid[int(p.order->item)]; }
inline bool scanning(const Phone &p) { return p.held && p.page == PhonePage::Scanner; }

Switch freightHit(Vec eye, Vec ray);
void handleFreight(State &s, const Controls &c);
void usePhone(State &s, PhoneAction action);
