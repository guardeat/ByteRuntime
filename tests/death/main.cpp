// Runs the death test case named by the first argument. A case that returns did not abort: exit code 1, which
// expect_abort.cmake reports as a failure.

#include "cases.hpp"

#include <array>
#include <cstdio>
#include <string_view>

namespace {

struct DeathCase {
    std::string_view name;
    void (*run)();
};

namespace death = bytee::tests::death;

constexpr std::array k_cases{
    DeathCase{"assert_failure", death::assert_failure},
    DeathCase{"parallel_for_empty_ranges", death::parallel_for_empty_ranges},
#ifdef BYTEE_RUNTIME_TEST_PHYSICS
    DeathCase{"dynamic_body_with_parent", death::dynamic_body_with_parent},
    DeathCase{"body_without_transform", death::body_without_transform},
#endif
#ifdef BYTEE_RUNTIME_TEST_ANIM
    DeathCase{"attached_to_no_character", death::attached_to_no_character},
#endif
#ifdef BYTEE_RUNTIME_TEST_RENDER
    DeathCase{"light_without_transform", death::light_without_transform},
    DeathCase{"mesh_without_transform", death::mesh_without_transform},
#endif
#ifdef BYTEE_RUNTIME_TEST_SKINNING
    DeathCase{"skinned_mesh_without_character", death::skinned_mesh_without_character},
    DeathCase{"skinned_mesh_without_skin", death::skinned_mesh_without_skin},
    DeathCase{"skin_of_another_skeleton", death::skin_of_another_skeleton},
#endif
    DeathCase{"destroy_twice", death::destroy_twice},
    DeathCase{"parent_without_transform", death::parent_without_transform},
    DeathCase{"parent_with_zero_scale", death::parent_with_zero_scale},
    DeathCase{"parent_below_child", death::parent_below_child},
    DeathCase{"parent_of_itself", death::parent_of_itself},
};

} // namespace

int main(int argc, char** argv) {
    const std::string_view name = argc == 2 ? std::string_view{argv[1]} : std::string_view{};
    for (const DeathCase& death_case : k_cases) {
        if (death_case.name == name) {
            death_case.run();
            return 1;
        }
    }
    std::fprintf(stderr, "usage: bytee_runtime_death_tests <case>; unknown case '%.*s'\n",
                 static_cast<int>(name.size()), name.data());
    return 2;
}
