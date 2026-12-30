#version 450

// royale-glow: the light that does not fit into the bright spots of the mask.
//
// CRT Royale brightens its mask until the picture is as bright as without one.
// What would then be brighter than white is blurred and added to the spots
// around it. How much that is only depends on the colour, so royale-glow.png
// has it worked out. The filter that draws this small picture at the size of
// the screen is the blur.
//
// SPDX-License-Identifier: GPL-2.0-or-later

layout(std140, set = 0, binding = 0) uniform UBO { mat4 MVP; } global;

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
layout(set = 0, binding = 2) uniform sampler2D Source;
layout(set = 0, binding = 3) uniform sampler2D GlowTable;
layout(set = 0, binding = 4) uniform sampler2D HazeFeedback;

float glow(float c)
{
    float g = texture(GlowTable, vec2(c * (255.0 / 256.0) + 0.5 / 256.0, 0.5)).r;
    return g * g;
}

void main()
{
    vec3 c = texture(Source, vTexCoord).rgb;
    vec3 haze = texture(HazeFeedback, vTexCoord).rgb;

    // 0.075: Royale's "diffusion", light scattered in the glass.
    FragColor = vec4(0.925 * vec3(glow(c.r), glow(c.g), glow(c.b)) + 0.075 * haze, 1.0);
}
