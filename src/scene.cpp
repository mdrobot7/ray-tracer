#include "scene.hpp"
#include "color.hpp"
#include "common.hpp"
#include "vector.hpp"
#include "yaml-cpp/yaml.h"
#include <iostream>
#include <stdexcept>
#include <string>

Camera::Camera() {}

Camera::Camera(const Vector &origin, const Vector &rotation, float focalLength, float defocusAngle,
               float emissiveGain)
{
    mMatrix           = Matrix(origin, rotation, Vector(1, 1, 1));
    mLensDiskDiameter = tan(defocusAngle * (M_PI / 180.0)) * focalLength; // tan(angle) = opp / adj
    object::Primitive::sEmissiveGain = emissiveGain;

    mPinhole = Vector(0, 0, focalLength);
}

Camera::Camera(const YAML::Node &node)
{
    float focalLength = node["focalLength"].as<float>();

    mMatrix = Matrix(node["origin"].as<Vector>(), node["rotation"].as<Vector>(), Vector(1, 1, 1));
    mLensDiskDiameter = tan(node["defocusAngle"].as<float>() * (M_PI / 180.0)) *
                        focalLength; // tan(angle) = opp / adj
    object::Primitive::sEmissiveGain = node["emissiveGain"].as<float>();

    mPinhole = Vector(0, 0, focalLength);
}

void Camera::setResolution(int width, int height)
{
    float aspectRatio = (float)width / height;

    mPlaneHeight = Vector(0, -1.0 / height, 0);
    mPlaneWidth  = Vector(aspectRatio / width, 0, 0);
    mPlaneOrigin = Vector(-0.5 * aspectRatio, 0.5, 0);
}

void Camera::getRay(int y, int x, Ray &ray)
{
    /*
     * Image plane is set up centered on the Z axis in the XY plane. Pinhole is at
     * [0, 0, -mFocalLength].
     *
     * 1. Make the defocus disc with diameter `mLensDiskDiameter` centered
     * on the pinhole.
     * 2. Pick a random point on the defocus disk.
     * 3. Pick a random point inside the pixel on the image plane to set the
     * ray origin.
     * 4. Shoot a ray from the defocus plane through the image plane to set
     * the direction.
     * 5. Offset the origin by mOrigin, transform the direction by mRotation.
     */

    float randomRadius = randomDouble() * mLensDiskDiameter;
    float randomAngle  = randomDouble() * 2.0 * M_PI;

    // Calculate the cartesian coordinates of the random defocus disk point
    Vector randomCartesian = randomRadius * Vector(cos(randomAngle), sin(randomAngle), 0);
    Vector randomLensPoint = mPinhole + randomCartesian;

    // Randomize location inside image plane pixel
    Vector dx = mPlaneWidth * (x + randomDouble());
    Vector dy = mPlaneHeight * (y + randomDouble());

    // Find vector to image plane pixel, then find vector between lens and
    // image plane pixel
    ray.mOrigin = mPlaneOrigin + dy + dx;
    ray.mDir    = (ray.mOrigin - randomLensPoint).norm();

    // Apply origin and direction corrections
    mMatrix.mul(ray.mOrigin);
    mMatrix.mul_no_trans(ray.mDir);
}

Scene::Scene() {}

Scene::~Scene()
{
    for (auto &i : mTextures)
    {
        i.second.free();
    }
}

void Scene::load(std::string sceneYamlPath)
{
    YAML::Node data = YAML::LoadFile(sceneYamlPath);

    mPerlin = Perlin();

    // Look at scenes/sample.yaml for the format
    mCamera = Camera(data["camera"]);

    loadTextures(data["textures"]);
    loadModels(data["models"]);
    loadPrimitives(data["primitives"]);
    loadInstances(data["instances"], data["primitives"]);
}

void Scene::loadTextures(const YAML::Node &textures)
{
    for (const YAML::Node &i : textures)
    {
        std::string path = i["path"].as<std::string>();
        mTextures.insert({path, STBImage(path)});
    }
}

