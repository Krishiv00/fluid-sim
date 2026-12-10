#version 430 core

in vec2 v_UV;

out vec4 FragColor;

uniform sampler2D u_Field; // x - density, y - density weighted speed
uniform sampler2D u_Background;
uniform vec2 u_Resolution;
uniform float u_BulkDensity;
uniform float u_Threshold;

const vec3 LightDir = vec3(-0.4511, 0.5514, 0.7017);

vec3 sky(vec3 dir) {
    const float t = clamp(dir.y * 0.5 + 0.5, 0.0, 1.0);
    return mix(vec3(0.25, 0.4, 0.58), vec3(0.9, 0.96, 1.0), t * sqrt(t));
}

float surfaceHeight(vec2 uv) {
    const float d = textureLod(u_Field, uv, 0.0).x / u_BulkDensity;
    return 1.0 - exp(-max(d - u_Threshold, 0.0) * 8.0);
}

void main() {
    const vec2 field = texture(u_Field, v_UV).xy;
    const float density = field.x / u_BulkDensity;
    const float speed = clamp(field.y / max(field.x, 1e-4), 0.0, 1.0);

    vec3 colour = texture(u_Background, v_UV).rgb;

    // soft glow around the liquid
    const float glow = smoothstep(u_Threshold * 0.7, u_Threshold, density);
    colour += vec3(0.1, 0.35, 0.6) * (glow * glow * 0.12);

    // antialiased edge of the surface
    const float width = max(fwidth(density), 1e-4);
    const float mask = smoothstep(u_Threshold - width, u_Threshold + width, density);

    if (mask > 0.0) {
        // surface normal from the slope of the height, it tilts at the rim and is nearly flat in the middle
        const vec2 reach = vec2(3.0) / u_Resolution;

        const vec2 slope = vec2(
            surfaceHeight(v_UV + vec2(reach.x, 0.0)) - surfaceHeight(v_UV - vec2(reach.x, 0.0)),
            surfaceHeight(v_UV + vec2(0.0, reach.y)) - surfaceHeight(v_UV - vec2(0.0, reach.y))
        );

        const vec3 normal = normalize(vec3(-slope * 2.0, 1.0));

        // how much water the light passes through
        const float thickness = max(density - u_Threshold, 0.0);

        // the wall seen through the surface, bent by its slope
        const vec3 refracted = texture(u_Background, v_UV + normal.xy * 0.05).rgb;

        // red is absorbed first, so deeper water turns blue
        const vec3 absorb = exp(-vec3(2.2, 0.8, 0.35) * thickness);

        const float lit = 0.75 + 0.4 * max(dot(normal, LightDir), 0.0);
        // clear teal where it is thin, deeper blue where it is thick, a touch lighter where it moves fast
        const float depth = smoothstep(0.0, 0.55, thickness);
        vec3 scatter = mix(vec3(0.08, 0.6, 0.75), vec3(0.02, 0.25, 0.55), depth);
        scatter = mix(scatter, vec3(0.3, 0.8, 0.85), speed * 0.15);

        vec3 water = refracted * absorb * 2.4 + scatter * lit * (0.2 + 0.45 * (1.0 - absorb));

        // light glows out of the thin edges
        water += vec3(0.0, 0.2, 0.25) * ((1.0 - smoothstep(0.0, 0.25, thickness)) * 0.3);

        // foam on thin edges, more of it where the liquid is fast
        const float foam = (1.0 - smoothstep(0.0, 0.16, thickness)) * (0.15 + 0.85 * speed);
        water = mix(water, vec3(0.8, 0.95, 1.0), foam * 0.4);

        // sky reflection, strongest where the surface tilts away from the viewer
        const vec3 reflected = vec3(2.0 * normal.z * normal.xy, 2.0 * normal.z * normal.z - 1.0);
        const float tilt = 1.0 - normal.z;
        water = mix(water, sky(reflected), clamp((0.03 + 0.97 * tilt * tilt) * 1.6, 0.0, 0.85));

        // sun glints
        const vec3 halfway = normalize(LightDir + vec3(0.0, 0.0, 1.0));
        const float facing = max(dot(normal, halfway), 0.0);
        const float facing4 = facing * facing * facing * facing;
        const float facing16 = facing4 * facing4 * facing4 * facing4;
        water += vec3(1.0, 0.97, 0.9) * (pow(facing16, 10.0) * 1.1 + facing16 * 0.12);

        colour = mix(colour, water, mask);
    }

    FragColor = vec4(clamp(colour, 0.0, 1.0), 1.0);
}
