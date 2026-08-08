/* SPDX-License-Identifier: GPL-2.0-or-later */
#include <Windows.h>
#include <d3d11_1.h>
#include <kodi/addon-instance/Visualization.h>

#include "TextFormation.h"

#include <algorithm>
#include <array>
#include <atomic>
#include <chrono>
#include <cmath>
#include <cctype>
#include <cstdint>
#include <cstring>
#include <functional>
#include <mutex>
#include <random>
#include <sstream>
#include <string>
#include <unordered_map>
#include <vector>

namespace
{
#include "DronePixelShader.inc"
#include "DroneVertexShader.inc"

using Clock = std::chrono::steady_clock;
constexpr float PI = 3.14159265358979323846f;
constexpr size_t MAX_DRONES = 1800;
constexpr size_t MAX_VERTICES = MAX_DRONES * 6;

struct Vec2 { float x{0}, y{0}; };
struct RGB { float r, g, b; };
struct Vertex { float x, y, u, v, r, g, b, a; };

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
  {'!',{0,0,0x5f,0,0}}, {'?',{0x02,0x01,0x51,0x09,0x06}},
  {'-',{0x08,0x08,0x08,0x08,0x08}}, {'.',{0,0x40,0x60,0,0}},
  {'\'',{0,0x05,0x03,0,0}}, {'&',{0x36,0x49,0x55,0x22,0x50}},
  {'/',{0x60,0x10,0x08,0x04,0x03}}, {'_',{0x40,0x40,0x40,0x40,0x40}},
  {'#',{0x14,0x7f,0x14,0x7f,0x14}}, {' ',{0,0,0,0,0}}
};

std::vector<std::string> Words(const std::string& text)
{
  std::istringstream input(text); std::vector<std::string> result;
  for (std::string word; input >> word;) result.push_back(word);
  return result;
}

float Ease(float value)
{
  value = std::clamp(value, 0.0f, 1.0f);
  return value * value * (3.0f - 2.0f * value);
}
}

class CDroneShowDirectX : public kodi::addon::CAddonBase,
                          public kodi::addon::CInstanceVisualization
{
public:
  ~CDroneShowDirectX() override { ReleaseResources(); }
#if defined(DRONESHOW_KODI22)
  bool Init() override { return Initialize(); }
  void DeInit() override { StopAudio(); ReleaseResources(); }
  bool AudioStart(int, int, int) override { return StartAudio(); }
  void AudioStop() override { StopAudio(); }
#else
  ADDON_STATUS Create() override { return Initialize() ? ADDON_STATUS_OK : ADDON_STATUS_PERMANENT_FAILURE; }
  bool Start(int, int, int, const std::string&) override { return StartAudio(); }
  void Stop() override { StopAudio(); }
#endif
  void AudioData(const float* data, size_t length) override;
  bool UpdateTrack(const kodi::addon::VisualizationTrack& track) override;
  void Render() override;
  ADDON_STATUS SetSetting(const std::string& name, const kodi::addon::CSettingValue& value) override;

private:
  struct Phrase { std::string text; int halfBeats; };
  enum class TransitionMode { Zoom, GlowDim, Fade, Pixelize };
  bool Initialize(); bool StartAudio(); void StopAudio();
  bool CreateRenderer(); void ReleaseResources();
  void ResetShow(const std::string& title, const std::string& artist);
  void BuildSequence(); void ChoosePalette(); void AdvanceFormation();
  std::vector<Vec2> TextPoints(const std::string& text) const;
  RGB DroneColor(size_t index, float pulse) const;
  void AddDrone(Vec2 point, float size, RGB color, float alpha);
  double Now() const { return std::chrono::duration<double>(Clock::now().time_since_epoch()).count(); }

  ID3D11Device* m_device{nullptr}; ID3D11DeviceContext* m_context{nullptr};
  ID3D11VertexShader* m_vertexShader{nullptr}; ID3D11PixelShader* m_pixelShader{nullptr};
  ID3D11InputLayout* m_inputLayout{nullptr}; ID3D11Buffer* m_vertexBuffer{nullptr};
  ID3D11BlendState* m_blendState{nullptr}; ID3D11DepthStencilState* m_depthState{nullptr};
  ID3D11RasterizerState* m_rasterState{nullptr};
  std::vector<Vertex> m_vertices;

  std::mutex m_trackMutex; std::string m_title{"UNKNOWN TITLE"}, m_artist{"UNKNOWN ARTIST"};
  std::vector<Phrase> m_sequence; size_t m_phrase{0}; int m_phraseTicks{0};
  uint32_t m_seed{1}; std::mt19937 m_rng{1}; std::array<RGB,3> m_palette{};
  std::atomic<float> m_energy{0}, m_peak{0}; std::atomic<double> m_beatSeconds{0.5}, m_audioOnsetTime{-10};
  float m_smoothedEnergy{0}, m_energyFloor{0.02f}; double m_previousOnset{-10};
  int m_droneCount{900}; float m_transitionEnergy{0.55f}; int m_alignment{1};
  TransitionMode m_transitionMode{TransitionMode::Zoom}; int m_previousTransition{-1};
  UnicodeFormationFont m_font; float m_visualPulse{0};
  std::vector<Vec2> m_from, m_to, m_pos; double m_transitionStart{0}, m_nextHalfBeat{0}, m_lastRenderTime{0};
  std::atomic<bool> m_running{false}; bool m_ready{false};
};

