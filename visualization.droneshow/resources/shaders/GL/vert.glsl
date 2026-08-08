#version 150
uniform float u_pointSize;
uniform float u_pulse;
in vec2 a_position;
in vec3 a_color;
out vec3 v_color;
void main()
{
  gl_Position = vec4(a_position, 0.0, 1.0);
  gl_PointSize = u_pointSize * (1.0 + 0.18 * u_pulse);
  v_color = a_color;
}
