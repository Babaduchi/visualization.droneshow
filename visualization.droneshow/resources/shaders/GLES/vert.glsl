#version 100
uniform float u_pointSize;
uniform float u_pulse;
attribute vec2 a_position;
attribute vec3 a_color;
varying vec3 v_color;
void main()
{
  gl_Position = vec4(a_position, 0.0, 1.0);
  gl_PointSize = u_pointSize * (1.0 + 0.18 * u_pulse);
  v_color = a_color;
}