bool CDroneShowDirectX::CreateRenderer()
{
  if (FAILED(m_device->CreateVertexShader(DroneVertexShaderCode, sizeof(DroneVertexShaderCode), nullptr, &m_vertexShader)) ||
      FAILED(m_device->CreatePixelShader(DronePixelShaderCode, sizeof(DronePixelShaderCode), nullptr, &m_pixelShader))) return false;
  const D3D11_INPUT_ELEMENT_DESC layout[] = {
    {"POSITION",0,DXGI_FORMAT_R32G32_FLOAT,0,0,D3D11_INPUT_PER_VERTEX_DATA,0},
    {"TEXCOORD",0,DXGI_FORMAT_R32G32_FLOAT,0,8,D3D11_INPUT_PER_VERTEX_DATA,0},
    {"COLOR",0,DXGI_FORMAT_R32G32B32A32_FLOAT,0,16,D3D11_INPUT_PER_VERTEX_DATA,0}};
  if (FAILED(m_device->CreateInputLayout(layout, ARRAYSIZE(layout), DroneVertexShaderCode,
                                         sizeof(DroneVertexShaderCode), &m_inputLayout))) return false;
  D3D11_BUFFER_DESC buffer{}; buffer.ByteWidth=sizeof(Vertex)*MAX_VERTICES;
  buffer.Usage=D3D11_USAGE_DYNAMIC; buffer.BindFlags=D3D11_BIND_VERTEX_BUFFER; buffer.CPUAccessFlags=D3D11_CPU_ACCESS_WRITE;
  if (FAILED(m_device->CreateBuffer(&buffer,nullptr,&m_vertexBuffer))) return false;
  D3D11_BLEND_DESC blend{}; auto& rt=blend.RenderTarget[0]; rt.BlendEnable=TRUE;
  rt.SrcBlend=D3D11_BLEND_SRC_ALPHA; rt.DestBlend=D3D11_BLEND_ONE; rt.BlendOp=D3D11_BLEND_OP_ADD;
  rt.SrcBlendAlpha=D3D11_BLEND_ONE; rt.DestBlendAlpha=D3D11_BLEND_ONE; rt.BlendOpAlpha=D3D11_BLEND_OP_ADD;
  rt.RenderTargetWriteMask=D3D11_COLOR_WRITE_ENABLE_ALL;
  if (FAILED(m_device->CreateBlendState(&blend,&m_blendState))) return false;
  D3D11_DEPTH_STENCIL_DESC depth{}; depth.DepthEnable=FALSE; depth.StencilEnable=FALSE;
  if (FAILED(m_device->CreateDepthStencilState(&depth,&m_depthState))) return false;
  D3D11_RASTERIZER_DESC raster{}; raster.FillMode=D3D11_FILL_SOLID; raster.CullMode=D3D11_CULL_NONE; raster.DepthClipEnable=TRUE;
  return SUCCEEDED(m_device->CreateRasterizerState(&raster,&m_rasterState));
}

