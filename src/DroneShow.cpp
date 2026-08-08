/* SPDX-License-Identifier: GPL-2.0-or-later */
#include <kodi/addon-instance/Visualization.h>
#include <kodi/gui/gl/GL.h>
#include <kodi/gui/gl/Shader.h>

#include "TextFormation.h"

#include <algorithm>
#include <array>
#include <atomic>
#include <chrono>
#include <cctype>
#include <cmath>
#include <cstdint>
#include <functional>
#include <mutex>
#include <random>
#include <sstream>
#include <string>
#include <unordered_map>
#include <vector>

namespace
{
using Clock = std::chrono::steady_clock;
constexpr float PI = 3.14159265358979323846f;

struct Vec2
{
  float x{0.0f}, y{0.0f};
};

struct RGB
{
  float r, g, b;
};

// Five columns, low seven bits are pixels from top to bottom.
const std::unordered_map<char, std::array<uint8_t, 5>> FONT = {
    {'A',{0x7e,0x09,0x09,0x09,0x7e}}, {'B',{0x7f,0x49,0x49,0x49,0x36}},
    {'C',{0x3e,0x41,0x41,0x41,0x22}}, {'D',{0x7f,0x41,0x41,0x22,0x1c}},
    {'E',{0x7f,0x49,0x49,0x49,0x41}}, {'F',{0x7f,0x09,0x09,0x09,0x01}},
    {'G',{0x3e,0x41,0x49,0x49,0x7a}}, {'H',{0x7f,0x08,0x08,0x08,0x7f}},
    {'I',{0x41,0x41,0x7f,0x41,0x41}}, {'J',{0x20,0x40,0x41,0x3f,0x01}},
    {'K',{0x7f,0x08,0x14,0x22,0x41}}, {'L',{0x7f,0x40,0x40,0x40,0x40}},
    {'M',{0x7f,0x02,0x0c,0x02,0x7f}}, {'N',{0x7f,0x04,0x08,0x10,0x7f}},
    {'O',{0x3e,0x41,0x41,0x41,0x3e}}, {'P',{0x7f,0x09,0x09,0x09,0x06}},
    {'Q',{0x3e,0x41,0x51,0x21,0x5e}}, {'R',{0x7f,0x09,0x19,0x29,0x46}},
    {'S',{0x26,0x49,0x49,0x49,0x32}}, {'T',{0x01,0x01,0x7f,0x01,0x01}},
    {'U',{0x3f,0x40,0x40,0x40,0x3f}}, {'V',{0x1f,0x20,0x40,0x20,0x1f}},
    {'W',{0x7f,0x20,0x18,0x20,0x7f}}, {'X',{0x63,0x14,0x08,0x14,0x63}},
    {'Y',{0x03,0x04,0x78,0x04,0x03}}, {'Z',{0x61,0x51,0x49,0x45,0x43}},
    {'0',{0x3e,0x45,0x49,0x51,0x3e}}, {'1',{0x00,0x42,0x7f,0x40,0x00}},
    {'2',{0x62,0x51,0x49,0x49,0x46}}, {'3',{0x22,0x41,0x49,0x49,0x36}},
    {'4',{0x18,0x14,0x12,0x7f,0x10}}, {'5',{0x27,0x45,0x45,0x45,0x39}},
    {'6',{0x3e,0x49,0x49,0x49,0x30}}, {'7',{0x01,0x71,0x09,0x05,0x03}},
    {'8',{0x36,0x49,0x49,0x49,0x36}}, {'9',{0x06,0x49,0x49,0x29,0x1e}},
    {'!',{0x00,0x00,0x5f,0x00,0x00}}, {'?',{0x02,0x01,0x51,0x09,0x06}},
    {'-',{0x08,0x08,0x08,0x08,0x08}}, {'.',{0x00,0x40,0x60,0x00,0x00}},
    {'\'',{0x00,0x05,0x03,0x00,0x00}}, {'&',{0x36,0x49,0x55,0x22,0x50}},
    {'/',{0x60,0x10,0x08,0x04,0x03}}, {'_',{0x40,0x40,0x40,0x40,0x40}},
    {'#',{0x14,0x7f,0x14,0x7f,0x14}}, {' ',{0,0,0,0,0}}
};

std::vector<std::string> Words(const std::string& text)
{
  std::istringstream in(text);
  std::vector<std::string> out;
  for (std::string word; in >> word;)
    out.push_back(word);
  return out;
}

float Ease(float t)
{
  t = std::clamp(t, 0.0f, 1.0f);
  return t * t * (3.0f - 2.0f * t);
}
}

