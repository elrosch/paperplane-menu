#version 450

// lcd-grid-across: puts the coloured stripes of the LCD into every row of the
// game's picture, and the colours of a GBA's screen on top.
//
// The colour table is the sRGB profile of gba-color by Pokefan531 and hunterk
// (public domain). Its sums can be made here, before the rows are put
// together, because all of this is linear light.
//
// SPDX-License-Identifier: GPL-2.0-or-later

layout(push_constant) uniform Push { float gba_colors; } params;

#pragma parameter gba_colors "GBA colours" 1.0 0.0 1.0 1.0

layout(std140, set = 0, binding = 0) uniform UBO
{
    mat4 MVP;
    vec4 OriginalSize;
} global;

#pragma stage vertex
layout(location = 0) in vec4 Position;
layout(location = 1) in vec2 TexCoord;
layout(location = 0) out vec2 vLeft;
layout(location = 1) out vec2 vRight;
layout(location = 2) out vec2 vShareLeft;
layout(location = 3) out vec2 vShareRight;

void main()
{
    gl_Position = global.MVP * Position;
    vLeft  = TexCoord - vec2(0.4999 * global.OriginalSize.z, 0.0);
    vRight = TexCoord + vec2(0.5001 * global.OriginalSize.z, 0.0);
    vShareLeft  = vec2(TexCoord.x, 0.25);
    vShareRight = vec2(TexCoord.x, 0.75);
}

#pragma stage fragment
layout(location = 0) in vec2 vLeft;
layout(location = 1) in vec2 vRight;
layout(location = 2) in vec2 vShareLeft;
layout(location = 3) in vec2 vShareRight;
layout(location = 0) out vec4 FragColor;
layout(set = 0, binding = 2) uniform sampler2D GridLinear;
layout(set = 0, binding = 3) uniform sampler2D GridColumnsFeedback;

const mat3 GBA = 0.91 * mat3(
     0.905, 0.10, 0.1575,
     0.195, 0.65, 0.1425,
    -0.10,  0.25, 0.70);

void main()
{
    vec3 c = texture(GridLinear, vLeft).rgb  * texture(GridColumnsFeedback, vShareLeft).rgb
           + texture(GridLinear, vRight).rgb * texture(GridColumnsFeedback, vShareRight).rgb;

    FragColor = vec4(params.gba_colors > 0.5 ? GBA * c : c, 1.0);
}
