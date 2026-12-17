#include "bvh.hpp"
#include "boundingBox.hpp"
#include "color.hpp"
#include "instance.hpp"

#include <algorithm>

BoundingVolumeHierarchy::BoundingVolumeHierarchy()
{
    mInstance = nullptr;
    mLeft     = nullptr;
    mRight    = nullptr;
}

BoundingVolumeHierarchy::BoundingVolumeHierarchy(std::vector<Instance> &instances)
    : BoundingVolumeHierarchy(instances, 0, instances.size())
{
}

BoundingVolumeHierarchy::BoundingVolumeHierarchy(std::vector<Instance> &instances, size_t start,
                                                 size_t end)
{
    // See ray tracing in one weekend, their implementation is pretty smart.
    // Just modifying it so it fits how I have the rest of my system set up.
    mInstance = nullptr;
    mLeft     = nullptr;
    mRight    = nullptr;

    // Find the longest axis
    mBbox = instances[start].getBoundingBox();
    for (size_t i = start + 1; i < end; i++)
    {
        mBbox.merge(instances[i].getBoundingBox());
    }
    int range = end - start;

    // Go down the tree, generating nodes and assigning bounding boxes
    if (range == 1)
    {
        mInstance = &instances[start];
        // Bounding box already set
    }
    else if (range == 2)
    {
        mLeft  = new BoundingVolumeHierarchy(instances[start]);
        mRight = new BoundingVolumeHierarchy(instances[start + 1]);
    }
    else
    {
        // Recurse into each half of the BVH, split by object number along
        // the longest axis.

        // Can't pass args to std::sort callback, so we're doing this
        int  axis       = mBbox.largestAxis();
        auto comparator = (axis == V_X)   ? BoundingVolumeHierarchy::compare_x
                          : (axis == V_Y) ? BoundingVolumeHierarchy::compare_y
                                          : BoundingVolumeHierarchy::compare_z;

        std::sort(std::begin(instances) + start, std::begin(instances) + end, comparator);
        mLeft  = new BoundingVolumeHierarchy(instances, start, start + range / 2);
        mRight = new BoundingVolumeHierarchy(instances, start + range / 2, end);
    }
}

BoundingVolumeHierarchy::BoundingVolumeHierarchy(Instance &instance)
{
    mInstance = &instance;
    mBbox     = instance.getBoundingBox();
    mLeft     = nullptr;
    mRight    = nullptr;
}

BoundingVolumeHierarchy::~BoundingVolumeHierarchy()
{
    destroySubtree(this);
}

object::Primitive::Collision BoundingVolumeHierarchy::intersects(const Ray &incoming, Ray &outgoing,
                                                                 float &t, Color &color)
{
    // Traverse down any nodes that intersect the ray
    // (regardless of what side of the tree they're on).
    // If a leaf node is reached run the intersection test
    // and record the results.
    //
    // As you traverse, ignore any nodes with a farther
    // intersection than the one you already have. If you
    // find one closer you have to go all the way down until
    // you get a miss on the bounding volume or you reach
    // a primitive.

    object::Primitive::Collision collision = object::Primitive::Collision::MISSED;
    if (mInstance)
    {
        // Reached a leaf
        Ray   thisIncoming = Ray(incoming);
        float thisT        = t;
        Color thisColor    = Color(color);
        collision          = mInstance->collide(thisIncoming, thisT, thisColor);
        if (collision != object::Primitive::Collision::MISSED && thisT < t && thisT > sMinT)
        {
            // We hit something closer than our current mark, so remember it
            outgoing = Ray(thisIncoming);
            t        = thisT;
            color    = Color(thisColor);
            return collision;
        }
        return object::Primitive::Collision::MISSED;
    }

    float tLeft, tRight;
    bool  intLeft  = mLeft->mBbox.intersectsBox(incoming, tLeft);
    bool  intRight = mRight->mBbox.intersectsBox(incoming, tRight);

    if (intLeft)
    {
        collision = mLeft->intersects(incoming, outgoing, t, color);
    }
    if (intRight)
    {
        Ray                          thisOutgoing = Ray();
        float                        thisT        = t;
        Color                        thisColor    = Color(color);
        object::Primitive::Collision rightCollision =
            mRight->intersects(incoming, thisOutgoing, thisT, thisColor);
        if (rightCollision != object::Primitive::Collision::MISSED && thisT < t)
        {
            outgoing  = Ray(thisOutgoing);
            t         = thisT;
            color     = Color(thisColor);
            collision = rightCollision;
        }
    }
    return collision;
}

void BoundingVolumeHierarchy::destroySubtree(BoundingVolumeHierarchy *subtree)
{
    if (subtree->mLeft)
    {
        destroySubtree(subtree->mLeft);
    }
    if (subtree->mRight)
    {
        destroySubtree(subtree->mRight);
    }
}

bool BoundingVolumeHierarchy::compare_x(const Instance &a, const Instance &b)
{
    return BoundingBox::compare(a.getBoundingBox(), b.getBoundingBox(), V_X);
}

bool BoundingVolumeHierarchy::compare_y(const Instance &a, const Instance &b)
{
    return BoundingBox::compare(a.getBoundingBox(), b.getBoundingBox(), V_Y);
}

bool BoundingVolumeHierarchy::compare_z(const Instance &a, const Instance &b)
{
    return BoundingBox::compare(a.getBoundingBox(), b.getBoundingBox(), V_Z);
}