class ATTR_DLL_LOCAL CDroneShow : public kodi::addon::CAddonBase,
                                  public kodi::addon::CInstanceVisualization,
                                  public kodi::gui::gl::CShaderProgram
{
public:
#if defined(DRONESHOW_KODI22)
  bool Init() override;
  void DeInit() override;
  bool AudioStart(int channels, int samplesPerSec, int bitsPerSample) override;
  void AudioStop() override;
#else
  ADDON_STATUS Create() override;
  bool Start(int channels, int samplesPerSec, int bitsPerSample,
             const std::string& songName) override;
  void Stop() override;
#endif
  void AudioData(const float* data, size_t length) override;
  bool UpdateTrack(const kodi::addon::VisualizationTrack& track) override;
  void Render() override;
  ADDON_STATUS SetSetting(const std::string& name,
                          const kodi::addon::CSettingValue& value) override;
  void OnCompiledAndLinked() override;
  bool OnEnabled() override;

private:
  struct Phrase { std::string text; int halfBeats; };
  enum class TransitionMode { Zoom, GlowDim, Fade, Pixelize };
  void ResetShow(const std::string& title, const std::string& artist);
  bool Initialize();
  bool StartAudio();
  void StopAudio();
  void Shutdown();
  void BuildSequence();
  void ChoosePalette();
  void AdvanceFormation();
  std::vector<Vec2> TextPoints(const std::string& text) const;
  RGB DroneColor(size_t i, float pulse) const;
  double Now() const;

  std::mutex m_trackMutex;
  std::string m_title{"UNKNOWN TITLE"};
  std::string m_artist{"UNKNOWN ARTIST"};
  std::vector<Phrase> m_sequence;
  size_t m_phrase{0};
  int m_phraseTicks{0};
  uint32_t m_seed{1};
  std::mt19937 m_rng{1};
  std::array<RGB, 3> m_palette{};

  std::atomic<float> m_energy{0.0f};
  std::atomic<float> m_peak{0.0f};
  std::atomic<double> m_beatSeconds{0.5};
  std::atomic<double> m_audioOnsetTime{-10.0};
  float m_smoothedEnergy{0.0f};
  float m_energyFloor{0.02f};
  double m_previousOnset{-10.0};

  int m_droneCount{900};
  float m_transitionEnergy{0.55f};
  TransitionMode m_transitionMode{TransitionMode::Zoom};
  int m_previousTransition{-1};
  int m_alignment{1};
  UnicodeFormationFont m_font;
  float m_visualPulse{0.0f};
  double m_lastRenderTime{0.0};
  std::vector<Vec2> m_from;
  std::vector<Vec2> m_to;
  std::vector<Vec2> m_pos;
  double m_transitionStart{0.0};
  double m_nextHalfBeat{0.0};
  bool m_audioRunning{false};

  GLint m_uPointSize{-1}, m_uPulse{-1}, m_hPos{-1}, m_hColor{-1};
#ifdef HAS_GL
  GLuint m_vbo[2]{0, 0};
#endif
  bool m_ready{false};
};

double CDroneShow::Now() const
{
  return std::chrono::duration<double>(Clock::now().time_since_epoch()).count();
}

bool CDroneShow::Initialize()
{
  m_droneCount = std::clamp(kodi::addon::GetSettingInt("drone_count"), 300, 1800);
  m_transitionEnergy = static_cast<float>(kodi::addon::GetSettingFloat("transition_energy"));
  m_alignment = std::clamp(kodi::addon::GetSettingInt("text_alignment"), 0, 2);
  if (!m_font.Load(kodi::addon::GetAddonPath("resources/fonts/unifont.otf")))
  {
    kodi::Log(ADDON_LOG_ERROR, "Drone Show: unable to load Unicode formation font");
    return false;
  }
  const std::string base = kodi::addon::GetAddonPath("resources/shaders/" GL_TYPE_STRING "/");
  if (!LoadShaderFiles(base + "vert.glsl", base + "frag.glsl") || !CompileAndLink())
  {
    kodi::Log(ADDON_LOG_ERROR, "Drone Show: shader compilation failed");
    return false;
  }
#ifdef HAS_GL
  glGenBuffers(2, m_vbo);
#endif
  ResetShow(m_title, m_artist);
  m_ready = true;
  return true;
}

void CDroneShow::Shutdown()
{
  if (!m_ready) return;
#ifdef HAS_GL
  glBindBuffer(GL_ARRAY_BUFFER, 0);
  glDeleteBuffers(2, m_vbo);
#endif
  m_ready = false;
}

