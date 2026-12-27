#pragma once
#include "content.hpp"
#include <cstdint>

enum class PhoneAction {
    None, Toggle, Home, Wms, Dialler, Wallet, Store, Rush, Axle, Licence,
    DownloadRush, DownloadAxle, Register, Book,
    CentralLine, RidgeLine, HomeLine, HangUp, Stopwatch, ClearTime,
    Job, Scanner, Gigs, Read, Pickup, AcceptPallet, AcceptParcel, ResumeDispatch
};
enum class App { Wms, Dialler, Store, Wallet, Rush, Axle, Licence, Home };
constexpr std::array launch{PhoneAction::Wms, PhoneAction::Dialler, PhoneAction::Store,
                            PhoneAction::Wallet, PhoneAction::Rush, PhoneAction::Axle, PhoneAction::Licence};

struct Broker {
    const char *name, *trade;
    App app;
    PhoneAction download;
    int offer, required, bonus;
};
constexpr std::array brokers{
    Broker{"RUSH", "EXPRESS PARCELS", App::Rush, PhoneAction::DownloadRush, 1, 1, 60},
    Broker{"AXLE", "CRATE FREIGHT", App::Axle, PhoneAction::DownloadAxle, 0, 3, 120}
};
constexpr int installTicks = 300;
struct Account {
    int downloaded{};
    bool member{};
    bool operator==(const Account &) const = default;
};

struct Contact {
    const char *name, *number, *network;
    PhoneAction dial;
    int connectTicks;
    std::array<const char *,4> message;
};
constexpr std::array contacts{
    Contact{"CENTRAL", "01 440 104", "LUNAR", PhoneAction::CentralLine, 180,
            {"RECEIVING / S. ITO", "CRATES TO IN-01", "CARTONS TO DESK TRAY", "SCAN DESK BADGE FOR PAY"}},
    Contact{"NORTH RIDGE", "02 440 118", "LUNAR", PhoneAction::RidgeLine, 180,
            {"RECEIVING / M. DAHL", "PUMPS TO IN-01", "VALVES TO OUT-01", "SAMPLES TO C-1-02"}},
    Contact{"HOME FREIGHT", "+90 011 880", "ORBITAL RELAY", PhoneAction::HomeLine, 420,
            {"IMPORTS / RECORDED LINE", "NO WALK-IN BOOKINGS", "KEEP SEALS FREE OF DUST", "HAVE WAYBILLS READY"}}
};
struct Call {
    int contact{}, ticks{};
    bool operator==(const Call &) const = default;
};
inline bool ringing(Call call) { return call.ticks < contacts[call.contact].connectTicks; }

struct Payment {
    std::optional<WorkOrder> order{};
    int bonus{};
    bool operator==(const Payment &) const = default;
};

enum class PhonePage { Job, Scanner, Gigs };
// Dispatch issues a work order at the start of a shift. The handset has no telemetry link.
enum class Assignment { Practice, DockTrial, Transfer, Delivery };
struct JobProgress {
    bool verified{}, pickedUp{};
    int bonus{};
    bool operator==(const JobProgress &) const = default;
};
// Every flight rating includes ground handling. Forklifts are independent.
enum class ShipRating { None, T, C, B, A };
struct OperatorId {
    std::string name{"M. VALE"};
    int look{};
    bool operator==(const OperatorId &) const = default;
};
struct Licence {
    ShipRating ship{ShipRating::C};
    bool forklift{true};
    bool flightRevoked{};
    OperatorId holder{};
    bool operator==(const Licence &) const = default;
};

// The warehouse demo starts the CT-4 once. The player can take over during the launch.
constexpr int bootTicks = 156, revealTicks = 96, wmsTapTick = bootTicks + revealTicks + 36;
constexpr int startupTicks = wmsTapTick + 36;

struct Phone {
    Assignment assignment{Assignment::Practice};
    bool held{};
    PhonePage page{assignment == Assignment::Delivery ? PhonePage::Job : PhonePage::Gigs};
    std::optional<WorkOrder> order{};
    Offers offers{};
    std::optional<WorkOrder> dispatch{};
    std::array<JobProgress,3> parked{}; // Unfinished orders other than the one on screen.
    bool floorPickup{}; // Dispatch may issue a floor pickup for the forklift demo.
    bool signedReceipt{};
    int64_t balance{};
    bool verified{}, pickedUp{};
    std::string notice{}, scanCode{};
    Licence licence{};
    App app{assignment == Assignment::Delivery ? App::Wms : App::Home};
    std::array<Account,brokers.size()> accounts{};
    int deliveries{}, bonus{};
    std::array<Payment,4> recent{};
    std::optional<Call> call{};
    bool timing{};
    int elapsed{};
    int startup{startupTicks};
    bool operator==(const Phone &) const = default;
};

inline int pickupBonus(const Phone &p) { return p.pickedUp ? p.bonus : 0; }

inline bool installed(const Phone &p, App app) {
    for (size_t i = 0; i < brokers.size(); ++i)
        if (app == brokers[i].app) return p.accounts[i].downloaded == installTicks;
    return true;
}

inline PhoneAction brokerAction(const Phone &p, size_t i) {
    const auto &b = brokers[i];
    if (!installed(p, b.app) || p.deliveries < b.required) return PhoneAction::None;
    if (!p.accounts[i].member) return PhoneAction::Register;
    return p.offers[b.offer] ? PhoneAction::Book : PhoneAction::None;
}
