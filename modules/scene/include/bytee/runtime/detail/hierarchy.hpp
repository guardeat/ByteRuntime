#pragma once

// Who belongs to whom: parents and children of entities (docs/architecture.md §4).
//
// Kept outside the world, in a table indexed by Entity::index, so links survive an entity being destroyed directly in
// the world (ByteECS has no hook for that). Such an entity's descendants are orphans; sweep() finds them. A node
// stores its whole Entity: when an index is reused before the sweep, the generation tells the two entities apart.

#include <bytee/ecs/world.hpp>

#include <concepts>
#include <cstddef>
#include <cstdint>
#include <iterator>
#include <optional>
#include <span>
#include <vector>

namespace bytee::runtime::detail {

class Hierarchy {
public:
    class Children;

private:
    static constexpr uint32_t k_none = ecs::Entity::k_invalid_index;

    // One per entity that has or had relatives; other slots are empty (an invalid entity). Links are slot indices.
    struct Node {
        ecs::Entity entity;
        uint32_t parent = k_none;
        uint32_t first_child = k_none;
        uint32_t last_child = k_none;
        uint32_t previous = k_none; // sibling
        uint32_t next = k_none;     // sibling
        bool orphan = false;        // its parent was destroyed, and the parent's slot is already used by another entity
    };

    std::vector<Node> nodes_; // by Entity::index

    // Slots, parents before children. Only a new link can break the order; whatever was unlinked or emptied since it
    // was built is skipped when it is read.
    std::vector<uint32_t> order_;
    bool order_is_current_ = true;

public:
    // Makes `child` the last child of `parent`; does nothing if it is a child of `parent` already. An orphan given a
    // parent is saved. Both are alive, and `parent` is not `child` or below it (asserted).
    void set_parent(ecs::Entity child, ecs::Entity parent);
    // Makes `child` a root. Saves an orphan.
    void clear_parent(ecs::Entity child);

    // Until the next sweep() these may name entities already destroyed in the world.
    [[nodiscard]] std::optional<ecs::Entity> parent(ecs::Entity entity) const noexcept;
    [[nodiscard]] Children children(ecs::Entity entity) const noexcept; // in the order they were added
    [[nodiscard]] bool is_ancestor(ecs::Entity ancestor, ecs::Entity entity) const noexcept;
    // Whether its parent was destroyed and another entity took the parent's index (else parent() still names it).
    [[nodiscard]] bool is_orphan(ecs::Entity entity) const noexcept;

    // Forgets `entity` and everything below it, appending all of them to `removed`, parents first. Some may be
    // destroyed already.
    void take_subtree(ecs::Entity entity, std::vector<ecs::Entity>& removed);
    // take_subtree() for every entity that is no longer alive in `world` and for every orphan.
    void sweep(const ecs::World& world, std::vector<ecs::Entity>& removed);

    // Calls `function(child, parent)` for every entity with a parent, parents before their children.
    template <class Function_>
        requires std::invocable<Function_&, ecs::Entity, ecs::Entity>
    void for_each_child(Function_&& function) {
        for (const uint32_t slot : order()) {
            const Node& node = nodes_[slot];
            if (node.parent != k_none) {
                function(node.entity, nodes_[node.parent].entity);
            }
        }
    }

private:
    [[nodiscard]] const Node* find(ecs::Entity entity) const noexcept;
    // Makes the slot `entity`'s, turning the children of a destroyed entity still in it into orphans.
    void claim(ecs::Entity entity);
    void append_child(uint32_t parent, uint32_t child) noexcept;
    void unlink(uint32_t slot) noexcept;                                                 // from its parent
    [[nodiscard]] uint32_t next_in_subtree(uint32_t slot, uint32_t root) const noexcept; // parents first
    [[nodiscard]] std::span<const uint32_t> order();
};

// The children of one entity. Valid until the hierarchy changes.
class Hierarchy::Children {
public:
    class Iterator {
    public:
        using value_type = ecs::Entity;
        using difference_type = std::ptrdiff_t;

    private:
        const Node* nodes_ = nullptr;
        uint32_t slot_ = k_none;

    public:
        Iterator() = default;
        Iterator(const Node* nodes, uint32_t slot) noexcept
            : nodes_(nodes)
            , slot_(slot) {}

        [[nodiscard]] ecs::Entity operator*() const noexcept { return nodes_[slot_].entity; }
        Iterator& operator++() noexcept {
            slot_ = nodes_[slot_].next;
            return *this;
        }
        Iterator operator++(int) noexcept {
            const Iterator before = *this;
            ++*this;
            return before;
        }
        [[nodiscard]] friend bool operator==(const Iterator&, const Iterator&) = default;
    };

private:
    const Node* nodes_ = nullptr;
    uint32_t first_ = k_none;

public:
    Children(const Node* nodes, uint32_t first) noexcept
        : nodes_(nodes)
        , first_(first) {}

    [[nodiscard]] Iterator begin() const noexcept { return {nodes_, first_}; }
    [[nodiscard]] Iterator end() const noexcept { return {nodes_, k_none}; }
    [[nodiscard]] bool empty() const noexcept { return first_ == k_none; }
};

static_assert(std::forward_iterator<Hierarchy::Children::Iterator>);

} // namespace bytee::runtime::detail