bool CDroneShowDirectX::Initialize()
{
  m_context=static_cast<ID3D11DeviceContext*>(Device()); if(!m_context) return false;
  m_context->GetDevice(&m_device); if(!m_device || !CreateRenderer()) { ReleaseResources(); return false; }
  m_droneCount=std::clamp(kodi::addon::GetSettingInt("drone_count"),300,1800);
  m_transitionEnergy=kodi::addon::GetSettingFloat("transition_energy");
  m_alignment=std::clamp(kodi::addon::GetSettingInt("text_alignment"),0,2);
  if(!m_font.Load(kodi::addon::GetAddonPath("resources/fonts/unifont.otf"))){kodi::Log(ADDON_LOG_ERROR,"Drone Show: unable to load Unicode formation font");ReleaseResources();return false;}
  m_vertices.reserve(MAX_VERTICES); ResetShow(m_title,m_artist); m_ready=true;
  kodi::Log(ADDON_LOG_INFO,"Drone Show Direct3D initialized for %dx%d",Width(),Height()); return true;
}

void CDroneShowDirectX::ReleaseResources()
{
#define RELEASE(x) if(x){x->Release();x=nullptr;}
  RELEASE(m_rasterState); RELEASE(m_depthState); RELEASE(m_blendState); RELEASE(m_vertexBuffer);
  RELEASE(m_inputLayout); RELEASE(m_pixelShader); RELEASE(m_vertexShader); RELEASE(m_device);
#undef RELEASE
  m_ready=false;
}

bool CDroneShowDirectX::StartAudio()
{
  if(!m_ready) return false; m_running=true; m_nextHalfBeat=Now(); m_lastRenderTime=m_nextHalfBeat; m_visualPulse=0; m_previousOnset=-10; m_beatSeconds=.5; return true;
}
void CDroneShowDirectX::StopAudio(){m_running=false; m_energy=0; m_peak=0;}

void CDroneShowDirectX::AudioData(const float* data,size_t length)
{
  if(!m_running || !data || !length) return; double squares=0; float peak=0;
  for(size_t i=0;i<length;++i){float v=std::abs(data[i]); squares+=v*v; peak=std::max(peak,v);}
  float rms=std::sqrt(static_cast<float>(squares/length));
  m_smoothedEnergy+=(rms-m_smoothedEnergy)*.18f;
  m_energyFloor+=(rms-m_energyFloor)*(rms<m_energyFloor?.08f:.003f); m_energy=m_smoothedEnergy; m_peak=peak;
  double now=Now(); float threshold=std::max(.035f,m_energyFloor*1.65f);
  if(rms>threshold && rms>m_smoothedEnergy*1.12f && now-m_previousOnset>.22){
    double interval=now-m_previousOnset;
    if(interval>.28&&interval<1.15){double beat=interval;if(beat<.32)beat*=2;if(beat>.85)beat*=.5;m_beatSeconds=m_beatSeconds.load()*.78+beat*.22;}
    m_previousOnset=now;m_audioOnsetTime=now;
  }
}

bool CDroneShowDirectX::UpdateTrack(const kodi::addon::VisualizationTrack& track)
{
  std::string title=track.GetTitle().empty()?"UNKNOWN TITLE":track.GetTitle();
  std::string artist=track.GetArtist().empty()?"UNKNOWN ARTIST":track.GetArtist();
  std::lock_guard<std::mutex> lock(m_trackMutex); if(title!=m_title||artist!=m_artist)ResetShow(title,artist); return true;
}

void CDroneShowDirectX::BuildSequence()
{
  m_sequence.clear(); for(auto& word:Words(m_title))m_sequence.push_back({word,2}); m_sequence.push_back({m_title,4});
  for(auto& word:Words(m_artist))m_sequence.push_back({word,2}); m_sequence.push_back({m_artist,4});
}

