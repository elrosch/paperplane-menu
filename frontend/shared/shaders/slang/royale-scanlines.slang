#version 450

// royale-scanlines: draws each line of the game as a beam that gets wider with
// its brightness.
//
// royale-beam.png holds CRT Royale's beam (a generalized Gaussian, sigma 0.02
// to 0.3, shape 2 to 4): the colour from left to right, the distance from the
// middle of the line from top to bottom, as the square root of the light / 1.6.
//
// SPDX-License-Identifier: GPL-2.0-or-later

layout(std140, set = 0, binding = 0) uniform UBO
{
    mat4 MVP;
    vec4 OriginalSize;
} global;

#pragma stage vertex
layout(location = 0) in vec4 Position;
layout(location = 1) in vec2 TexCoord;
layout(location = 0) out vec2 vLine;
layout(location = 1) flat out float vLines;

void main()
{
    gl_Position = global.MVP * Position;
    // An interlaced picture (480 lines) is drawn as the 240 lines of a field.
    vLines = global.OriginalSize.y > 300.0 ? 0.5 * global.OriginalSize.y : global.OriginalSize.y;
    vLine = vec2(TexCoord.x, TexCoord.y * vLines - 0.5);
}

#pragma stage fragment
layout(location = 0) in vec2 vLine;
layout(location = 1) flat in float vLines;
layout(location = 0) out vec4 FragColor;
layout(set = 0, binding = 2) uniform sampler2D Original;
layout(set = 0, binding = 3) uniform sampler2D BeamTable;

vec3 beam(vec3 c, float distance)
{
    c = c * (255.0 / 256.0) + 0.5 / 256.0;
    distance = distance * (63.0 / 64.0) + 0.5 / 64.0;
    vec3 b = vec3(texture(BeamTable, vec2(c.r, distance)).r,
                  texture(BeamTable, vec2(c.g, distance)).r,
                  texture(BeamTable, vec2(c.b, distance)).r);
    return b * b;
}

void main()
{
    float down = fract(vLine.y);
    float middle = vLine.y - down + 0.5;
    vec3 above = texture(Original, vec2(vLine.x, middle / vLines)).rgb;
    vec3 below = texture(Original, vec2(vLine.x, (middle + 1.0) / vLines)).rgb;

    FragColor = vec4(beam(above, down) + beam(below, 1.0 - down), 1.0);
}
