#version 330 core
layout (location = 0) in vec3 aPos;
layout (location = 1) in vec2 wingSpan;
layout (location = 2) in vec4 aColor;
layout (location = 3) in mat4 instanceMatrix;

out vec4 Color;

uniform mat4 projection;
uniform mat4 view;

void main()
{
    vec2 p = aPos.xy;
    if (aPos.z > 0.5) {
        float root = sign(p.y) * 0.19;
        float span = p.y > 0.0 ? wingSpan.x : wingSpan.y;
        p.y = root + (p.y - root) * span;
    }
    gl_Position = projection * view * instanceMatrix * vec4(p, 1.0, 1.0);
    Color = aColor;
}
