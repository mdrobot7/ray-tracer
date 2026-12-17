#pragma once
#include "boundingBox.hpp"
#include "color.hpp"
#include "primitive.hpp"
#include "ray.hpp"
#include "vector.hpp"
#include "yaml-cpp/yaml.h"

/**
 * Instance of a Primitive. The leaf node of the
 * top-level BVH. Handles transformations of primitives.
 */
class Instance
{
  public:
    Instance(Instance &&copy_from) noexcept;
    Instance(const YAML::Node &node, object::Primitive &primitive);

    constexpr Instance &operator=(const Instance &copy_from)
    {
        mMatrix    = copy_from.mMatrix;
        mMatrixInv = copy_from.mMatrixInv;
        mPrimitive = copy_from.mPrimitive;
        mBbox      = copy_from.mBbox;
        return *this;
    }

    /**
     * @brief Collide a ray with this primitive instance.
     *
     * Transforms the incoming ray into mPrimitive's coordinate space
     * and tests for collision.
     *
     * @param incoming Incoming ray
     * @param t Time t of collision with the object. Always > 0.
     * @param color Color of the object at the collision point.
     * @return enum Collision Type of collision that occurred
     */
    enum object::Primitive::Collision collide(Ray &incoming, float &t, Color &color) const;

    /**
     * @brief Get this Instance's bounding box.
     */
    const BoundingBox &getBoundingBox() const;

  private:
    Matrix             mMatrix;
    Matrix             mMatrixInv;
    object::Primitive *mPrimitive;
    BoundingBox        mBbox;

    /**
     * @brief Populate the bounding box for this instance.
     */
    void updateBoundingBox();
};
