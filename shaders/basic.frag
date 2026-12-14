#version 410 core

in vec3 fPosition;
in vec3 fNormal;
in vec2 fTexCoords;
in vec4 fragPosLightSpace;

out vec4 fColor;

//matrices
uniform mat4 model;
uniform mat4 view;
uniform mat3 normalMatrix;

//lighting
uniform vec3 lightDir;
uniform vec3 lightColor;
uniform float lightIntensity;

uniform vec3 pointLightPos;
uniform vec3 pointLightColor;
uniform float pointLightIntensity;
uniform vec3 courtyardLightPos[2];
uniform float courtyardLightRange;

// textures
uniform sampler2D diffuseTexture;
uniform sampler2D specularTexture;
uniform sampler2D entranceStoneTexture;
uniform bool repairEntranceStone;

//shadowing
uniform sampler2D shadowMap;
uniform samplerCube pointShadowMap;
uniform float pointFarPlane;
uniform float pointShadowBias;

//shading
uniform bool flatShading;

//fog
uniform bool fogEnabled;

//components
vec3 ambient;
float ambientStrength = 0.2f;
vec3 diffuse;
vec3 specular;
float specularStrength = 0.5f;

void computeDirLight(vec3 normalEye)
{
    //compute eye space coordinates
    vec4 fPosEye = view * model * vec4(fPosition, 1.0f);

    //normalize light direction
    vec3 lightDirN = vec3(normalize(view * vec4(lightDir, 0.0f)));

    //compute view direction (in eye coordinates, the viewer is situated at the origin
    vec3 viewDir = normalize(- fPosEye.xyz);

    //compute ambient light
    ambient = ambientStrength * lightColor;

    //compute diffuse light
    diffuse = max(dot(normalEye, lightDirN), 0.0f) * lightColor;

    //compute specular light
    vec3 reflectDir = reflect(-lightDirN, normalEye);
    float specCoeff = pow(max(dot(viewDir, reflectDir), 0.0f), 32);
    specular = specularStrength * specCoeff * lightColor;
}

float computeShadow(vec3 normalEye, vec3 lightDirEye)
{
    vec3 coords = fragPosLightSpace.xyz / fragPosLightSpace.w;
    coords = coords * 0.5 + 0.5;

    if (coords.x < 0.0 || coords.x > 1.0 ||
        coords.y < 0.0 || coords.y > 1.0 ||
        coords.z < 0.0 || coords.z > 1.0) {
        return 0.0;
    }

    // Slope-dependent bias and 3x3 PCF reduce self-shadowing and hard edges.
    float bias = max(0.0015 * (1.0 - dot(normalEye, lightDirEye)), 0.0003);
    vec2 texelSize = 1.0 / vec2(textureSize(shadowMap, 0));

    float shadow = 0.0;
    for (int x = -1; x <= 1; x++) {
        for (int y = -1; y <= 1; y++) {
            float closestDepth = texture(
                shadowMap, coords.xy + vec2(x, y) * texelSize
            ).r;

            if (coords.z - bias > closestDepth)
                shadow += 1.0;
        }
    }

    return shadow / 9.0;
}

float computePointShadow(vec3 worldPosition)
{
    vec3 fromLight = worldPosition - pointLightPos;
    float currentDepth = length(fromLight);

    if (currentDepth <= 0.0001 || currentDepth >= pointFarPlane)
        return 0.0;

    float closestDepth =
        texture(pointShadowMap, fromLight).r * pointFarPlane;

    return currentDepth - pointShadowBias > closestDepth ? 1.0 : 0.0;
}

