#include <array>
#include <optional>
#include <span>
#include <type_traits>

enum class Support { Floor, Forks };
struct Load {
    int kg{};
    Support support{};
    bool operator==(const Load &) const = default;
};
static_assert(std::is_trivially_copyable_v<Load>);

constexpr Load lift(Load load) {
    load.support = Support::Forks;
    return load;
}
void unload(Load *load) { load->support = Support::Floor; }
int mass(const Load &load) { return load.kg; }

int total(std::span<const Load> loads) {
    int kg{};
    for (const Load &load : loads) kg += mass(load);
    return kg;
}

bool example() {
    std::array<Load, 2> loads{Load{.kg = 5}, Load{.kg = 10}};
    std::optional<Load> raised = lift(loads[0]);
    unload(&*raised);
    return *raised == loads[0] && total(loads) == 15;
}
