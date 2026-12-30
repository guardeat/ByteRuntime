#include <bytee/runtime/detail/hierarchy.hpp>

#include <doctest/doctest.h>

#include <algorithm>
#include <cstddef>
#include <map>
#include <optional>
#include <random>
#include <set>
#include <utility>
#include <vector>

namespace ecs = bytee::ecs;
using bytee::runtime::detail::Hierarchy;
using Entities = std::vector<ecs::Entity>;

namespace {

Entities children_of(const Hierarchy& hierarchy, ecs::Entity entity) {
    Entities children;
    for (const ecs::Entity child : hierarchy.children(entity)) {
        children.push_back(child);
    }
    return children;
}

Entities swept(Hierarchy& hierarchy, const ecs::World& world) {
    Entities removed;
    hierarchy.sweep(world, removed);
    return removed;
}

// The rules of the hierarchy in the most obvious form: a parent per child, children in the order they were added.
struct Model {
    std::map<ecs::Entity, std::pair<ecs::Entity, std::size_t>> parents; // child -> parent, when it was added
    std::size_t clock = 0;

    [[nodiscard]] std::optional<ecs::Entity> parent(ecs::Entity entity) const {
        const auto found = parents.find(entity);
        return found == parents.end() ? std::nullopt : std::optional{found->second.first};
    }
    [[nodiscard]] bool is_below(ecs::Entity entity, ecs::Entity ancestor) const {
        for (auto above = parent(entity); above; above = parent(*above)) {
            if (*above == ancestor) {
                return true;
            }
        }
        return false;
    }
    [[nodiscard]] Entities children(ecs::Entity entity) const {
        std::vector<std::pair<std::size_t, ecs::Entity>> found;
        for (const auto& [child, link] : parents) {
            if (link.first == entity) {
                found.emplace_back(link.second, child);
            }
        }
        std::ranges::sort(found);
        Entities children;
        for (const auto& [time, child] : found) {
            children.push_back(child);
        }
        return children;
    }
    void set_parent(ecs::Entity child, ecs::Entity new_parent) {
        if (parent(child) != new_parent) {
            parents[child] = {new_parent, ++clock};
        }
    }
    // Every living entity below one that is dead.
    [[nodiscard]] std::set<ecs::Entity> orphans(const ecs::World& world) const {
        std::set<ecs::Entity> orphans;
        for (const auto& [child, link] : parents) {
            for (std::optional<ecs::Entity> above = link.first; above; above = parent(*above)) {
                if (!world.contains(*above) && world.contains(child)) {
                    orphans.insert(child);
                }
            }
        }
        return orphans;
    }
    void forget_dead(const ecs::World& world) {
        std::erase_if(parents, [&](const auto& entry) {
            return !world.contains(entry.first) || !world.contains(entry.second.first);
        });
    }
};

} // namespace

TEST_CASE("Children keep the order they were added in") {
    ecs::World world;
    Hierarchy hierarchy;
    const ecs::Entity parent = world.create<>();
    const Entities children{world.create<>(), world.create<>(), world.create<>()};
    CHECK(hierarchy.children(parent).empty());
    for (const ecs::Entity child : children) {
        hierarchy.set_parent(child, parent);
    }
    CHECK(children_of(hierarchy, parent) == children);
    CHECK(hierarchy.parent(children[1]) == parent);
    CHECK_FALSE(hierarchy.parent(parent).has_value());

    hierarchy.set_parent(children[0], parent); // already there: keeps its place
    CHECK(children_of(hierarchy, parent) == children);

    hierarchy.clear_parent(children[1]);
    CHECK(children_of(hierarchy, parent) == Entities{children[0], children[2]});
    CHECK_FALSE(hierarchy.parent(children[1]).has_value());
    hierarchy.set_parent(children[1], parent);
    CHECK(children_of(hierarchy, parent) == Entities{children[0], children[2], children[1]});
}

TEST_CASE("A subtree moves with its root") {
    ecs::World world;
    Hierarchy hierarchy;
    const ecs::Entity ship = world.create<>();
    const ecs::Entity harbor = world.create<>();
    const ecs::Entity mast = world.create<>();
    const ecs::Entity flag = world.create<>();
    hierarchy.set_parent(mast, ship);
    hierarchy.set_parent(flag, mast);
    CHECK(hierarchy.is_ancestor(ship, flag));
    CHECK_FALSE(hierarchy.is_ancestor(flag, ship));
    CHECK_FALSE(hierarchy.is_ancestor(ship, ship));

    hierarchy.set_parent(mast, harbor);
    CHECK(hierarchy.children(ship).empty());
    CHECK(hierarchy.is_ancestor(harbor, flag));
    CHECK_FALSE(hierarchy.is_ancestor(ship, flag));
}

TEST_CASE("Taking a subtree removes it from its parent and lists parents first") {
    ecs::World world;
    Hierarchy hierarchy;
    const ecs::Entity root = world.create<>();
    const ecs::Entity arm = world.create<>();
    const ecs::Entity hand = world.create<>();
    const ecs::Entity leg = world.create<>();
    hierarchy.set_parent(arm, root);
    hierarchy.set_parent(leg, root);
    hierarchy.set_parent(hand, arm);

    Entities removed;
    hierarchy.take_subtree(arm, removed);
    CHECK(removed == Entities{arm, hand});
    CHECK(children_of(hierarchy, root) == Entities{leg});
    CHECK_FALSE(hierarchy.parent(hand).has_value());

    removed.clear();
    hierarchy.take_subtree(hand, removed); // without relatives: itself
    CHECK(removed == Entities{hand});
}