bool CDroneShow::StartAudio()
{
  m_audioRunning = true;
  m_nextHalfBeat = Now();
  m_lastRenderTime = m_nextHalfBeat;
  m_visualPulse = 0.0f;
  m_previousOnset = -10.0;
  m_beatSeconds.store(0.5f);
  return true;
}

void CDroneShow::StopAudio()
{
  m_audioRunning = false;
}

#if defined(DRONESHOW_KODI22)
bool CDroneShow::Init()
{
  return Initialize();
}

void CDroneShow::DeInit()
{
  StopAudio();
  Shutdown();
}

bool CDroneShow::AudioStart(int, int, int)
{
  return StartAudio();
}

void CDroneShow::AudioStop()
{
  StopAudio();
}
#else
ADDON_STATUS CDroneShow::Create()
{
  return Initialize() ? ADDON_STATUS_OK : ADDON_STATUS_PERMANENT_FAILURE;
}

bool CDroneShow::Start(int, int, int, const std::string&)
{
  return StartAudio();
}

void CDroneShow::Stop()
{
  StopAudio();
}
#endif

void CDroneShow::AudioData(const float* data, size_t length)
{
  if (!data || length == 0) return;
  double squares = 0.0;
  float peak = 0.0f;
  for (size_t i = 0; i < length; ++i)
  {
    const float v = std::abs(data[i]);
    squares += static_cast<double>(v) * v;
    peak = std::max(peak, v);
  }
  const float rms = std::sqrt(static_cast<float>(squares / length));
  m_smoothedEnergy += (rms - m_smoothedEnergy) * 0.18f;
  m_energyFloor += (rms - m_energyFloor) * (rms < m_energyFloor ? 0.08f : 0.003f);
  m_energy.store(m_smoothedEnergy);
  m_peak.store(peak);

  const double now = Now();
  const float threshold = std::max(0.035f, m_energyFloor * 1.65f);
  if (rms > threshold && rms > m_smoothedEnergy * 1.12f && now - m_previousOnset > 0.22)
  {
    const double interval = now - m_previousOnset;
    if (interval > 0.28 && interval < 1.15)
    {
      double beat = interval;
      if (beat < 0.32) beat *= 2.0;
      if (beat > 0.85) beat *= 0.5;
      m_beatSeconds.store(m_beatSeconds.load() * 0.78 + beat * 0.22);
    }
    m_previousOnset = now;
    m_audioOnsetTime.store(now);
  }
}

bool CDroneShow::UpdateTrack(const kodi::addon::VisualizationTrack& track)
{
  const std::string title = track.GetTitle().empty() ? "UNKNOWN TITLE" : track.GetTitle();
  const std::string artist = track.GetArtist().empty() ? "UNKNOWN ARTIST" : track.GetArtist();
  std::lock_guard<std::mutex> lock(m_trackMutex);
  if (title != m_title || artist != m_artist)
    ResetShow(title, artist);
  return true;
}

void CDroneShow::BuildSequence()
{
  m_sequence.clear();
  for (const auto& word : Words(m_title)) m_sequence.push_back({word, 2});
  m_sequence.push_back({m_title, 4});
  for (const auto& word : Words(m_artist)) m_sequence.push_back({word, 2});
  m_sequence.push_back({m_artist, 4});
}

void CDroneShow::ChoosePalette()
{
  std::uniform_real_distribution<float> hue(0.0f, 1.0f);
  const float h0 = hue(m_rng);
  auto hsv = [](float h, float s, float v) {
    h -= std::floor(h);
    const float x = h * 6.0f;
    const int sector = static_cast<int>(x);
    const float f = x - sector, p = v * (1.0f - s), q = v * (1.0f - s * f), t = v * (1.0f - s * (1.0f - f));
    switch (sector % 6) {
      case 0: return RGB{v,t,p}; case 1: return RGB{q,v,p}; case 2: return RGB{p,v,t};
      case 3: return RGB{p,q,v}; case 4: return RGB{t,p,v}; default: return RGB{v,p,q};
    }
  };
  m_palette = {hsv(h0,0.82f,1.0f), hsv(h0 + 0.12f,0.72f,1.0f), hsv(h0 + 0.55f,0.68f,1.0f)};
}

void CDroneShow::ResetShow(const std::string& title, const std::string& artist)
{
  m_title = title;
  m_artist = artist;
  m_seed = static_cast<uint32_t>(std::hash<std::string>{}(title + "\n" + artist));
  m_rng.seed(m_seed);
  ChoosePalette();
  BuildSequence();
  m_phrase = 0;
  m_phraseTicks = 0;
  m_from.clear(); m_to.clear(); m_pos.clear();
  m_nextHalfBeat = Now();
  AdvanceFormation();
}

