#version 450

// lcd-grid-linear: the picture in linear light, at the game's own size.
//
// One step of PaperPlane's light version of lcd-grid-v2 (see
// lcd-grid-output.slang). The pass draws into an sRGB framebuffer, so the
// value is stored without a loss that can be seen.
//
// SPDX-License-Identifier: GPL-2.0-or-later

layout(push_constant) uniform Push { float gain; float gamma; float blacklevel; } params;

#pragma parameter gain       "Gain"        1.0 0.5 2.0 0.05
#pragma parameter gamma      "LCD Gamma"   2.2 0.5 5.0 0.1
#pragma parameter blacklevel "Black level" 0.0 0.0 0.5 0.01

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

void main()
{
    vec3 c = texture(Source, vTexCoord).rgb * params.gain + params.blacklevel;
    FragColor = vec4(pow(c, vec3(params.gamma)), 1.0);
}
