#include <coroutine>
#include <cstdlib>
#include <functional>
#include <memory>

int balance; // cppcoreguidelines-avoid-non-const-global-variables
enum Support { Floor, Forks }; // custom-scoped-enums
struct Load {
    int kg{};
    int mass() const; // custom-free-functions
    bool operator==(const Load &) const { return false; } // custom-free-functions
};
Load operator+(Load, Load); // custom-free-functions
struct Trailer : Load {}; // custom-plain-data
Load *upcast(Trailer *t) { return dynamic_cast<Load *>(t); } // custom-no-rtti
class Truck {}; // custom-plain-data
struct Hidden { private: int kg; }; // custom-plain-data
struct Engine {
    Engine(); // custom-free-functions
    virtual void start(); // custom-free-functions
};
template<class T> concept HasMass = requires(T t) { t.kg; }; // custom-concrete-types
template<class T> T twice(T t) { return t + t; } // custom-concrete-types
void lift(Load &load); // custom-explicit-mutation
struct Pilot {
    std::function<void()> click; // custom-no-type-erasure
    std::shared_ptr<Load> load; // custom-resource-boundary
};
void example(int kg) {
    int speed; // cppcoreguidelines-init-variables
    auto mass = [kg] { return kg; }; // custom-explicit-inputs
    Load *load = new Load{}; // custom-no-raw-allocation
    delete load; // custom-no-raw-allocation
    void *p = std::malloc(8); // cppcoreguidelines-no-malloc
    std::free(p); // cppcoreguidelines-no-malloc
    throw mass(); // custom-no-exceptions
}

struct Task {
    struct promise_type {
        Task get_return_object(); // custom-free-functions
        std::suspend_never initial_suspend(); // custom-free-functions
        std::suspend_never final_suspend() noexcept; // custom-free-functions
        void return_void(); // custom-free-functions
        void unhandled_exception(); // custom-free-functions
    };
};
Task wait() { co_return; } // custom-no-coroutines
