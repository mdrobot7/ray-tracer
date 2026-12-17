#include "instance.hpp"
#include "boundingBox.hpp"

Instance::Instance(Instance &&copy_from) noexcept
    : mMatrix(copy_from.mMatrix), mMatrixInv(copy_from.mMatrixInv),
      mPrimitive(copy_from.mPrimitive), mBbox(copy_from.mBbox)
{
}

Instance::Instance(const YAML::Node &node, object::Primitive &primitive) : mPrimitive(&primitive)
{
    mMatrix = Matrix(node["origin"] ? node["origin"].as<Vector>() : Vector(0, 0, 0),
                     node["rotation"] ? node["rotation"].as<Vector>() : Vector(0, 0, 0),
                     node["scale"] ? node["scale"].as<Vector>() : Vector(1, 1, 1));
    mMatrixInv = mMatrix;
    mMatrixInv.inv(); // Copy then invert
    updateBoundingBox();
}

enum object::Primitive::Collision Instance::collide(Ray &incoming, float &t, Color &color) const
{
    Ray                               temp = Ray(incoming);
    enum object::Primitive::Collision collision;

    // Transform ray into Primitive's coordinate space
    mMatrixInv.mul(temp.mOrigin);
    mMatrixInv.mul_no_trans(temp.mDir);

    // Collide transformed ray with primitive.
    collision = mPrimitive->collide(temp, t, color);

    // Transform result ray back into world coordinates, if needed.
    // Time of collision still applies even after transformation.
    if (collision == object::Primitive::REFLECTED)
    {
        incoming.mOrigin = mMatrix.mul(temp.mOrigin);
        incoming.mDir    = mMatrix.mul_no_trans(temp.mDir);
    }
    return collision;
}

const BoundingBox &Instance::getBoundingBox() const
{
    return mBbox;
}

void Instance::updateBoundingBox()
{
    BoundingBox &primBoundingBox = mPrimitive->mBoundingBox;
    Vector       v               = Vector(primBoundingBox.mIntersections[V_X][0],
                      primBoundingBox.mIntersections[V_Y][0],
                      primBoundingBox.mIntersections[V_Z][0]);
    Vector       minCorner       = {
        std::numeric_limits<float>::infinity(),
        std::numeric_limits<float>::infinity(),
        std::numeric_limits<float>::infinity(),
    };
    Vector maxCorner = {
        -std::numeric_limits<float>::infinity(),
        -std::numeric_limits<float>::infinity(),
        -std::numeric_limits<float>::infinity(),
    };

    // Loop through all corners on the AABB and transform them. Slightly evil algorithm
    for (int i = 0; i < 8; i++)
    {
        v[V_X] = primBoundingBox.mIntersections[V_X][(i & 4) ? 1 : 0];
        v[V_Y] = primBoundingBox.mIntersections[V_Y][(i & 2) ? 1 : 0];
        v[V_Z] = primBoundingBox.mIntersections[V_Z][(i & 1) ? 1 : 0];
        mMatrix.mul(v);

        for (int j = 0; j < 3; j++)
        {
            if (v[j] < minCorner[j])
                minCorner[j] = v[j];
            if (v[j] > maxCorner[j])
                maxCorner[j] = v[j];
        }
    }

    mBbox = BoundingBox(minCorner[V_X],
                        maxCorner[V_X],
                        minCorner[V_Y],
                        maxCorner[V_Y],
                        minCorner[V_Z],
                        maxCorner[V_Z]);
}
