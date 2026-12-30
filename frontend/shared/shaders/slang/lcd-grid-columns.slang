#version 450

// lcd-grid-columns: how much each column of the screen shows of the red, green
// and blue stripe of the game pixel to its left (upper line) and to its right
// (lower line).
//
// The curves are those of lcd-grid-v2 by cgwg (GPL-2.0-or-later). There they
// are worked out for every pixel of the screen; they only depend on the column
// or on the row, so here a line of pixels each is enough.
//
// SPDX-License-Identifier: GPL-2.0-or-later

layout(std140, set = 0, binding = 0) uniform UBO
{
    mat4 MVP;
    vec4 OriginalSize;
    vec4 FinalViewportSize;
    float BGR;
} global;

#pragma parameter BGR "BGR" 1.0 0.0 1.0 1.0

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

// integral of (1 - x^2 - x^4 + x^6)^2
vec3 smear(vec3 z)
{
    vec3 q = z * z;
    return z * (1.0 + q * (-2.0/3.0 + q * (-1.0/5.0 + q * (4.0/7.0
         + q * (-1.0/9.0 + q * (-2.0/11.0 + q * (1.0/13.0)))))));
}

void main()
{
    float pos = vTexCoord.x * global.OriginalSize.x - 0.4999;
    float sub = fract(pos) * 3.0;
    float width = global.OriginalSize.x * global.FinalViewportSize.z * 3.0;

    if (vTexCoord.y > 0.5)
        sub -= 3.0;
    vec3 at = vec3(sub + 1.0, sub, sub - 1.0);
    vec3 lo = clamp((at - width * 0.5) / 1.5, -1.0, 1.0);
    vec3 hi = clamp((at + width * 0.5) / 1.5, -1.0, 1.0);
    vec3 share = 1.5 * (smear(hi) - smear(lo)) / width;

    FragColor = vec4(global.BGR > 0.5 ? share.bgr : share, 1.0);
}