std::vector<Vec2> CDroneShow::TextPoints(const std::string& raw) const
{
  std::vector<Vec2> points;
  const auto formation = m_font.MakePoints(
      raw, m_droneCount, m_alignment,
      m_seed ^ static_cast<uint32_t>(std::hash<std::string>{}(raw)));
  points.reserve(formation.size());
  for (const auto& point : formation)
    points.push_back({point.x, point.y});
  return points;
}

void CDroneShow::AdvanceFormation()
{
  if (m_sequence.empty()) return;
  if (m_pos.size() == static_cast<size_t>(m_droneCount)) m_from = m_pos;
  else
  {
    m_from.resize(m_droneCount);
    std::uniform_real_distribution<float> x(-1.0f,1.0f), y(-0.8f,0.8f);
    for (auto& p : m_from) p = {x(m_rng), y(m_rng)};
  }
  m_to = TextPoints(m_sequence[m_phrase].text);
  std::uniform_int_distribution<int> transitionChoice(0, 3);
  int choice = transitionChoice(m_rng);
  if (choice == m_previousTransition)
    choice = (choice + 1 + static_cast<int>(m_rng() % 3)) % 4;
  m_previousTransition = choice;
  m_transitionMode = static_cast<TransitionMode>(choice);
  m_pos = m_from;
  m_transitionStart = Now();
}

RGB CDroneShow::DroneColor(size_t i, float pulse) const
{
  const RGB& a = m_palette[i % 3];
  const RGB& b = m_palette[(i + 1) % 3];
  const float t = 0.35f + 0.35f * std::sin(static_cast<float>(i) * 0.071f + pulse * PI);
  return {a.r * (1-t) + b.r * t, a.g * (1-t) + b.g * t, a.b * (1-t) + b.b * t};
}

