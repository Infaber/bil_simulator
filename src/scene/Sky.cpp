#include "scene/Sky.hpp"
#include <threepp/threepp.hpp>
#include <threepp/materials/ShaderMaterial.hpp>
#include <cmath>

using namespace threepp;

Sky::Sky(std::shared_ptr<threepp::Scene> scene)
    : scene_(std::move(scene)) {}

Sky::~Sky() = default;

void Sky::init(const std::string&) {
    // Large sphere for shader (must be huge for atmospheric scattering shader)
    constexpr float skyRadius = 50000.f;
    auto geometry = SphereGeometry::create(skyRadius, 32, 18);

    // Build shader material
    mat_ = ShaderMaterial::create();
    mat_->name = "SkyShader";

    // Uniforms (standard Three.js Sky defaults)
    UniformMap uniforms{
        {"turbidity", Uniform(2.f)},
        {"rayleigh", Uniform(1.f)},
        {"mieCoefficient", Uniform(0.005f)},
        {"mieDirectionalG", Uniform(0.8f)},
        {"sunPosition", Uniform(Vector3(0, 400000.f, 0))},
        {"up", Uniform(Vector3(0, 1, 0))},
        {"cameraPos", Uniform(Vector3(0,0,0))},
    };
    mat_->uniforms = std::move(uniforms);

    // Shaders (from user-provided code)
    mat_->vertexShader = R"(
        uniform vec3 sunPosition;
        uniform float rayleigh;
        uniform float turbidity;
        uniform float mieCoefficient;
        uniform vec3 up;

        varying vec3 vWorldPosition;
        varying vec3 vSunDirection;
        varying float vSunfade;
        varying vec3 vBetaR;
        varying vec3 vBetaM;
        varying float vSunE;

        const float e = 2.7182818284590452353602874713526624977572;
        const float pi = 3.1415926535897932384626433832795028841971;

        const vec3 lambda = vec3( 680E-9, 550E-9, 450E-9 );
        const vec3 totalRayleigh = vec3( 5.804542996261093E-6, 1.3562911419845635E-5, 3.0265902468824876E-5 );

        const float v = 4.0;
        const vec3 K = vec3( 0.686, 0.678, 0.666 );
        const vec3 MieConst = vec3( 1.8399918514433978E14, 2.7798023919660528E14, 4.0790479543861094E14 );

        const float cutoffAngle = 1.6110731556870734;
        const float steepness = 1.5;
        const float EE = 1000.0;

        float sunIntensity( float zenithAngleCos ) {
            zenithAngleCos = clamp( zenithAngleCos, -1.0, 1.0 );
            float intensity = EE * max( 0.0, 1.0 - pow( e, -( ( cutoffAngle - acos( zenithAngleCos ) ) / steepness ) ) );
            return min( intensity, 95.0 ); // allow more brightness
        }

        vec3 totalMie( float T ) {
            float c = ( 0.2 * T ) * 10E-18;
            return 0.434 * c * MieConst;
        }

        void main() {
            vec4 worldPosition = modelMatrix * vec4( position, 1.0 );
            vWorldPosition = worldPosition.xyz;

            gl_Position = projectionMatrix * modelViewMatrix * vec4( position, 1.0 );
            gl_Position.z = gl_Position.w;

            vSunDirection = normalize( sunPosition );
            vSunE = sunIntensity( dot( vSunDirection, up ) );
            vSunfade = 1.0 - clamp( 1.0 - exp( ( sunPosition.y / 450000.0 ) ), 0.0, 1.0 );
            float rayleighCoefficient = rayleigh - ( 1.0 * ( 1.0 - vSunfade ) );
            vBetaR = totalRayleigh * rayleighCoefficient;
            vBetaM = totalMie( turbidity ) * mieCoefficient;
        }
    )";

    mat_->fragmentShader = R"(
        varying vec3 vWorldPosition;
        varying vec3 vSunDirection;
        varying float vSunfade;
        varying vec3 vBetaR;
        varying vec3 vBetaM;
        varying float vSunE;

        uniform float mieDirectionalG;
        uniform vec3 up;
        uniform vec3 cameraPos;

        const float pi = 3.1415926535897932384626433832795028841971;
        const float n = 1.0003;
        const float N = 2.545E25;
        const float rayleighZenithLength = 8.4E3;
        const float mieZenithLength = 1.25E3;
        const float sunAngularDiameterCos = 0.9999566769464484;
        const float THREE_OVER_SIXTEENPI = 0.05968310365946075;
        const float ONE_OVER_FOURPI = 0.07957747154594767;

        float rayleighPhase( float cosTheta ) {
            return THREE_OVER_SIXTEENPI * ( 1.0 + pow( cosTheta, 2.0 ) );
        }

        float hgPhase( float cosTheta, float g ) {
            float g2 = pow( g, 2.0 );
            float inverse = 1.0 / pow( 1.0 - 2.0 * g * cosTheta + g2, 1.5 );
            return ONE_OVER_FOURPI * ( ( 1.0 - g2 ) * inverse );
        }

        void main() {
            vec3 direction = normalize( vWorldPosition - cameraPos );
            float zenithAngle = acos( max( 0.0, dot( up, direction ) ) );
            float inverse = 1.0 / ( cos( zenithAngle ) + 0.15 * pow( 93.885 - ( ( zenithAngle * 180.0 ) / pi ), -1.253 ) );
            float sR = rayleighZenithLength * inverse;
            float sM = mieZenithLength * inverse;
            vec3 Fex = exp( -( vBetaR * sR + vBetaM * sM ) );
            float cosTheta = dot( direction, vSunDirection );
            float rPhase = rayleighPhase( cosTheta * 0.5 + 0.5 );
            vec3 betaRTheta = vBetaR * rPhase;
            float mPhase = hgPhase( cosTheta, mieDirectionalG );
            vec3 betaMTheta = vBetaM * mPhase;
            vec3 Lin = pow( vSunE * ( ( betaRTheta + betaMTheta ) / ( vBetaR + vBetaM ) ) * ( 1.0 - Fex ), vec3( 1.5 ) );
            Lin *= mix( vec3( 1.0 ), pow( vSunE * ( ( betaRTheta + betaMTheta ) / ( vBetaR + vBetaM ) ) * Fex, vec3( 1.0 / 2.0 ) ), clamp( pow( 1.0 - dot( up, vSunDirection ), 5.0 ), 0.0, 1.0 ) );
            float theta = acos( direction.y );
            float phi = atan( direction.z, direction.x );
            vec2 uv = vec2( phi, theta ) / vec2( 2.0 * pi, pi ) + vec2( 0.5, 0.0 );
            vec3 L0 = vec3( 0.1 ) * Fex;
            float sundisk = smoothstep( sunAngularDiameterCos, sunAngularDiameterCos + 0.00002, cosTheta );
            L0 += ( vSunE * 190.0 * Fex ) * sundisk;
            vec3 texColor = ( Lin + L0 ) * 0.04 + vec3( 0.0, 0.0003, 0.00075 );
            vec3 retColor = pow( texColor, vec3( 1.0 / ( 1.2 + ( 1.2 * vSunfade ) ) ) );
            gl_FragColor = vec4( retColor, 1.0 );
        }
    )";

    mat_->side = Side::Back;
    mat_->depthWrite = false;

    dome_ = Mesh::create(geometry, mat_);
    dome_->name = "SkyDomeShader";
    dome_->frustumCulled = false;
    if (scene_) scene_->add(dome_);
}

