#pragma once
#include "boundingBox.hpp"
#include "color.hpp"
#include "perlin.hpp"
#include "ray.hpp"
#include "stb.hpp"
#include "tiny_obj_loader.h"
#include "vector.hpp"
#include "yaml-cpp/yaml.h"
#include <cstdint>
#include <string>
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

    // List of scene objects. Must be unique_ptr otherwise polymorphism breaks
    std::vector<std::unique_ptr<object::Primitive>> mPrimitives;

    // List of OBJ files, containing their assets
    std::vector<tinyobj::ObjReader> mObjReaders;
    std::vector<std::string>        mObjFilenames;

    // List of textures
    std::vector<std::unique_ptr<STBImage>> mTextures;
    std::vector<std::string>               mTextureFilenames;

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
};
