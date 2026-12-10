#version 430 core

in vec2 v_UV;

out vec4 FragColor;

uniform sampler2D u_Field; // x - density, y - density weighted speed
uniform vec2 u_Resolution;
uniform float u_Time;
uniform float u_TileSize;
uniform float u_BulkDensity;
uniform float u_Threshold;

const vec3 LightDir = vec3(-0.4511, 0.5514, 0.7017);

float hash(vec2 p) {
    return fract(sin(dot(p, vec2(127.1, 311.7))) * 43758.5453);
}

float noise(vec2 p) {
    const vec2 i = floor(p);
    vec2 f = fract(p);
    f = f * f * (3.0 - 2.0 * f);

    return mix(
        mix(hash(i), hash(i + vec2(1.0, 0.0)), f.x),
        mix(hash(i + vec2(0.0, 1.0)), hash(i + vec2(1.0, 1.0)), f.x),
        f.y
    );
}

float caustics(vec2 uv) {
    const float tau = 6.28318530718;
    const float time = u_Time * 0.5 + 23.0;
    const vec2 aspect = vec2(u_Resolution.x / u_Resolution.y, 1.0);

    const vec2 p = mod(uv * aspect * tau * 1.4, tau) - 250.0;
    vec2 i = p;
    float c = 1.0;

    for (int n = 0; n < 5; ++n) {
        const float t = time * (1.0 - 3.5 / float(n + 1));
        i = p + vec2(cos(t - i.x) + sin(t + i.y), sin(t - i.y) + cos(t + i.x));
        c += 1.0 / length(vec2(p.x / (sin(i.x + t) / 0.005), p.y / (cos(i.y + t) / 0.005)));
    }

    c /= 5.0;
    c = 1.17 - pow(c, 1.4);

    return pow(abs(c), 8.0);
}

vec3 background(vec2 uv) {
    const vec2 p = uv * u_Resolution / u_TileSize;
    const vec2 cell = floor(p);
    const vec2 local = abs(fract(p) - 0.5);

    const float edge = 0.5 - max(local.x, local.y);
    const float grout = 1.0 - smoothstep(0.0, 0.025, edge);

    vec3 colour = mix(vec3(0.025, 0.05, 0.085), vec3(0.075, 0.13, 0.2), uv.y);
    colour *= 0.88 + 0.24 * hash(cell);
    colour = mix(colour, colour * 0.45, grout);

    // soft light from the top left
    colour += vec3(0.1, 0.16, 0.2) * pow(max(1.0 - length((uv - vec2(0.25, 1.0)) * vec2(1.0, 1.6)), 0.0), 2.0);

    // vignette
    const vec2 centre = uv - 0.5;
    colour *= 1.0 - dot(centre, centre) * 0.8;

    return colour;
}

vec3 sky(vec3 dir) {
    const float t = clamp(dir.y * 0.5 + 0.5, 0.0, 1.0);
    return mix(vec3(0.25, 0.4, 0.58), vec3(0.9, 0.96, 1.0), pow(t, 1.5));
}

float surfaceHeight(vec2 uv) {
    const float d = textureLod(u_Field, uv, 0.0).x / u_BulkDensity;
    return 1.0 - exp(-max(d - u_Threshold, 0.0) * 3.5);
}