TEST_CASE("Descendants of an entity destroyed in the world are swept") {
    ecs::World world;
    Hierarchy hierarchy;
    const ecs::Entity root = world.create<>();
    const ecs::Entity tank = world.create<>();
    const ecs::Entity turret = world.create<>();
    const ecs::Entity barrel = world.create<>();
    hierarchy.set_parent(tank, root);
    hierarchy.set_parent(turret, tank);
    hierarchy.set_parent(barrel, turret);
    CHECK(swept(hierarchy, world).empty());

    world.destroy(tank);
    CHECK(swept(hierarchy, world) == Entities{tank, turret, barrel});
    CHECK(hierarchy.children(root).empty());
    CHECK(swept(hierarchy, world).empty());
}

TEST_CASE("An index reused before the sweep does not hand its children to the new entity") {
    ecs::World world;
    Hierarchy hierarchy;
    const ecs::Entity tank = world.create<>();
    const ecs::Entity turret = world.create<>();
    const ecs::Entity other = world.create<>();
    hierarchy.set_parent(turret, tank);
    world.destroy(tank);
    const ecs::Entity bird = world.create<>();
    REQUIRE(bird.index == tank.index);
    CHECK(hierarchy.children(bird).empty());

    SUBCASE("as a parent") {
        hierarchy.set_parent(other, bird);
        CHECK(children_of(hierarchy, bird) == Entities{other});
        CHECK(swept(hierarchy, world) == Entities{turret});
        CHECK(children_of(hierarchy, bird) == Entities{other});
    }
    SUBCASE("as a child") {
        hierarchy.set_parent(bird, other);
        CHECK(hierarchy.children(bird).empty());
        CHECK(swept(hierarchy, world) == Entities{turret});
        CHECK(hierarchy.parent(bird) == other);
    }
    SUBCASE("the orphan is given a parent in time") {
        hierarchy.set_parent(other, bird);
        hierarchy.set_parent(turret, bird);
        CHECK(swept(hierarchy, world).empty());
        CHECK(children_of(hierarchy, bird) == Entities{other, turret});
    }
    SUBCASE("the orphan is made a root in time") {
        hierarchy.set_parent(other, bird);
        hierarchy.clear_parent(turret);
        CHECK(swept(hierarchy, world).empty());
    }
}

TEST_CASE("The only child of a destroyed entity can become the parent of the entity that took its index") {
    ecs::World world;
    Hierarchy hierarchy;
    const ecs::Entity parent = world.create<>();
    const ecs::Entity child = world.create<>();
    hierarchy.set_parent(child, parent);
    world.destroy(child);
    const ecs::Entity reused = world.create<>();
    REQUIRE(reused.index == child.index);
    hierarchy.set_parent(parent, reused);
    CHECK(hierarchy.parent(parent) == reused);
    CHECK(children_of(hierarchy, reused) == Entities{parent});
    CHECK(swept(hierarchy, world).empty());
}

TEST_CASE("Random changes match a simple model") {
    std::mt19937 random{20261230};
    for (int round = 0; round < 40; ++round) {
        ecs::World world;
        Hierarchy hierarchy;
        Model model;
        Entities alive;
        const auto pick = [&] { return alive[random() % alive.size()]; };

        for (int step = 0; step < 400; ++step) {
            const auto action = random() % 100;
            if (alive.size() < 3 || action < 25) {
                alive.push_back(world.create<>());
            } else if (action < 65) {
                const ecs::Entity child = pick();
                const ecs::Entity parent = pick();
                if (child != parent && !model.is_below(parent, child)) {
                    hierarchy.set_parent(child, parent);
                    model.set_parent(child, parent);
                }
            } else if (action < 73) {
                const ecs::Entity child = pick();
                hierarchy.clear_parent(child);
                model.parents.erase(child);
            } else if (action < 88) {
                const ecs::Entity entity = pick(); // behind the hierarchy's back
                world.destroy(entity);
                std::erase(alive, entity);
            } else {
                const std::set<ecs::Entity> expected = model.orphans(world);
                std::set<ecs::Entity> orphans;
                for (const ecs::Entity entity : swept(hierarchy, world)) {
                    if (world.contains(entity)) {
                        CHECK(orphans.insert(entity).second); // each once
                        world.destroy(entity);
                        std::erase(alive, entity);
                    }
                }
                REQUIRE(orphans == expected);
                model.forget_dead(world);

                std::set<ecs::Entity> placed; // parents come first, and every child exactly once
                hierarchy.for_each_child([&](ecs::Entity child, ecs::Entity parent) {
                    CHECK(model.parent(child) == parent);
                    CHECK((!model.parent(parent) || placed.contains(parent)));
                    CHECK(placed.insert(child).second);
                });
                REQUIRE(placed.size() == model.parents.size());
                for (const ecs::Entity entity : alive) {
                    REQUIRE(hierarchy.parent(entity) == model.parent(entity));
                    REQUIRE(children_of(hierarchy, entity) == model.children(entity));
                }
            }
        }
    }
}
