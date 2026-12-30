#include <bytee/runtime/config.hpp>
#include <bytee/runtime/detail/hierarchy.hpp>

#include <utility>

namespace bytee::runtime::detail {

void Hierarchy::set_parent(ecs::Entity child, ecs::Entity parent) {
    BYTEE_RUNTIME_ASSERT(child != parent && !is_ancestor(child, parent),
                         "set_parent: entity {} cannot be below itself (new parent: {})", child.index, parent.index);
    claim(child);
    claim(parent);
    nodes_[child.index].orphan = false;
    if (nodes_[child.index].parent == parent.index) {
        return;
    }
    unlink(child.index);
    append_child(parent.index, child.index);
}

void Hierarchy::clear_parent(ecs::Entity child) {
    if (find(child) == nullptr) {
        return;
    }
    nodes_[child.index].orphan = false;
    unlink(child.index);
}

std::optional<ecs::Entity> Hierarchy::parent(ecs::Entity entity) const noexcept {
    const Node* node = find(entity);
    if (node == nullptr || node->parent == k_none) {
        return std::nullopt;
    }
    return nodes_[node->parent].entity;
}

Hierarchy::Children Hierarchy::children(ecs::Entity entity) const noexcept {
    const Node* node = find(entity);
    return {nodes_.data(), node == nullptr ? k_none : node->first_child};
}

bool Hierarchy::is_ancestor(ecs::Entity ancestor, ecs::Entity entity) const noexcept {
    for (std::optional<ecs::Entity> above = parent(entity); above; above = parent(*above)) {
        if (*above == ancestor) {
            return true;
        }
    }
    return false;
}

bool Hierarchy::is_orphan(ecs::Entity entity) const noexcept {
    const Node* node = find(entity);
    return node != nullptr && node->orphan;
}

void Hierarchy::take_subtree(ecs::Entity entity, std::vector<ecs::Entity>& removed) {
    if (find(entity) == nullptr) {
        removed.push_back(entity);
        return;
    }
    unlink(entity.index);
    const std::size_t first = removed.size();
    for (uint32_t slot = entity.index; slot != k_none; slot = next_in_subtree(slot, entity.index)) {
        removed.push_back(nodes_[slot].entity);
    }
    for (std::size_t i = first; i < removed.size(); ++i) {
        nodes_[removed[i].index] = Node{};
    }
}

void Hierarchy::sweep(const ecs::World& world, std::vector<ecs::Entity>& removed) {
    for (const uint32_t slot : order()) {
        const Node& node = nodes_[slot];
        if (node.entity.is_valid() && (node.orphan || !world.contains(node.entity))) {
            take_subtree(node.entity, removed);
        }
    }
}

const Hierarchy::Node* Hierarchy::find(ecs::Entity entity) const noexcept {
    if (!entity.is_valid() || entity.index >= nodes_.size() || nodes_[entity.index].entity != entity) {
        return nullptr;
    }
    return &nodes_[entity.index];
}

void Hierarchy::claim(ecs::Entity entity) {
    if (entity.index >= nodes_.size()) {
        nodes_.resize(std::size_t{entity.index} + 1);
    }
    if (nodes_[entity.index].entity.is_valid() && nodes_[entity.index].entity != entity) {
        while (nodes_[entity.index].first_child != k_none) {
            const uint32_t child = nodes_[entity.index].first_child;
            unlink(child);
            nodes_[child].orphan = true;
        }
        unlink(entity.index);
        nodes_[entity.index] = Node{};
    }
    nodes_[entity.index].entity = entity;
}

void Hierarchy::append_child(uint32_t parent, uint32_t child) noexcept {
    const uint32_t last = nodes_[parent].last_child;
    nodes_[child].parent = parent;
    nodes_[child].previous = last;
    (last == k_none ? nodes_[parent].first_child : nodes_[last].next) = child;
    nodes_[parent].last_child = child;
    order_is_current_ = false;
}

void Hierarchy::unlink(uint32_t slot) noexcept {
    Node& node = nodes_[slot];
    if (node.parent == k_none) {
        return;
    }
    const uint32_t parent = std::exchange(node.parent, k_none);
    const uint32_t previous = std::exchange(node.previous, k_none);
    const uint32_t next = std::exchange(node.next, k_none);
    (previous == k_none ? nodes_[parent].first_child : nodes_[previous].next) = next;
    (next == k_none ? nodes_[parent].last_child : nodes_[next].previous) = previous;
}

uint32_t Hierarchy::next_in_subtree(uint32_t slot, uint32_t root) const noexcept {
    if (nodes_[slot].first_child != k_none) {
        return nodes_[slot].first_child;
    }
    while (slot != root && nodes_[slot].next == k_none) {
        slot = nodes_[slot].parent;
    }
    return slot == root ? k_none : nodes_[slot].next;
}

std::span<const uint32_t> Hierarchy::order() {
    if (!order_is_current_) {
        order_.clear();
        for (uint32_t root = 0; root < nodes_.size(); ++root) {
            const Node& node = nodes_[root];
            if (node.parent != k_none || (node.first_child == k_none && !node.orphan)) {
                continue; // not a root, or without relatives
            }
            for (uint32_t slot = root; slot != k_none; slot = next_in_subtree(slot, root)) {
                order_.push_back(slot);
            }
        }
        order_is_current_ = true;
    }
    return order_;
}

} // namespace bytee::runtime::detail
