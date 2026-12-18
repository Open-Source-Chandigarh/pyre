#include "core/LightManager.h"
#include "core/Entity.h"
#include "core/ResourceManager.h"
#include "core/rendering/geometry/GeometryFactory.h"
#include <iostream>
#include <sstream>
#include <algorithm>

static constexpr int GLSL_MAX_POINT_LIGHTS = 10000; // must match shader (#define MAX_POINT_LIGHTS)
static constexpr int GLSL_MAX_SPOT_LIGHTS = 4;  // must match shader (#define MAX_SPOT_LIGHTS)

LightManager::LightManager()
{
    debugSphere = GeometryFactory::CreateSphere(0.2f, 4, 2);
    debugShader =
        ResourceManager::LoadShader("unlit", "shaders/common/singleColor.vs", "shaders/common/singleColor.fs");
}

void LightManager::SetDirectional(const glm::vec3 &d, const glm::vec3 &ambient, const glm::vec3 &diffuse,
                                  const glm::vec3 &specular)
{
    dir = d;
    dirAmbient = ambient;
    dirDiffuse = diffuse;
    dirSpec = specular;
}

void LightManager::AddPointLight(const PointLight &pl)
{
    points.push_back(pl);
}

void LightManager::ClearPointLights()
{
    points.clear();
}

void LightManager::AddSpotLight(const SpotLight &sl)
{
    spots.push_back(sl);
}

void LightManager::ClearSpotLights()
{
    spots.clear();
}
void LightManager::InitUBO()
{
    // create the buffer for 'LightsData' struct at binding point 1
    lightSSBO = std::make_unique<ShaderStorageBuffer>(sizeof(LightsData), 1);
    gpuLightData = std::make_unique<LightsData>();
}

void LightManager::AssignShadowLayers(const glm::vec3 &cameraPos)
{
    for (auto& light : points) 
    {
        light.shadowLayer = -1;
    }

    std::vector<PointLight*> shadowCandidates;
    for (auto &light : points) 
    {
        if (light.enabled && light.castShadows) 
        {
            shadowCandidates.push_back(&light);
        }
    }

    // sort candidates by distance to the camera (closest first)
    // we use distance squared to avoid the expensive sqrt() function
    std::sort(shadowCandidates.begin(), shadowCandidates.end(), 
        [&cameraPos](const PointLight* a, const PointLight* b) {
            float distA = glm::dot(a->position - cameraPos, a->position - cameraPos);
            float distB = glm::dot(b->position - cameraPos, b->position - cameraPos);
            return distA < distB;
        });

    int maxShadowMaps = 8;
    int assignedCount = 0;

    for (PointLight* light : shadowCandidates) 
    {
        if (assignedCount >= maxShadowMaps) break;
        
        light->shadowLayer = assignedCount;
        assignedCount++;
    }
}

void LightManager::UploadLightsToGPU()
{
    if (!lightSSBO)
    {
        InitUBO();
    }

    // fill the struct on cpu
    LightsData &data = *gpuLightData;

    // directional
    data.dir_direction = glm::vec4(dir, 0.0f);
    data.dir_ambient = glm::vec4(dirAmbient, 0.0f);
    data.dir_diffuse = glm::vec4(dirDiffuse, 0.0f);
    data.dir_specular = glm::vec4(dirSpec, 0.0f);

    // point lights
    int pcount = 0;
    for (size_t i = 0; i < points.size() && pcount < GLSL_MAX_POINT_LIGHTS; ++i)
    {
        if (!points[i].enabled)
            continue;

        const auto &p = points[i];
        data.point_position[pcount] = glm::vec4(p.position, 0.0f);
        data.point_ambient[pcount] = glm::vec4(p.ambient, 0.0f);
        data.point_diffuse[pcount] = glm::vec4(p.diffuse, 0.0f);
        // we store the shadow layer index in w component of specular
        data.point_specular[pcount] = glm::vec4(p.specular, (float)p.shadowLayer);
        data.point_params[pcount] = glm::vec4(p.constant, p.linear, p.quadratic, p.radius);

        pcount++;
    }
    data.numPointLights = pcount;

    // spot lights
    int scount = 0;
    for (size_t i = 0; i < spots.size() && scount < GLSL_MAX_SPOT_LIGHTS; ++i)
    {
        if (!spots[i].enabled)
            continue;

        const auto &s = spots[i];
        data.spot_position[scount] = glm::vec4(s.position, 0.0f);
        data.spot_direction[scount] = glm::vec4(s.direction, 0.0f);
        data.spot_cutoffs[scount] = glm::vec4(s.innerCutOff, s.outerCutOff, 0.0f, 0.0f);
        data.spot_ambient[scount] = glm::vec4(s.ambient, 0.0f);
        data.spot_diffuse[scount] = glm::vec4(s.diffuse, 0.0f);
        data.spot_specular[scount] = glm::vec4(s.specular, 0.0f);
        data.spot_params[scount] = glm::vec4(s.constant, s.linear, s.quadratic, 0.0f);
        scount++;
    }
    data.numSpotLights = scount;

    // upload to gpu using wrapper
    lightSSBO->UploadData(gpuLightData.get(), sizeof(LightsData));
}

