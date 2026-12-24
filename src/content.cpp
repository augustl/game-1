#include "content.hpp"
#include "freighter.hpp"
#include <toml.h>
#include <algorithm>
#include <cstdlib>
#include <fstream>
#include <iterator>
#include <stdexcept>

namespace {
void checkKeys(toml_table_t *table, std::initializer_list<std::string_view> keys) {
    for (int i = 0; const char *key = toml_key_in(table, i); ++i)
        if (std::find(keys.begin(), keys.end(), key) == keys.end())
            throw std::runtime_error(std::string("Unknown field ") + key);
}

std::string field(toml_table_t *table, const char *name) {
    auto value = toml_string_in(table, name);
    if (!value.ok) throw std::runtime_error(std::string("Expected a string for ") + name);
    std::unique_ptr<char, decltype(&std::free)> text(value.u.s, std::free);
    if (!*text.get()) throw std::runtime_error(std::string("Empty field ") + name);
    return text.get();
}

std::string label(toml_table_t *table, const char *name) {
    auto text = field(table, name);
    if (text.size() > 15 || text.find_first_not_of(" ABCDEFGHIJKLMNOPQRSTUVWXYZ0123456789-./") != std::string::npos ||
        text.find_first_not_of(' ') == std::string::npos)
        throw std::runtime_error(std::string("Invalid phone label for ") + name);
    return text;
}

Depot location(std::string_view id, std::string_view DepotSite::*member) {
    for (size_t i = 0; i < depots.size(); ++i)
        if (depots[i].*member == id) return Depot(i);
    throw std::runtime_error("Unknown location " + std::string(id));
}
} // namespace

Shift parseShift(std::string text) {
    char error[256]{};
    std::unique_ptr<toml_table_t, decltype(&toml_free)> root(
        toml_parse(text.data(), error, sizeof(error)), toml_free);
    if (!root) throw std::runtime_error(error);
    checkKeys(root.get(), {"delivery", "dispatchers"});
    auto *job = toml_table_in(root.get(), "delivery");
    if (!job) throw std::runtime_error("Missing [delivery]");
    checkKeys(job, {"origin", "destination", "owner", "cargo", "waybill", "flight_order", "loading_order", "fuel_kg"});
    auto origin = field(job, "origin");
    if (origin != loadingBay) throw std::runtime_error("Unknown loading bay " + origin);
    auto target = location(field(job, "destination"), &DepotSite::pad);
    auto fuel = toml_int_in(job, "fuel_kg");
    if (!fuel.ok || fuel.u.i < 0 || fuel.u.i > cellCapacityKg)
        throw std::runtime_error("fuel_kg must be a whole number within the cell capacity");

    Shift shift{};
    shift.destination = target;
    shift.fuelKg = double(fuel.u.i);
    shift.order = std::make_shared<const WorkOrder>(WorkOrder{
        label(job, "owner"), label(job, "cargo"), label(job, "waybill"),
        label(job, "flight_order"), label(job, "loading_order"),
        loadingBayLabel, depots[target].waybillName, depots[target].padLabel});

    auto *crew = toml_array_in(root.get(), "dispatchers");
    if (!crew && toml_key_exists(root.get(), "dispatchers"))
        throw std::runtime_error("Expected [[dispatchers]]");
    for (int i = 0; crew && i < toml_array_nelem(crew); ++i) {
        auto *person = toml_table_at(crew, i);
        if (!person) throw std::runtime_error("Expected a dispatcher table");
        checkKeys(person, {"workplace", "offset_ticks"});
        auto workplace = field(person, "workplace");
        auto site = location(workplace, &DepotSite::tower);
        auto offset = toml_int_in(person, "offset_ticks");
        if (!offset.ok || offset.u.i < 0 || offset.u.i >= dispatcherCycle)
            throw std::runtime_error("Invalid offset_ticks at " + workplace);
        if (shift.dispatcherOffsets[site])
            throw std::runtime_error("Duplicate dispatcher at " + workplace);
        shift.dispatcherOffsets[site] = int(offset.u.i);
    }
    return shift;
}

const Shift &openingShift() {
    static const Shift shift = [] {
        std::ifstream file(SHIFT_FILE);
        if (!file) throw std::runtime_error("Cannot open " SHIFT_FILE);
        try {
            return parseShift({std::istreambuf_iterator<char>(file), {}});
        } catch (const std::runtime_error &e) {
            throw std::runtime_error(std::string(SHIFT_FILE ": ") + e.what());
        }
    }();
    return shift;
}
