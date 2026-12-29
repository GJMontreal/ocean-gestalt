precision highp float;

out vec4 FragColor;

#define NUM_WAVES 10
#define NUM_SLOTS 32
#define NORMAL_OFFSET 0.01

struct WAVE{
  vec3 direction;
  float amplitude;
  float wavelength;
  float steepness;
  float phase;
};

uniform WAVE waves[NUM_WAVES];

struct GUST{
  vec3 direction;
  float speed;
  float scale;
  float strength;
};

uniform GUST gust;

uniform sampler2D gustNoise;
uniform float time;
uniform vec2 probePos[NUM_SLOTS];
uniform int probeCount;

const float PI = 3.14159265358979323;
const float GRAVITY = 9.81;
const float VELOCITY_SCALE = 1.0;

vec2 calcUV(vec3 position, vec2 dir, vec2 origin, float speed, float scale, float time){
  vec2 offset = normalize(dir) * speed * time;
  vec2 uv = (position.xz - origin) * scale;
  uv += offset;
  uv = fract(uv);
  return uv;
}

float gustDisplacement(vec2 uv) {
    float gustDis = texture(gustNoise, uv).r;
    return (gustDis - 0.5) * 2.0 * gust.strength;
}

vec3 waveOffset(float time, vec3 aPosition, WAVE wave) {
    float safeWavelength = max(wave.wavelength, 0.01);
    float k = 2.0 * PI / safeWavelength;
    float w = VELOCITY_SCALE * sqrt(GRAVITY * k);
    vec2 D = normalize(wave.direction.xy);

    float phase = dot(D * k, aPosition.xz) - mod(w * time, 2.0 * PI) + wave.phase;

    float S = sin(phase);
    float C = cos(phase);

    float y = wave.amplitude * C;

    vec2 xz = -wave.steepness * D * S * wave.amplitude;

    return vec3(xz.x, y, xz.y);
}

vec3 calcNewPosition(vec3 position){
  vec3 offset = vec3(0.0);
  for(int i=0; i < NUM_WAVES; i++){
    offset += waveOffset(time, position, waves[i]);
  }
  return position + offset;
}

vec3 calcNormal(vec3 originalPosition,
                vec3 newPosition,
                vec2 uv,
                float offset, out vec3 bitangent, out vec3 tangent) {
    vec3 posOffsetX = vec3(originalPosition.x + offset, 0.0, originalPosition.z);
    vec3 displacedX = calcNewPosition(posOffsetX);
    float gustX = gustDisplacement(uv + vec2(offset, 0.0));
    displacedX.y += gustX;

    vec3 posOffsetZ = vec3(originalPosition.x, 0.0, originalPosition.z + offset);
    vec3 displacedZ = calcNewPosition(posOffsetZ);
    float gustZ = gustDisplacement(uv + vec2(0.0, offset));
    displacedZ.y += gustZ;

    tangent = displacedX - newPosition;
    bitangent = displacedZ - newPosition;

    return normalize(cross(bitangent, tangent));
}

void main(void)
{
    int slot = int(gl_FragCoord.x);
    if (slot >= probeCount) {
        FragColor = vec4(0.0);
        return;
    }

    vec3 pos = vec3(probePos[slot].x, 0.0, probePos[slot].y);
    vec2 gustDir = gust.direction.xy;
    float gustDisp = 0.0;
    vec2 gustUV = vec2(0.0);
    if (dot(gustDir, gustDir) > 0.0) {
        gustUV = calcUV(pos, normalize(gustDir), vec2(-60.0), gust.speed, gust.scale, time);
        gustDisp = gustDisplacement(gustUV);
    }

    if (gl_FragCoord.y > 0.5) {
        vec3 newPosition = calcNewPosition(pos);
        newPosition.y += gustDisp;
        vec3 tangent;
        vec3 bitangent;
        vec3 n = calcNormal(pos, newPosition, gustUV, NORMAL_OFFSET, tangent, bitangent);
        FragColor = vec4(n, 1.0);
    } else {
        vec3 disp = calcNewPosition(pos) - pos;
        disp.y += gustDisp;
        FragColor = vec4(disp, 1.0);
    }
}