void CDroneShow::Render()
{
  if (!m_ready || m_sequence.empty()) return;
  std::lock_guard<std::mutex> lock(m_trackMutex);
  const double now = Now();
  const double halfBeat = std::clamp(m_beatSeconds.load() * 0.5, 0.14, 0.52);
  const double onset = m_audioOnsetTime.load();
  if (onset > m_nextHalfBeat - halfBeat * 0.35 && onset < now + 0.02)
    m_nextHalfBeat = onset;
  while (now >= m_nextHalfBeat)
  {
    m_nextHalfBeat += halfBeat;
    if (++m_phraseTicks >= m_sequence[m_phrase].halfBeats)
    {
      m_phraseTicks = 0;
      m_phrase = (m_phrase + 1) % m_sequence.size();
      AdvanceFormation();
    }
  }

  const float transition = Ease(static_cast<float>((now - m_transitionStart) / (halfBeat * 1.15)));
  const float delta = static_cast<float>(std::clamp(now - m_lastRenderTime, 0.0, 0.1));
  m_lastRenderTime = now;
  const float targetPulse = std::clamp(m_energy.load() * 6.0f + m_peak.load() * 0.08f, 0.0f, 1.0f);
  const float response = targetPulse > m_visualPulse ? 9.0f : 3.5f;
  m_visualPulse += (targetPulse - m_visualPulse) * (1.0f - std::exp(-response * delta));
  const float pulse = m_visualPulse;
  std::vector<float> vertices(m_droneCount * 2), colors(m_droneCount * 3);
  for (int i = 0; i < m_droneCount; ++i)
  {
    const float delay = (i % 17) * 0.012f;
    const float t = Ease(std::clamp((transition - delay) / (1.0f - delay), 0.0f, 1.0f));
    const Vec2 a = m_from[i], b = m_to[i];
    const float arc = std::sin(t * PI) * m_transitionEnergy;
    const float angle = i * 2.399963f + static_cast<float>(now) * 0.55f;
    const float breathe = 1.0f + pulse * 0.012f;
    Vec2 point{a.x + (b.x-a.x)*t + std::cos(angle)*arc,
               a.y + (b.y-a.y)*t + std::sin(angle)*arc*0.55f};
    float visibility = 1.0f;
    if (m_transitionMode == TransitionMode::Zoom)
    {
      if (t < 0.5f)
      {
        const float zoom = 1.0f - 0.78f * Ease(t * 2.0f);
        point = {a.x * zoom, a.y * zoom};
      }
      else
      {
        const float zoom = 0.22f + 0.78f * Ease((t - 0.5f) * 2.0f);
        point = {b.x * zoom, b.y * zoom};
      }
      visibility = 0.25f + 0.75f * std::abs(t * 2.0f - 1.0f);
    }
    else if (m_transitionMode == TransitionMode::GlowDim)
    {
      const float glowWave = std::sin(t * PI * 2.0f);
      visibility = std::clamp(1.0f + glowWave * 0.7f, 0.3f, 1.7f);
      const float glowScale = 1.0f + glowWave * 0.045f;
      point = {point.x * glowScale, point.y * glowScale};
    }
    else if (m_transitionMode == TransitionMode::Fade)
      visibility = 0.08f + 0.92f * std::abs(t * 2.0f - 1.0f);
    else if (m_transitionMode == TransitionMode::Pixelize)
    {
      const float grid = std::sin(t * PI) * 0.13f;
      if (grid > 0.001f)
      {
        point.x = std::round(point.x / grid) * grid;
        point.y = std::round(point.y / grid) * grid;
      }
    }
    m_pos[i] = {point.x * breathe, point.y * breathe};
    vertices[i*2] = m_pos[i].x;
    vertices[i*2+1] = m_pos[i].y;
    const RGB c = DroneColor(i, pulse);
    colors[i*3] = c.r * visibility; colors[i*3+1] = c.g * visibility; colors[i*3+2] = c.b * visibility;
  }

  EnableShader();
#ifdef HAS_GL
  glBindBuffer(GL_ARRAY_BUFFER, m_vbo[0]);
  glBufferData(GL_ARRAY_BUFFER, vertices.size()*sizeof(float), vertices.data(), GL_STREAM_DRAW);
  glVertexAttribPointer(m_hPos, 2, GL_FLOAT, GL_FALSE, 0, nullptr);
  glBindBuffer(GL_ARRAY_BUFFER, m_vbo[1]);
  glBufferData(GL_ARRAY_BUFFER, colors.size()*sizeof(float), colors.data(), GL_STREAM_DRAW);
  glVertexAttribPointer(m_hColor, 3, GL_FLOAT, GL_FALSE, 0, nullptr);
#else
  glVertexAttribPointer(m_hPos, 2, GL_FLOAT, GL_FALSE, 0, vertices.data());
  glVertexAttribPointer(m_hColor, 3, GL_FLOAT, GL_FALSE, 0, colors.data());
#endif
  glEnableVertexAttribArray(m_hPos);
  glEnableVertexAttribArray(m_hColor);
  glEnable(GL_BLEND);
  glBlendFunc(GL_SRC_ALPHA, GL_ONE);
#ifdef HAS_GL
  glEnable(GL_PROGRAM_POINT_SIZE);
#endif
  glDrawArrays(GL_POINTS, 0, m_droneCount);
#ifdef HAS_GL
  glDisable(GL_PROGRAM_POINT_SIZE);
#endif
  glDisableVertexAttribArray(m_hPos);
  glDisableVertexAttribArray(m_hColor);
  glBlendFunc(GL_SRC_ALPHA, GL_ONE_MINUS_SRC_ALPHA);
  DisableShader();
}

ADDON_STATUS CDroneShow::SetSetting(const std::string& name,
                                    const kodi::addon::CSettingValue& value)
{
  std::lock_guard<std::mutex> lock(m_trackMutex);
  if (name == "drone_count")
  {
    m_droneCount = std::clamp(value.GetInt(), 300, 1800);
    AdvanceFormation();
    return ADDON_STATUS_OK;
  }
  if (name == "transition_energy")
  {
    m_transitionEnergy = static_cast<float>(value.GetFloat());
    return ADDON_STATUS_OK;
  }
  if (name == "text_alignment")
  {
    m_alignment = std::clamp(value.GetInt(), 0, 2);
    AdvanceFormation();
    return ADDON_STATUS_OK;
  }
  return ADDON_STATUS_UNKNOWN;
}

void CDroneShow::OnCompiledAndLinked()
{
  m_uPointSize = glGetUniformLocation(ProgramHandle(), "u_pointSize");
  m_uPulse = glGetUniformLocation(ProgramHandle(), "u_pulse");
  m_hPos = glGetAttribLocation(ProgramHandle(), "a_position");
  m_hColor = glGetAttribLocation(ProgramHandle(), "a_color");
}

bool CDroneShow::OnEnabled()
{
  const float dpiScale = std::max(1.0f, Width() / 1920.0f);
  glUniform1f(m_uPointSize, std::clamp(5.0f * dpiScale, 3.0f, 10.0f));
  glUniform1f(m_uPulse, m_visualPulse);
  return true;
}

ADDONCREATOR(CDroneShow)