void Scene::loadModels(const YAML::Node &models)
{
    tinyobj::ObjReaderConfig readerConfig;
    readerConfig.mtl_search_path = "./assets/materials"; // Hardcoded, fight me

    for (const YAML::Node &i : models)
    {
        std::string path           = i["path"].as<std::string>();
        auto [inserted, _]         = mObjReaders.insert({path, tinyobj::ObjReader()});
        tinyobj::ObjReader &reader = inserted->second;
        if (!reader.ParseFromFile(path, readerConfig))
        {
            throw std::invalid_argument("OBJ file parse failed");
        }
    }
}

void Scene::loadPrimitives(const YAML::Node &primitives)
{
    size_t index = 0;

    mPrimitives.resize(primitives.size());

    for (const YAML::Node &i : primitives)
    {
        std::string type = i["type"].as<std::string>();
        try
        {
            if (type == "obj")
            {
                // Attributes and vertices are stored in the tinyobj::ObjReader object.
                // We could spend time deep-copying them out, but that seems foolish.
                // Just keep the reader around.

                // Don't bother checking for existence because we'll fail earlier on YAML parsing
                auto iter          = mObjReaders.find(i["model"]["path"].as<std::string>());
                mPrimitives[index] = std::make_unique<object::Model>(i, iter->second);
            }
            else if (type == "sphere")
                mPrimitives[index] = std::make_unique<object::Sphere>(i);
            else if (type == "quadric")
                mPrimitives[index] = std::make_unique<object::Quadric>(i);
            else if (type == "triangle")
                mPrimitives[index] = std::make_unique<object::Triangle>(i);
            else if (type == "quad")
                mPrimitives[index] = std::make_unique<object::Quad>(i);
            else if (type == "sphereVolume")
                mPrimitives[index] = std::make_unique<object::SphereVolume>(i);
            else
                throw std::invalid_argument("Invalid object in scene");
        }
        catch (YAML::BadConversion const &e)
        {
            std::cerr << "Error parsing object " << type << " at index " << index << ": "
                      << e.what() << std::endl;
            throw;
        }
        catch (YAML::InvalidNode const &e)
        {
            std::cerr << "Missing node in object " << type << " at index " << index << ": "
                      << e.what() << std::endl;
            throw;
        }

        // Fill in common attributes
        auto &p         = mPrimitives[index];
        p->mSurface     = Color::stringToSurface(i["surface"].as<std::string>());
        p->mBoundingBox = p->boundingBox();
        if (p->mSurface == Color::Surface::DIELECTRIC)
            p->mIndexOfRefraction = i["indexOfRefraction"].as<float>();
        if (i["perlin"].as<bool>())
            p->mPerlin = &mPerlin;

        // ints and strings are both yaml-cpp Scalars, no other way to type check.
        try
        {
            p->mColor = Color::intToColor(i["texture"].as<int>());
        }
        catch (YAML::BadConversion const &)
        {
            if (type == "sphereVolume")
                throw std::invalid_argument("Can't assign textures to volumes.");

            // Texture is a path instead of a color. Don't check for existence, we would've
            // failed already
            auto iter   = mTextures.find(i["texture"]["path"].as<std::string>());
            p->mTexture = &iter->second;
        }

        index++;
    }
}

void Scene::loadInstances(const YAML::Node &instances, const YAML::Node &primitives)
{
    // Tedious: match all of the instances with their primitives. YAML::Nodes don't
    // convert to std::unordered_map keys nicely, so instead we have to search manually.
    // Still want to use YAML anchors/references though because it saves me a LOT
    // of error checking.
    for (const YAML::Node &i : instances)
    {
        object::Primitive *primitive = nullptr;
        size_t             p_idx     = 0;
        for (const YAML::Node &p : primitives)
        {
            if (p.is(i["primitive"]))
            {
                primitive = mPrimitives[p_idx].get();
                break;
            }
            p_idx++;
        }

        mInstances.emplace_back(i, *primitive);
    }
}