void CDroneShowDirectX::ChoosePalette()
{
  std::uniform_real_distribution<float> randomHue(0,1); float h0=randomHue(m_rng);
  auto hsv=[](float h,float s,float v){h-=std::floor(h);float x=h*6,f=x-static_cast<int>(x),p=v*(1-s),q=v*(1-s*f),t=v*(1-s*(1-f));
    switch(static_cast<int>(x)%6){case 0:return RGB{v,t,p};case 1:return RGB{q,v,p};case 2:return RGB{p,v,t};case 3:return RGB{p,q,v};case 4:return RGB{t,p,v};default:return RGB{v,p,q};}};
  m_palette={hsv(h0,.82f,1),hsv(h0+.12f,.72f,1),hsv(h0+.55f,.68f,1)};
}

void CDroneShowDirectX::ResetShow(const std::string& title,const std::string& artist)
{
  m_title=title;m_artist=artist;m_seed=static_cast<uint32_t>(std::hash<std::string>{}(title+'\n'+artist));m_rng.seed(m_seed);
  ChoosePalette();BuildSequence();m_phrase=0;m_phraseTicks=0;m_from.clear();m_to.clear();m_pos.clear();m_nextHalfBeat=Now();AdvanceFormation();
}

std::vector<Vec2> CDroneShowDirectX::TextPoints(const std::string& raw) const
{
  std::vector<Vec2> points;const auto formation=m_font.MakePoints(raw,m_droneCount,m_alignment,m_seed^static_cast<uint32_t>(std::hash<std::string>{}(raw)));
  points.reserve(formation.size());for(const auto& point:formation)points.push_back({point.x,point.y});return points;
}

void CDroneShowDirectX::AdvanceFormation()
{
  if(m_sequence.empty())return;if(m_pos.size()==size_t(m_droneCount))m_from=m_pos;else{m_from.resize(m_droneCount);
    std::uniform_real_distribution<float>x(-1,1),y(-.8f,.8f);for(auto& p:m_from)p={x(m_rng),y(m_rng)};}
  m_to=TextPoints(m_sequence[m_phrase].text);std::uniform_int_distribution<int>choiceDistribution(0,3);int choice=choiceDistribution(m_rng);
  if(choice==m_previousTransition)choice=(choice+1+int(m_rng()%3))%4;m_previousTransition=choice;m_transitionMode=static_cast<TransitionMode>(choice);
  m_pos=m_from;m_transitionStart=Now();
}

RGB CDroneShowDirectX::DroneColor(size_t i,float pulse) const
{
  const RGB&a=m_palette[i%3],&b=m_palette[(i+1)%3];float t=.35f+.35f*std::sin(float(i)*.071f+pulse*PI);
  return {a.r*(1-t)+b.r*t,a.g*(1-t)+b.g*t,a.b*(1-t)+b.b*t};
}

void CDroneShowDirectX::AddDrone(Vec2 p,float size,RGB c,float alpha)
{
  if(m_vertices.size()+6>MAX_VERTICES)return;float x0=p.x-size,x1=p.x+size,y0=p.y-size,y1=p.y+size;
  Vertex v0{x0,y0,-1,-1,c.r,c.g,c.b,alpha},v1{x1,y0,1,-1,c.r,c.g,c.b,alpha},v2{x1,y1,1,1,c.r,c.g,c.b,alpha},v3{x0,y1,-1,1,c.r,c.g,c.b,alpha};
  m_vertices.insert(m_vertices.end(),{v0,v1,v2,v2,v3,v0});
}

