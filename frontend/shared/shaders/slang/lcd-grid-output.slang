#version 450

// lcd-grid-output: puts the rows together.
//
// Last step of a light version of the preset lcd-grid-v2-gba-color. The
// original works everything out for each pixel of the screen, which takes the
// PowerVR GE8300 several times as long as a frame lasts. Here
// lcd-grid-columns, lcd-grid-rows and lcd-grid-across do the long sums on a
// few pixels, and this step has three texture reads and a power left.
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
layout(location = 0) out vec2 vUpper;
layout(location = 1) out vec2 vLower;
layout(location = 2) out vec2 vShare;

void main()
{
    gl_Position = global.MVP * Position;
    vUpper = TexCoord - vec2(0.0, 0.4999 * global.OriginalSize.w);
    vLower = TexCoord + vec2(0.0, 0.5001 * global.OriginalSize.w);
    vShare = vec2(0.5, TexCoord.y);
}

#pragma stage fragment
layout(location = 0) in vec2 vUpper;
layout(location = 1) in vec2 vLower;
layout(location = 2) in vec2 vShare;
layout(location = 0) out vec4 FragColor;
layout(set = 0, binding = 2) uniform sampler2D GridAcross;
layout(set = 0, binding = 3) uniform sampler2D GridRows;

void main()
{
    vec2 share = texture(GridRows, vShare).rg;
    vec3 c = texture(GridAcross, vUpper).rgb * share.r
           + texture(GridAcross, vLower).rgb * share.g;

    FragColor = vec4(pow(c, vec3(1.0 / 2.2)), 1.0);
}