void LightManager::ApplyToShader(Shader &shader, Renderer &renderer, const glm::mat4 &view, const glm::mat4 &proj)
{
    shader.use();

    shader.setVec3("dirLight.direction", dir);
    shader.setVec3("dirLight.ambient", dirAmbient);
    shader.setVec3("dirLight.diffuse", dirDiffuse);
    shader.setVec3("dirLight.specular", dirSpec);

    int pcount = 0;
    for (size_t i = 0; i < points.size() && pcount < GLSL_MAX_POINT_LIGHTS; ++i)
    {
        if (!points[i].enabled)
            continue;

        const auto &p = points[i];
        std::string base = "pointLights[" + std::to_string(pcount) + "].";
        shader.setVec3((base + "position").c_str(), p.position);

        shader.setVec3((base + "ambient").c_str(), p.ambient);
        shader.setVec3((base + "diffuse").c_str(), p.diffuse);
        shader.setVec3((base + "specular").c_str(), p.specular);

        shader.setFloat((base + "constant").c_str(), p.constant);
        shader.setFloat((base + "linear").c_str(), p.linear);
        shader.setFloat((base + "quadratic").c_str(), p.quadratic);
        pcount++;
    }
    shader.setInt("numPointLights", pcount);

    int scount = 0;
    for (size_t i = 0; i < spots.size() && scount < GLSL_MAX_SPOT_LIGHTS; ++i)
    {
        if (!spots[i].enabled)
            continue;

        const auto &s = spots[i];
        std::string base = "spotLights[" + std::to_string(scount) + "].";
        shader.setVec3((base + "position").c_str(), s.position);
        shader.setVec3((base + "direction").c_str(), s.direction);
        shader.setFloat((base + "innerCutOff").c_str(), s.innerCutOff);
        shader.setFloat((base + "outerCutOff").c_str(), s.outerCutOff);

        shader.setVec3((base + "ambient").c_str(), s.ambient);
        shader.setVec3((base + "diffuse").c_str(), s.diffuse);
        shader.setVec3((base + "specular").c_str(), s.specular);

        shader.setFloat((base + "constant").c_str(), s.constant);
        shader.setFloat((base + "linear").c_str(), s.linear);
        shader.setFloat((base + "quadratic").c_str(), s.quadratic);
        scount++;
    }
    shader.setInt("numSpotLights", scount);
}

void LightManager::RenderDebugLights(const glm::mat4 &view, const glm::mat4 &proj)
{
    if (!showDebugSpheres)
        return;
    if (!debugShader)
        return;

    debugShader->use();
    debugShader->setMat4("view", view);
    debugShader->setMat4("projection", proj);

    for (const auto &p : points)
    {
        glm::mat4 model = glm::translate(glm::mat4(1.0f), p.position);
        debugShader->setMat4("model", model);
        debugShader->setVec3("color", p.diffuse);
        debugSphere->DrawSimple();
    }
}