void main() {
    const vec2 field = texture(u_Field, v_UV).xy;
    const float density = field.x / u_BulkDensity;
    const float speed = clamp(field.y / max(field.x, 1e-4), 0.0, 1.0);

    // the field blurred by the mipmaps, how much liquid there is around here
    const float body = textureLod(u_Field, v_UV, 2.0).x / u_BulkDensity;
    const float aura = textureLod(u_Field, v_UV, 3.5).x / u_BulkDensity;

    // the shadow of the liquid on the wall, away from the light
    const float shadow = smoothstep(0.1, 0.7, textureLod(u_Field, v_UV + LightDir.xy * 60.0 / u_Resolution, 2.0).x / u_BulkDensity);

    vec3 colour = background(v_UV) * (1.0 - 0.4 * shadow);

    // soft glow around the liquid
    colour += vec3(0.08, 0.3, 0.55) * (smoothstep(0.02, 0.6, aura) * 0.25);

    const float width = max(fwidth(density), 1e-4);
    const float mask = smoothstep(u_Threshold - width, u_Threshold + width, density);

    if (mask > 0.0) {
        // surface normal from the slope of the height, it tilts at the rim and is nearly flat in the middle
        const vec2 reach = vec2(3.0) / u_Resolution;

        const vec2 slope = vec2(
            surfaceHeight(v_UV + vec2(reach.x, 0.0)) - surfaceHeight(v_UV - vec2(reach.x, 0.0)),
            surfaceHeight(v_UV + vec2(0.0, reach.y)) - surfaceHeight(v_UV - vec2(0.0, reach.y))
        );

        // how much water the light passes through
        const float thickness = max(density - u_Threshold, 0.0);

        // small moving ripples so the water never looks frozen
        const vec2 px = v_UV * u_Resolution;
        const vec2 ripple = vec2(
            sin(px.x * 0.11 + u_Time * 1.7 + sin(px.y * 0.07 - u_Time)),
            sin(px.y * 0.13 - u_Time * 1.3 + sin(px.x * 0.05 + u_Time * 0.8))
        ) * (0.045 * smoothstep(0.1, 0.4, thickness));

        const vec3 normal = normalize(vec3(-slope * 3.0 + ripple, 1.0));

        // the wall seen through the surface, bent by its slope, every colour a bit differently
        const vec2 bend = normal.xy * 0.05;
        const vec3 refracted = vec3(
            background(v_UV + bend * 1.15).r,
            background(v_UV + bend).g,
            background(v_UV + bend * 0.85).b
        );

        // red is absorbed first, so deeper water turns blue
        const vec3 absorb = exp(-vec3(3.0, 1.0, 0.4) * thickness * 1.1);

        const float lit = 0.75 + 0.4 * max(dot(normal, LightDir), 0.0);
        const vec3 scatter = mix(vec3(0.06, 0.55, 0.95), vec3(0.02, 0.2, 0.68), smoothstep(0.35, 1.0, body));

        vec3 water = refracted * absorb * 2.2 + scatter * lit * (1.0 - absorb);

        // light patterns on the wall, fainter in the deep middle
        water += vec3(0.45, 0.85, 1.0) * (caustics(v_UV + bend) * 0.55 * (1.0 - 0.5 * smoothstep(0.5, 1.0, body)));

        // foam on thin edges, more of it where the liquid is fast
        const float edgeBand = 1.0 - smoothstep(0.0, 0.16, thickness);
        const float lace = 0.55 + 0.9 * noise(px * 0.12 + vec2(u_Time * 0.5, 0.0));
        const float foam = clamp(edgeBand * (0.15 + 0.85 * speed) * lace, 0.0, 1.0);
        water = mix(water, vec3(0.8, 0.95, 1.0), foam * 0.4);

        // sky reflection, strongest where the surface tilts away from the viewer
        const vec3 reflected = vec3(2.0 * normal.z * normal.xy, 2.0 * normal.z * normal.z - 1.0);
        const float fresnel = 0.03 + 0.97 * pow(1.0 - normal.z, 2.0);
        water = mix(water, sky(reflected), clamp(fresnel * 1.6, 0.0, 0.85));

        // sun glints
        const vec3 halfway = normalize(LightDir + vec3(0.0, 0.0, 1.0));
        const float facing = max(dot(normal, halfway), 0.0);
        water += vec3(1.0, 0.97, 0.9) * (pow(facing, 160.0) * 1.1 + pow(facing, 24.0) * 0.12);

        colour = mix(colour, water, mask);
    }

    FragColor = vec4(clamp(colour, 0.0, 1.0), 1.0);
}
