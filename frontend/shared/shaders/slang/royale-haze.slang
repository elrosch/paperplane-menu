#version 450

// royale-haze: a tiny, blurred picture in linear light, for the light that a
// tube's glass scatters over the whole surroundings.
//
// SPDX-License-Identifier: GPL-2.0-or-later

layout(std140, set = 0, binding = 0) uniform UBO
{
    mat4 MVP;
    vec4 OutputSize;
} global;

#pragma stage vertex
layout(location = 0) in vec4 Position;
layout(location = 1) in vec2 TexCoord;
layout(location = 0) out vec2 vTexCoord;

void main()
{
    gl_Position = global.MVP * Position;
    vTexCoord = TexCoord;
}

#pragma stage fragment
layout(location = 0) in vec2 vTexCoord;
layout(location = 0) out vec4 FragColor;
layout(set = 0, binding = 2) uniform sampler2D Original;

void main()
{
    vec3 sum = vec3(0.0);
    for (int y = 0; y < 2; y++)
        for (int x = 0; x < 2; x++) {
            vec2 at = vTexCoord + (vec2(x, y) - 0.5) * 0.5 * global.OutputSize.zw;
            vec3 c = texture(Original, at).rgb;
            sum += c * c * sqrt(c);         // the tube's gamma, 2.5
        }
    FragColor = vec4(sum * 0.25, 1.0);
}
