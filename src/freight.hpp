#pragma once
#include "flight.hpp"

// Warehouse coordinates in metres. All counter fronts face the loading floor.
constexpr Vec badge{5.28, 1.40, -2.78}, tray{6.49, 1.09, -2.92};
constexpr Vec shelf(int i) { return {-5.85 + (i - 1) * .78, 1.16, -2.92}; }
constexpr Vec cellSocket{2.12, 1.68, hatch + .18};
constexpr Vec rack(int i) { return {3.93 + i * .55, 1.06, -3.42}; }
constexpr Vec cartonHalf{.255, .145, .19};
constexpr std::string_view clerk(Depot site) { return site == Depot::Central ? "S. ITO" : "M. DAHL"; }
constexpr std::string_view exchangeBin(Item item, Depot site) {
    if (item == Item::Samples) return site == Depot::Central ? "DESK TRAY" : "C-1-02";
    return site == Depot::Central ? "IN-01" : "OUT-01";
}
inline std::string pickBin(const WorkOrder &job, bool floorStart = false) {
    if (job.item == Item::Pump) return floorStart ? "OUT-02" : binAddress(pumpBin);
    return std::string(exchangeBin(job.item, job.target == Depot::Central ? Depot::NorthRidge : Depot::Central));
}
constexpr std::string_view dropBin(const WorkOrder &job) {
    return job.item == Item::Pump ? "IN-01" : exchangeBin(job.item, job.target);
}
inline bool paid(const Phone &p) { return p.order && p.signedReceipt; }
inline bool scanning(const Phone &p) { return p.held && p.app == App::Wms && p.page == PhonePage::Scanner; }

inline bool matchedLabel(const Phone &p) {
    return p.order && p.verified && !p.pickedUp && !paid(p) && p.scanCode == p.order->waybill;
}

Switch freightHit(Vec eye, Vec ray);
void moveLeads(State *s);
void handleFreight(State *s, const Controls &c);
void usePhone(State *s, PhoneAction action);
