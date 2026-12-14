#include "draft3d/scene/Scene.hpp"

#include <algorithm>
#include <stdexcept>
#include <utility>

#include "draft3d/math/Intersect.hpp"

namespace draft3d {

namespace {

std::optional<float> pickSolid(const Entity& entity, const Mat4& world, const Ray& ray) {
    const auto inverse = world.inverse();
    if (!inverse) {
        return std::nullopt;
    }

    const Ray local{inverse->transformPoint(ray.origin), inverse->transformVector(ray.direction)};
    const Mesh& mesh = entity.mesh();
    if (!intersectRayAabb(local, mesh.bounds())) {
        return std::nullopt;
    }

    std::optional<float> nearest;
    for (std::size_t i = 0; i + 2 < mesh.indices.size(); i += 3) {
        const auto hit = intersectRayTriangle(local, mesh.positions[mesh.indices[i]],
                                              mesh.positions[mesh.indices[i + 1]],
                                              mesh.positions[mesh.indices[i + 2]]);
        if (hit && (!nearest || hit->t < *nearest)) {
            nearest = hit->t;
        }
    }
    return nearest;
}

std::optional<float> pickPolyline(const Entity& entity, const Ray& ray, float tolerance, bool closed) {
    const std::vector<Vec3> points = entity.worldPolylinePoints();
    if (points.size() < 2) {
        return std::nullopt;
    }

    std::optional<float> nearest;
    const std::size_t segmentCount = closed && points.size() > 2 ? points.size() : points.size() - 1;
    for (std::size_t i = 0; i < segmentCount; ++i) {
        const auto closest = closestRaySegment(ray, points[i], points[(i + 1) % points.size()]);
        if (closest.distance <= tolerance && (!nearest || closest.rayT < *nearest)) {
            nearest = closest.rayT;
        }
    }
    return nearest;
}

}  // namespace

EntityId Scene::add(Entity entity) {
    if (entity.id == kNoEntity) {
        entity.id = reserveId();
    }
    const EntityId id = entity.id;
    insert(entities_.size(), std::move(entity));
    return id;
}

void Scene::insert(std::size_t index, Entity entity) {
    if (entity.id == kNoEntity) {
        entity.id = reserveId();
    }
    if (find(entity.id) != nullptr) {
        throw std::invalid_argument("Scene already contains entity " + std::to_string(entity.id));
    }
    nextId_ = std::max(nextId_, entity.id + 1);
    index = std::min(index, entities_.size());
    entities_.insert(entities_.begin() + static_cast<std::ptrdiff_t>(index), std::move(entity));
}

std::optional<Entity> Scene::remove(EntityId id) {
    const auto index = indexOf(id);
    if (!index) {
        return std::nullopt;
    }
    Entity removed = std::move(entities_[*index]);
    entities_.erase(entities_.begin() + static_cast<std::ptrdiff_t>(*index));
    return removed;
}

void Scene::clear() {
    entities_.clear();
    nextId_ = 1;
}

Entity* Scene::find(EntityId id) {
    const auto it = std::find_if(entities_.begin(), entities_.end(), [id](const Entity& e) { return e.id == id; });
    return it == entities_.end() ? nullptr : &*it;
}

const Entity* Scene::find(EntityId id) const {
    const auto it = std::find_if(entities_.begin(), entities_.end(), [id](const Entity& e) { return e.id == id; });
    return it == entities_.end() ? nullptr : &*it;
}

std::optional<std::size_t> Scene::indexOf(EntityId id) const {
    const auto it = std::find_if(entities_.begin(), entities_.end(), [id](const Entity& e) { return e.id == id; });
    if (it == entities_.end()) {
        return std::nullopt;
    }
    return static_cast<std::size_t>(it - entities_.begin());
}

Aabb Scene::bounds() const {
    Aabb box;
    for (const Entity& e : entities_) {
        if (e.visible) {
            box.expand(e.worldBounds());
        }
    }
    return box;
}

Aabb Scene::bounds(std::span<const EntityId> ids) const {
    Aabb box;
    for (const EntityId id : ids) {
        if (const Entity* e = find(id)) {
            box.expand(e->worldBounds());
        }
    }
    return box;
}

std::optional<PickHit> Scene::pick(const Ray& ray, float lineTolerance) const {
    std::optional<PickHit> best;
    for (const Entity& entity : entities_) {
        if (!entity.visible) {
            continue;
        }

        std::optional<float> t;
        if (const auto* polyline = std::get_if<PolylineShape>(&entity.shape())) {
            t = pickPolyline(entity, ray, lineTolerance, polyline->closed);
        } else {
            t = pickSolid(entity, entity.transform.matrix(), ray);
        }

        if (t && (!best || *t < best->t)) {
            best = PickHit{entity.id, *t, ray.at(*t)};
        }
    }
    return best;
}

std::string Scene::uniqueName(std::string_view base) const {
    for (int n = 1;; ++n) {
        std::string candidate = std::string(base) + " " + std::to_string(n);
        const bool taken =
            std::any_of(entities_.begin(), entities_.end(), [&](const Entity& e) { return e.name == candidate; });
        if (!taken) {
            return candidate;
        }
    }
}

}  // namespace draft3d