void main()
{
    vec3 fragPosEye = (view * model * vec4(fPosition, 1.0)).xyz;
    vec3 normalEye = normalize(normalMatrix * fNormal);

    if (flatShading) {
        normalEye = normalize(cross(dFdx(fragPosEye), dFdy(fragPosEye)));
    }

    computeDirLight(normalEye);
    vec3 viewDir = normalize(-fragPosEye);

    // The torch position is supplied in world coordinates.
    vec3 pointPosEye = (view * vec4(pointLightPos, 1.0)).xyz;
    vec3 toLight = pointPosEye - fragPosEye;

    float distanceToLight = length(toLight);
    vec3 pointDir = toLight / max(distanceToLight, 0.0001);

    
    float attenuation = 1.0 / (
        1.0 + 0.045 * distanceToLight +
        0.0075 * distanceToLight * distanceToLight
    );

    float diff = max(dot(normalEye, pointDir), 0.0);

    float spec = 0.0;
    if (diff > 0.0) {
        vec3 reflectDir = reflect(-pointDir, normalEye);
        spec = pow(max(dot(viewDir, reflectDir), 0.0), 32.0);
    }

    vec3 diffuseTex = texture(diffuseTexture, fTexCoords).rgb;
    vec3 specularTex = texture(specularTexture, fTexCoords).rgb;
    // Replace the dark green baked texture only on the affected entrance stone.
    if (repairEntranceStone && fPosition.x > -3.0 && fPosition.x < 7.0 &&
        fPosition.z > 12.5 && fPosition.z < 16.0 && fPosition.y < 2.1) {
        float greenCast = diffuseTex.g - max(diffuseTex.r, diffuseTex.b);
        float correction = smoothstep(0.004, 0.025, greenCast) *
                           (1.0 - smoothstep(0.07, 0.18, diffuseTex.g));
        float centerX = fPosition.x < 2.0 ? -1.275 : 5.260;
        float angle = atan(fPosition.z - 14.3, fPosition.x - centerX);
        vec2 stoneUV = vec2(angle * 0.65, fPosition.y * 0.4);
        diffuseTex = mix(diffuseTex, texture(entranceStoneTexture, stoneUV).rgb, correction);
    }

    vec3 lightDirEye = normalize(mat3(view) * lightDir);
    float shadow = computeShadow(normalEye, lightDirEye);

    vec3 directional = lightIntensity * (
        ambient * diffuseTex +
        (1.0 - shadow) * (diffuse * diffuseTex + specular * specularTex)
    );

    vec3 worldPosition = (model * vec4(fPosition, 1.0)).xyz;

    float pointShadow = 0.0;
    if (pointLightIntensity > 0.0) {
        pointShadow = computePointShadow(worldPosition);
    }

    // Fade the light before the shadow map's far plane.
    float pointRange = 1.0 - smoothstep(
        pointFarPlane * 0.9,
        pointFarPlane,
        distanceToLight
    );

    vec3 point = (1.0 - pointShadow) * pointRange *
        pointLightIntensity * attenuation * pointLightColor * (
            diff * diffuseTex + specularStrength * spec * specularTex
        );

    vec3 courtyardLight = vec3(0.0);
    for (int i = 0; i < 2; ++i) {
        vec3 toCourtyardLight = (view * vec4(courtyardLightPos[i], 1.0)).xyz - fragPosEye;
        float distanceToCourtyardLight = length(toCourtyardLight);
        vec3 courtyardDir = toCourtyardLight / max(distanceToCourtyardLight, 0.0001);
        float range = 1.0 - smoothstep(courtyardLightRange * 0.5,
                                       courtyardLightRange, distanceToCourtyardLight);
        float falloff = 1.0 / (1.0 + 0.18 * distanceToCourtyardLight +
                               0.08 * distanceToCourtyardLight * distanceToCourtyardLight);
        float courtyardDiffuse = max(dot(normalEye, courtyardDir), 0.0);
        courtyardLight += pointLightIntensity * pointLightColor * diffuseTex *
                          courtyardDiffuse * range * falloff;
    }

    vec3 finalColor = min(directional + point + courtyardLight, vec3(1.0));

    if (fogEnabled) {
        float distanceToCamera = length(fragPosEye);
        float density = 0.018;

        float fogAmount = 1.0 - exp(-pow(distanceToCamera * density, 2.0));
        vec3 fogColor = vec3(0.52, 0.58, 0.64);

        finalColor = mix(finalColor, fogColor, clamp(fogAmount, 0.0, 1.0));
    }

    fColor = vec4(finalColor, 1.0);
}