void Sky::update(const std::shared_ptr<threepp::Camera>& camera) {
    if (!dome_ || !camera || !mat_) return;

    dome_->position.copy(camera->position);

    // Advance time
    timeOfDay += 0.016f;  // ~60 FPS timestep, adjust if needed

    // Convert time into a cycle (0 → 2π)
    const float phase = std::fmod(timeOfDay / dayLength, 1.0f) * math::TWO_PI;

    // Animate elevation: -40° (night) to +40° (day)
    float elevationDeg = std::sin(phase) * 40.f;

    // Azimuth rotates sun left → right across the sky
    float azimuthDeg = 135.f + (phase * 40.f);

    // Calculate sun direction
    const float elev = elevationDeg * math::DEG2RAD;
    const float az = azimuthDeg * math::DEG2RAD;
    Vector3 sunDir(
        std::cos(elev) * std::sin(az),
        std::sin(elev),
        std::cos(elev) * std::cos(az)
    );

    // Safety clamp to prevent overhead sun
    if (sunDir.y > 0.9f) sunDir.y = 0.9f;
    if (sunDir.lengthSq() > 0.0001f) {
        sunDir.normalize();
    } else {
        sunDir.set(0.f, 1.f, 0.f); // fallback
    }

    const float sunDistance = 400000.f;
    Vector3 sunPos = sunDir * sunDistance;

    // Safely update uniforms with null checks
    try {
        auto it = mat_->uniforms.find("sunPosition");
        if (it != mat_->uniforms.end()) {
            it->second.value<Vector3>() = sunPos;
        }
        auto itCam = mat_->uniforms.find("cameraPos");
        if (itCam != mat_->uniforms.end()) {
            itCam->second.value<Vector3>() = camera->position;
        }
    } catch (...) {
        // Silently handle uniform access errors
    }
}
