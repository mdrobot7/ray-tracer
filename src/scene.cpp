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
    for (const auto &i : mTextures)
    {
        i->free();
    }
}

void Scene::load(std::string sceneYamlPath)
{
    size_t     index = 0;
    YAML::Node data  = YAML::LoadFile(sceneYamlPath);

    tinyobj::ObjReaderConfig readerConfig;
    readerConfig.mtl_search_path = "./assets/materials"; // Hardcoded, fight me

    mPerlin = Perlin();

    // Look at scenes/sample.yaml for the format
    mCamera = Camera(data["camera"]);
    for (const YAML::Node &i : data["objects"])
    {
        std::string type = i["type"].as<std::string>();
        try
        {
            if (type == "obj")
            {
                // Attributes and vertices are stored in the tinyobj::ObjReader object.
                // We could spend time deep-copying them out, but that seems foolish.
                // Just keep the reader around.

                // Don't load the same thing multiple times
                size_t fileIndex;
                for (fileIndex = 0; fileIndex < mObjFilenames.size(); fileIndex++)
                {
                    if (mObjFilenames[fileIndex] == i["path"].as<std::string>())
                    {
                        break;
                    }
                }
                if (fileIndex != mObjFilenames.size())
                {
                    mPrimitives.push_back(
                        std::make_unique<object::Model>(i, mObjReaders[fileIndex]));
                }
                else
                {
                    std::string path = i["path"].as<std::string>();
                    mObjReaders.push_back(tinyobj::ObjReader());
                    mObjFilenames.push_back(path);
                    if (!mObjReaders.back().ParseFromFile(path, readerConfig))
                    {
                        throw std::invalid_argument("OBJ file parse failed");
                    }
                    mPrimitives.push_back(std::make_unique<object::Model>(i, mObjReaders.back()));
                }
            }
            else if (type == "sphere")
            {
                mPrimitives.push_back(std::make_unique<object::Sphere>(i));
            }
            else if (type == "quadric")
            {
                mPrimitives.push_back(std::make_unique<object::Quadric>(i));
            }
            else if (type == "triangle")
            {
                mPrimitives.push_back(std::make_unique<object::Triangle>(i));
            }
            else if (type == "quad")
            {
                mPrimitives.push_back(std::make_unique<object::Quad>(i));
            }
            else if (type == "sphereVolume")
            {
                mPrimitives.push_back(std::make_unique<object::SphereVolume>(i));
            }
            else
            {
                throw std::invalid_argument("Invalid object in scene");
            }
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
        auto &p         = mPrimitives.back();
        p->mSurface     = Color::stringToSurface(i["surface"].as<std::string>());
        p->mBoundingBox = p->boundingBox();
        if (p->mSurface == Color::Surface::DIELECTRIC)
        {
            p->mIndexOfRefraction = i["indexOfRefraction"].as<float>();
        }
        if (i["perlin"].as<bool>())
        {
            p->mPerlin = &mPerlin;
        }
        try
        {
            p->mColor = Color::intToColor(i["texture"].as<int>());
        }
        catch (YAML::BadConversion const &)
        {
            if (type == "sphereVolume")
            {
                throw std::invalid_argument("Can't assign textures to volumes.");
            }

            // Texture is a path instead of a color
            size_t      fileIndex;
            std::string texture = i["texture"].as<std::string>();
            for (fileIndex = 0; fileIndex < mTextureFilenames.size(); fileIndex++)
            {
                if (mTextureFilenames[fileIndex] == texture)
                {
                    break;
                }
            }
            if (fileIndex == mTextureFilenames.size())
            {
                mTextures.push_back(std::make_unique<STBImage>(texture));
                mTextureFilenames.push_back(texture);
            }
            p->mTexture = mTextures[fileIndex].get();
        }

        index++;
    }

    if (mPrimitives.size() == 0)
    {
        throw std::invalid_argument("No objects in the scene");
    }
}
