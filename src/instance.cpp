#include "instance.hpp"
#include "boundingBox.hpp"

Instance::Instance(Instance &&copy_from) noexcept
    : mMatrix(copy_from.mMatrix), mPrimitive(copy_from.mPrimitive), mBbox(copy_from.mBbox)
{
}

Instance::Instance(const YAML::Node &node, object::Primitive &primitive) : mPrimitive(primitive)
{
    mMatrix = Matrix(node["origin"] ? node["origin"].as<Vector>() : Vector(1, 1, 1),
                     node["rotation"] ? node["rotation"].as<Vector>() : Vector(1, 1, 1),
                     node["scale"] ? node["scale"].as<Vector>() : Vector(1, 1, 1));
    updateBoundingBox();
}

enum object::Primitive::Collision Instance::collide(Ray &incoming, float &t, Color &color) const
{
    Ray                               temp = Ray(incoming);
    enum object::Primitive::Collision collision;

    // Transform ray into Primitive's coordinate space
    mMatrix.mul(temp.mOrigin);
    mMatrix.mul_no_trans(temp.mDir);

    // Collide transformed ray with primitive.
    return mPrimitive.collide(temp, t, color);
}

const BoundingBox &Instance::getBoundingBox() const
{
    return mBbox;
}

void Instance::updateBoundingBox()
{
    BoundingBox &primBoundingBox = mPrimitive.mBoundingBox;
    Vector       minCorner       = Vector(primBoundingBox.mIntersections[V_X][0],
                              primBoundingBox.mIntersections[V_Y][0],
                              primBoundingBox.mIntersections[V_Z][0]);
    Vector       maxCorner       = Vector(primBoundingBox.mIntersections[V_X][1],
                              primBoundingBox.mIntersections[V_Y][1],
                              primBoundingBox.mIntersections[V_Z][1]);

    mMatrix.mul(minCorner);
    mMatrix.mul(maxCorner);

    mBbox = BoundingBox(minCorner[V_X],
                        maxCorner[V_X],
                        minCorner[V_Y],
                        maxCorner[V_Y],
                        minCorner[V_Z],
                        maxCorner[V_Z]);
}
