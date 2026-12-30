#version 450

// lcd-grid-rows: how much each row of the screen shows of the game's row above
// it (red) and below it (green).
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
layout(set = 0, binding = 2) uniform sampler2D Source;

// integral of (1 - 2x^4 + x^6)^2
vec2 smear(vec2 z)
{
    vec2 q = z * z;
    return z * (1.0 + q * q * (-4.0/5.0 + q * (2.0/7.0
         + q * (4.0/9.0 + q * (-4.0/11.0 + q * (1.0/13.0))))));
}

void main()
{
    float sub = fract(vTexCoord.y * global.OriginalSize.y - 0.4999);
    float width = global.OriginalSize.y * global.FinalViewportSize.w;

    vec2 at = vec2(sub, sub - 1.0);
    vec2 lo = clamp((at - width * 0.5) / 0.63, -1.0, 1.0);
    vec2 hi = clamp((at + width * 0.5) / 0.63, -1.0, 1.0);

    FragColor = vec4(0.63 * (smear(hi) - smear(lo)) / width, 0.0, 1.0);
}
