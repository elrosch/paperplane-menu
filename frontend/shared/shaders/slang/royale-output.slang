#version 450

// royale-output: the mask over the lines, plus the glow.
//
// Last step of a light version of CRT Royale by TroggleMonkey (GPL-2.0-or-
// later). The original needs far longer than a frame lasts on a PowerVR
// GE8300. This one keeps its beam, its slot mask (3 pixels for red, green and
// blue), the glow and the haze, but not its curved glass or its dark border.
//
// royale-mask.png is Royale's own slot mask, made as small as Royale makes it
// for a screen of this size, / 0.65.
//
// SPDX-License-Identifier: GPL-2.0-or-later

layout(std140, set = 0, binding = 0) uniform UBO
{
    mat4 MVP;
    vec4 OriginalSize;
    vec4 OutputSize;
} global;

#pragma stage vertex
layout(location = 0) in vec4 Position;
layout(location = 1) in vec2 TexCoord;
layout(location = 0) out vec2 vTexCoord;
layout(location = 1) out vec2 vMask;

void main()
{
    gl_Position = global.MVP * Position;
    vTexCoord = TexCoord;
    vMask = TexCoord * global.OutputSize.xy / 24.0;
}

#pragma stage fragment
layout(location = 0) in vec2 vTexCoord;
layout(location = 1) in vec2 vMask;
layout(location = 0) out vec4 FragColor;
layout(set = 0, binding = 2) uniform sampler2D Glow;
layout(set = 0, binding = 3) uniform sampler2D Scanlines;
layout(set = 0, binding = 4) uniform sampler2D MaskTile;

void main()
{
    // 0.925: what the haze leaves. 46 / 255: the average of the mask.
    const float gain = 0.925 * 1.6 * 0.65 * 255.0 / 46.0;

    vec3 c = texture(Scanlines, vTexCoord).rgb * texture(MaskTile, vMask).rgb * gain
           + texture(Glow, vTexCoord).rgb;

    FragColor = vec4(pow(min(c, 1.0), vec3(1.0 / 2.2)), 1.0);
}