void CDroneShowDirectX::Render()
{
  if(!m_ready||!m_running||m_sequence.empty())return;std::lock_guard<std::mutex>lock(m_trackMutex);double now=Now();
  double halfBeat=std::clamp(m_beatSeconds.load()*.5,.14,.52),onset=m_audioOnsetTime.load();
  if(onset>m_nextHalfBeat-halfBeat*.35&&onset<now+.02)m_nextHalfBeat=onset;
  while(now>=m_nextHalfBeat){m_nextHalfBeat+=halfBeat;if(++m_phraseTicks>=m_sequence[m_phrase].halfBeats){m_phraseTicks=0;m_phrase=(m_phrase+1)%m_sequence.size();AdvanceFormation();}}
  float transition=Ease(float((now-m_transitionStart)/(halfBeat*1.15)));float delta=float(std::clamp(now-m_lastRenderTime,0.0,.1));m_lastRenderTime=now;
  float targetPulse=std::clamp(m_energy.load()*6+m_peak.load()*.08f,0.f,1.f),response=targetPulse>m_visualPulse?9.f:3.5f;
  m_visualPulse+=(targetPulse-m_visualPulse)*(1-std::exp(-response*delta));float pulse=m_visualPulse;
  m_vertices.clear();float droneSize=std::clamp(5.f/std::max(640,Height()),.006f,.014f)*(1+.18f*pulse);
  for(int i=0;i<m_droneCount;++i){float delay=(i%17)*.012f,t=Ease(std::clamp((transition-delay)/(1-delay),0.f,1.f));Vec2 a=m_from[i],b=m_to[i];
    float arc=std::sin(t*PI)*m_transitionEnergy,angle=i*2.399963f+float(now)*.55f,breathe=1+pulse*.012f,visibility=1;
    Vec2 point{a.x+(b.x-a.x)*t+std::cos(angle)*arc,a.y+(b.y-a.y)*t+std::sin(angle)*arc*.55f};
    if(m_transitionMode==TransitionMode::Zoom){if(t<.5f){float zoom=1-.78f*Ease(t*2);point={a.x*zoom,a.y*zoom};}else{float zoom=.22f+.78f*Ease((t-.5f)*2);point={b.x*zoom,b.y*zoom};}visibility=.25f+.75f*std::abs(t*2-1);}
    else if(m_transitionMode==TransitionMode::GlowDim){float glowWave=std::sin(t*PI*2),glowScale=1+glowWave*.045f;visibility=std::clamp(1+glowWave*.7f,.3f,1.7f);point={point.x*glowScale,point.y*glowScale};}
    else if(m_transitionMode==TransitionMode::Fade)visibility=.08f+.92f*std::abs(t*2-1);
    else if(m_transitionMode==TransitionMode::Pixelize){float grid=std::sin(t*PI)*.13f;if(grid>.001f){point.x=std::round(point.x/grid)*grid;point.y=std::round(point.y/grid)*grid;}}
    m_pos[i]={point.x*breathe,point.y*breathe};AddDrone(m_pos[i],droneSize,DroneColor(i,pulse),visibility);}
  D3D11_MAPPED_SUBRESOURCE mapped{};if(FAILED(m_context->Map(m_vertexBuffer,0,D3D11_MAP_WRITE_DISCARD,0,&mapped)))return;
  std::memcpy(mapped.pData,m_vertices.data(),m_vertices.size()*sizeof(Vertex));m_context->Unmap(m_vertexBuffer,0);
  const float factor[4]={1,1,1,1};m_context->OMSetBlendState(m_blendState,factor,0xffffffff);m_context->OMSetDepthStencilState(m_depthState,0);m_context->RSSetState(m_rasterState);
  UINT stride=sizeof(Vertex),offset=0;m_context->IASetVertexBuffers(0,1,&m_vertexBuffer,&stride,&offset);m_context->IASetInputLayout(m_inputLayout);
  m_context->IASetPrimitiveTopology(D3D11_PRIMITIVE_TOPOLOGY_TRIANGLELIST);m_context->VSSetShader(m_vertexShader,nullptr,0);m_context->PSSetShader(m_pixelShader,nullptr,0);
  m_context->Draw(static_cast<UINT>(m_vertices.size()),0);
}

ADDON_STATUS CDroneShowDirectX::SetSetting(const std::string& name,const kodi::addon::CSettingValue& value)
{
  std::lock_guard<std::mutex>lock(m_trackMutex);if(name=="drone_count"){m_droneCount=std::clamp(value.GetInt(),300,1800);AdvanceFormation();}
  else if(name=="transition_energy")m_transitionEnergy=value.GetFloat();else if(name=="text_alignment"){m_alignment=std::clamp(value.GetInt(),0,2);AdvanceFormation();}else return ADDON_STATUS_UNKNOWN;return ADDON_STATUS_OK;
}

ADDONCREATOR(CDroneShowDirectX)
