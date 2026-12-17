#pragma once

#include "boundingBox.hpp"
#include "color.hpp"
#include "instance.hpp"
#include "ray.hpp"
#include <vector>

class BoundingVolumeHierarchy
{
  public:
    // Intersection time must be larger than this, reduces shadow acne
    static constexpr float sMinT = 0.001;

    BoundingVolumeHierarchy();
    BoundingVolumeHierarchy(std::vector<Instance> &instances);
    BoundingVolumeHierarchy(std::vector<Instance> &instances, size_t start, size_t end);
    BoundingVolumeHierarchy(Instance &instance);
    ~BoundingVolumeHierarchy();

    /**
     * @brief Checks if a ray hits a bounding volume. If so,
     * return the Primitive it contains, otherwise NULL.
     *
     * If the BVH is traversed successfully this should return the
     * primitive that was hit.
     *
     * If any level of the BVH results in misses for both the
     * left and right child the method returns NULL.
     */
    object::Primitive::Collision intersects(const Ray &incoming, Ray &outgoing, float &t,
                                            Color &color);

  private:
    BoundingVolumeHierarchy *mLeft;
    BoundingVolumeHierarchy *mRight;

    Instance   *mInstance;
    BoundingBox mBbox;

    void destroySubtree(BoundingVolumeHierarchy *subtree);

    static bool compare_x(const Instance &a, const Instance &b);
    static bool compare_y(const Instance &a, const Instance &b);
    static bool compare_z(const Instance &a, const Instance &b);
};
