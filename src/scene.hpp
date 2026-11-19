#pragma once
#include "instance.hpp"
#include "perlin.hpp"
#include "primitive.hpp"
#include "ray.hpp"
#include "stb.hpp"
#include "tiny_obj_loader.h"
#include "vector.hpp"
#include "yaml-cpp/yaml.h"
#include <string>
#include <unordered_map>
#include <vector>

/**
 * aspectRatio x 1 "unit" image plane. Origin vector points to the center
 * of the image plane, front and top determine orientation. Focal length
 * sets how far the "pinhole" is behind the image plane.
 */
class Camera
{
  public:
    Matrix mMatrix;
    float  mLensDiskDiameter; // Diameter of the defocus disk

    Vector mPinhole; // Location of the pinhole camera/defocus disk

    // Image plane origin (top left). Width and height of one pixel (height pointing down)
    Vector mPlaneOrigin, mPlaneWidth, mPlaneHeight;

    Camera();
    Camera(const Vector &origin, const Vector &rotation, float focalLength, float defocusAngle,
           float emissiveGain); // Origin is center of image plane
    Camera(const YAML::Node &node);

    /**
     * @brief Set the camera resolution, which sets up the image plane
     * and camera aspect ratio.
     *
     * @param width Image width, pixels
     * @param height Image height, pixels
     */
    void setResolution(int width, int height);

    /**
     * @brief Get a vector coming from a particular pixel in the image
     * plane specified by x, y, accounting for defocus blur. Origin is in
     * the top left corner, Y points down.
     *
     * @param y Y-index in the image plane
     * @param x X-index in the image plane
     * @param ray Ray to populate
     */
    void getRay(int y, int x, Ray &ray);
};

class Scene
{
  public:
    Camera mCamera;

    // List of instances
    std::vector<Instance> mInstances;

    // List of primitives. Must be unique_ptr otherwise polymorphism breaks
    std::vector<std::unique_ptr<object::Primitive>> mPrimitives;

    // Map of paths to OBJ file readers
    std::unordered_map<std::string, tinyobj::ObjReader> mObjReaders;

    // Map of paths to texture image readers
    std::unordered_map<std::string, STBImage> mTextures;

    Perlin mPerlin;

    Scene();
    ~Scene();

    /**
     * @brief Load the scene data from a YAML file and
     * populate all of the objects at their correct coordinates.
     *
     * @param sceneYamlPath
     */
    void load(std::string sceneYamlPath);

  private:
    // Load each component of the YAML
    void loadTextures(const YAML::Node &textures);
    void loadModels(const YAML::Node &models);
    void loadPrimitives(const YAML::Node &primitives);
    void loadInstances(const YAML::Node &instances, const YAML::Node &primitives);
};
