#pragma once

// Death test cases: each one commits a programmer error that must abort with an assert report (tests/CMakeLists.txt
// lists every case with the report it expects). No includes on purpose: assert_failure.cpp includes nothing but
// config.hpp (it forces asserts on).

namespace bytee::tests::death {

// The assert macro itself (assert_failure.cpp).
void assert_failure();

// The job pool (jobs_misuse.cpp).
void parallel_for_empty_ranges();

// The physics connection (physics_misuse.cpp).
void dynamic_body_with_parent();
void body_without_transform();

// The animation connection (animation_misuse.cpp).
void attached_to_no_character();

// The rendering connection (render_misuse.cpp).
void light_without_transform();
void mesh_without_transform();

// Skinned meshes (skinning_misuse.cpp).
void skinned_mesh_without_character();
void skinned_mesh_without_skin();
void skin_of_another_skeleton();

// The scene (scene_misuse.cpp).
void destroy_twice();
void parent_without_transform();
void parent_with_zero_scale();
void parent_below_child();
void parent_of_itself();

} // namespace bytee::tests::death
