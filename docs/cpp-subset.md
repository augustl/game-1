# C++ subset

**Write the simulation as plain data and named free functions. Run [`./lint`](../lint) before handing off C++ changes.** We use C++20 for type checks, value semantics and automatic resource cleanup. The [snapshot contract](architecture.md#one-owner-for-game-state) lets the display keep an old state while the simulation advances.

## Run the checks

Install Python 3, the [native build dependencies](../README.md#build-and-test) and clang-tidy from LLVM 23. On macOS use `brew install llvm@23`. The script checks the usual Homebrew locations and the search path. To select a specific binary set `CLANG_TIDY` to its path. We pin the major version because Clang's [query checks](https://clang.llvm.org/extra/clang-tidy/QueryBasedCustomChecks.html) are experimental.

| Command | Result |
| --- | --- |
| `./lint` | Tests the rules and fails on any diagnostic. |
| `./lint --all` | Same full check as `./lint`. |
| `./lint --test` | Checks only the accepted and rejected examples. Requires no SDL or CMake build. |

The script asks CMake for the native Release compile commands in `build-lint/`. Use a Makefile or Ninja generator. It checks the game's C++ sources, tests and the headers they include. A shared header produces one report per location and rule. Browser-only code and inactive preprocessor branches are outside this scan. Running `./run` or `./test` does not require clang-tidy.

## Make changes visible to the caller

Pass small values directly. Borrow larger inputs with `const T&` or a read-only span. Prefer returning an updated value. When a function needs to change a caller's object in place, use a pointer.

```cpp
double mass(const Vehicle& truck);
Vehicle accelerate(Vehicle truck, double force, double seconds);
void release_brake(Vehicle* truck);

truck = accelerate(truck, force, dt);
release_brake(&truck);
```

Use explicit names such as `vec_add` and `vec_scale` for new math functions. Give different operations distinct names. Keep loops and control flow easy to follow. Use `auto` where the initializer makes the type clear.

Initialize every variable. Use `T value{};`, designated initializers and simple constant field defaults. Use a named function for setup that needs inputs or can fail. Keep loading, clocks, random seeds, SDL and GPU calls outside `update` and `prepare`.

## Choose storage by lifetime

Use `constexpr`, `enum class`, `static_assert`, standard math functions and range-based loops. Use `std::array` for fixed collections, `std::optional` for absence and `std::span` or `std::string_view` for borrowed data whose owners outlive the view. Use `std::string` and `std::vector` when owned, variable-size storage is needed.

Keep world definitions separate from changing state. Refer to persistent objects by stable ID. Prefer trivially copyable records for ordinary simulation data. The [flight tests](../tests/flight.cpp) check this for vehicles, pallets and maintenance. A raw pointer can pass that check, so review references and lifetimes separately.

Keep resource ownership at the boundary. Use `std::unique_ptr` for a single owner and `std::shared_ptr<const T>` for immutable data that readers can retain. The [snapshot exchange](../src/simulation.hpp) owns synchronization. Allow thread, lock and clock types there and in platform code. The [content module](../src/content.hpp) publishes immutable hull textures so readers can retain an earlier surface during washing.

## What the linter checks

The [configuration](../.clang-tidy) uses Clang's syntax tree. Each rule applies at the declaration or expression, including in project headers.

- Use public structs. Checks reject classes, inheritance, non-public sections, member functions and operator definitions. Defaulted equality is allowed. Display and playback code can define constructors, destructors and deleted operations for resource ownership.
- Use scoped enums and concrete types. Checks flag function, class and alias templates, concepts, capturing lambdas, coroutines, dynamic casts and mutable lvalue reference parameters. The lint compiler runs with RTTI disabled.
- Checks flag direct uses of `new`, `delete`, common C allocation functions, mutable globals and some uninitialized locals. They also flag declarations of `std::function`, `std::move_only_function` and `std::any`.
- Keep exceptions in loading and platform implementations. Keep smart pointers, threads and locks in the resource modules listed in the configuration or in test drivers. Checks cover direct declarations of the listed types, including aliases resolved by Clang.

Review ordinary function overloads, macros, other library types, nested ownership, hidden allocation and dependencies by hand. Use the [headless tests](../test) to check replay, input consumption and snapshot lifetime. Lint cannot establish memory safety or prove that a function has no side effects.

When changing a rule, add a valid case to [allowed.cpp](../tests/lint/allowed.cpp) and a violation to [rejected.cpp](../tests/lint/rejected.cpp). Put the expected check name after `//` on the offending line. Run `./lint --test` and then `./lint`.
