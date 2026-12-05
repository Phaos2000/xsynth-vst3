// GPL-2.0-or-later. Original Xsynth (C) 1999 S. J. Brookes.
#include "Core.h"
#ifdef _WIN32
#include "Editor.h"
#endif
#include "Version.h"
#include "pluginterfaces/base/ibstream.h"
#include "pluginterfaces/base/ustring.h"
#include "pluginterfaces/gui/iplugviewcontentscalesupport.h"
#include "pluginterfaces/vst/ivstevents.h"
#include "pluginterfaces/vst/ivstmidicontrollers.h"
#include "pluginterfaces/vst/ivstparameterchanges.h"
#include "pluginterfaces/vst/ivstprocesscontext.h"
#include "public.sdk/source/common/pluginview.h"
#include "public.sdk/source/main/pluginfactory.h"
#include "public.sdk/source/vst/vstaudioeffect.h"
#include "public.sdk/source/vst/vsteditcontroller.h"
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <string>
using namespace Steinberg;
using namespace Steinberg::Vst;
namespace {
constexpr ParamID AllNotesOff = 32, AllSoundsOff = 33;
constexpr int HostParameterCount = 34;
const FUID ProcessorID(0x741A5B21, 0x3D184DA2, 0xB528D09F, 0xA0801021);
const FUID ControllerID(0x741A5B21, 0x3D184DA2, 0xB528D09F, 0xA0801022);
bool load(IBStream *s, xs::State &state) {
  std::array<uint8_t, xs::StateBytes> b{};
  int32 n = 0;
  return s && s->read(b.data(), int32(b.size()), &n) == kResultOk && n == b.size() &&
         xs::decode(b.data(), b.size(), state);
}
class Processor : public AudioEffect {
  xs::Engine engine;
  bool wasPlaying = false;

public:
  Processor() { setControllerClass(ControllerID); }
  static FUnknown *create(void *) { return static_cast<IAudioProcessor *>(new Processor); }
  tresult PLUGIN_API initialize(FUnknown *c) override {
    auto r = AudioEffect::initialize(c);
    if (r != kResultOk)
      return r;
    addAudioOutput(STR16("Stereo Out"), SpeakerArr::kStereo);
    addEventInput(STR16("MIDI In"), 1);
    return kResultOk;
  }
  tresult PLUGIN_API setBusArrangements(SpeakerArrangement *in, int32 ni, SpeakerArrangement *out,
                                        int32 no) override {
    if (ni != 0 || no != 1 || (out[0] != SpeakerArr::kStereo && out[0] != SpeakerArr::kMono))
      return kResultFalse;
    return AudioEffect::setBusArrangements(in, ni, out, no);
  }
  tresult PLUGIN_API canProcessSampleSize(int32 size) override {
    return size == kSample32 || size == kSample64 ? kResultTrue : kResultFalse;
  }
  tresult PLUGIN_API setupProcessing(ProcessSetup &s) override {
    if (!std::isfinite(s.sampleRate) || s.sampleRate < 1)
      return kResultFalse;
    engine.reset(s.sampleRate);
    return AudioEffect::setupProcessing(s);
  }
  tresult PLUGIN_API setActive(TBool on) override {
    wasPlaying = false;
    engine.reset(processSetup.sampleRate > 0 ? processSetup.sampleRate : 44100);
    return AudioEffect::setActive(on);
  }
  tresult PLUGIN_API setProcessing(TBool on) override {
    if (!on) {
      engine.reset(processSetup.sampleRate > 0 ? processSetup.sampleRate : 44100);
      wasPlaying = false;
    }
    return kResultOk;
  }
  tresult PLUGIN_API setState(IBStream *s) override {
    xs::State v;
    if (!load(s, v))
      return kResultFalse;
    for (int i = 0; i < xs::Count; ++i)
      engine.set(i, v[i]);
    return kResultOk;
  }
  tresult PLUGIN_API getState(IBStream *s) override {
    if (!s)
      return kInvalidArgument;
    auto b = xs::encode(engine.state);
    int32 n = 0;
    return s->write(b.data(), int32(b.size()), &n) == kResultOk && n == b.size() ? kResultOk
                                                                                 : kResultFalse;
  }
  tresult PLUGIN_API process(ProcessData &data) override {
    if (data.processContext) {
      const bool playing = (data.processContext->state & ProcessContext::kPlaying) != 0;
      if (wasPlaying && !playing) engine.allOff();
      wasPlaying = playing;
    }
    // Fixed arrays: one cursor per known parameter; no audio-thread allocation.
    std::array<IParamValueQueue *, HostParameterCount> queues{};
    std::array<int32, HostParameterCount> cursor{};
    if (data.inputParameterChanges)
      for (int32 q = 0; q < data.inputParameterChanges->getParameterCount(); ++q) {
        auto *p = data.inputParameterChanges->getParameterData(q);
        if (p && p->getParameterId() < HostParameterCount)
          queues[p->getParameterId()] = p;
      }
    int32 eventCursor = 0, eventCount = data.inputEvents ? data.inputEvents->getEventCount() : 0;
    auto apply = [&](int32 sample) {
      for (int i = 0; i < HostParameterCount; ++i)
        if (queues[i]) {
          int32 offset;
          ParamValue value;
          while (cursor[i] < queues[i]->getPointCount() &&
                 queues[i]->getPoint(cursor[i], offset, value) == kResultOk && offset <= sample) {
            if (i == AllNotesOff) engine.allOff();
            else if (i == AllSoundsOff) engine.reset(processSetup.sampleRate);
            else engine.set(i, value);
            ++cursor[i];
          }
        }
      Event e{};
      while (eventCursor < eventCount && data.inputEvents->getEvent(eventCursor, e) == kResultOk &&
             e.sampleOffset <= sample) {
        if (e.type == Event::kNoteOnEvent)
          engine.note(e.noteOn.pitch, e.noteOn.velocity > 0);
        if (e.type == Event::kNoteOffEvent)
          engine.note(e.noteOff.pitch, false);
        ++eventCursor;
      }
    };
    if (data.numSamples == 0) {
      apply(0);
      return kResultOk;
    }
    bool silent = true;
    for (int32 i = 0; i < data.numSamples; ++i) {
      apply(i);
      auto y = engine.next();
      silent &= y == 0;
      if (data.numOutputs > 0 && data.outputs)
        for (int32 c = 0; c < data.outputs[0].numChannels; ++c) {
          if (data.symbolicSampleSize == kSample32) {
            if (data.outputs[0].channelBuffers32[c])
              data.outputs[0].channelBuffers32[c][i] = y;
          } else if (data.outputs[0].channelBuffers64[c])
            data.outputs[0].channelBuffers64[c][i] = y;
        }
    }
    if (data.numOutputs > 0 && data.outputs)
      data.outputs[0].silenceFlags = silent ? ((uint64(1) << data.outputs[0].numChannels) - 1) : 0;
    return kResultOk;
  }
};
class Controller;
#ifdef _WIN32
class View : public CPluginView, public IPlugViewContentScaleSupport {
  Controller *controller;
  xs::Editor editor;
  double dpi = 1;
  bool hostScale = false, requestingSize = false;
  static double windowDpi(HWND parent) {
    using Fn = UINT(WINAPI *)(HWND);
    auto get = reinterpret_cast<Fn>(GetProcAddress(GetModuleHandleW(L"user32.dll"), "GetDpiForWindow"));
    auto value = get ? get(parent) : 96;
    return std::clamp(double(value ? value : 96) / 96., .5, 4.);
  }

public:
  View(Controller *c);
  ~View() override;
  tresult requestSize();
  tresult PLUGIN_API isPlatformTypeSupported(FIDString type) override {
    return type && std::strcmp(type, kPlatformTypeHWND) == 0 ? kResultTrue : kResultFalse;
  }
  tresult PLUGIN_API attached(void *parent, FIDString type) override {
    if (isPlatformTypeSupported(type) != kResultTrue || !parent || systemWindow)
      return kResultFalse;
    if (!hostScale) { dpi = windowDpi(HWND(parent)); requestSize(); }
    auto r = CPluginView::attached(parent, type);
    if (r != kResultOk)
      return r;
    if (!editor.open(HWND(parent), rect.getWidth(), rect.getHeight())) {
      CPluginView::removed();
      return kResultFalse;
    }
    return r;
  }
  tresult PLUGIN_API removed() override {
    editor.close();
    return CPluginView::removed();
  }
  tresult PLUGIN_API onSize(ViewRect *r) override;
  tresult PLUGIN_API canResize() override { return kResultTrue; }
  tresult PLUGIN_API checkSizeConstraint(ViewRect *r) override {
    if (!r) return kInvalidArgument;
    double width = r->getWidth();
    if (std::abs(r->getHeight() - rect.getHeight()) * 500. / 573. >
        std::abs(r->getWidth() - rect.getWidth())) width = r->getHeight() * 500. / 573.;
    const int w = int(std::round(std::clamp(width, 400. * dpi, std::min(1250. * dpi, 3000.))));
    r->right = r->left + w;
    r->bottom = r->top + int(std::round(w * 573. / 500.));
    return kResultTrue;
  }
  tresult PLUGIN_API setContentScaleFactor(ScaleFactor factor) override {
    if (!std::isfinite(factor) || factor < .5 || factor > 4)
      return kInvalidArgument;
    const auto previous = dpi;
    dpi = factor;
    auto result = requestSize();
    if (result != kResultOk) dpi = previous;
    else hostScale = true;
    return result;
  }
  OBJ_METHODS(View, CPluginView)
  DEFINE_INTERFACES DEF_INTERFACE(IPlugViewContentScaleSupport) END_DEFINE_INTERFACES(CPluginView)
      REFCOUNT_METHODS(CPluginView)
};
#endif
class Controller : public EditControllerEx1, public IMidiMapping {
public:
  double editorWidth = 500; // Logical pixels; monitor DPI is never serialized.
#ifdef _WIN32
  std::vector<View *> views;
#endif
  tresult PLUGIN_API getState(IBStream *stream) override {
    if (!stream) return kInvalidArgument;
    std::array<uint8_t, 16> bytes{'X','S','U','I',1,0,0,0};
    uint64_t value; std::memcpy(&value, &editorWidth, 8);
    for (int i = 0; i < 8; ++i) bytes[8+i] = uint8_t(value >> (i*8));
    int32 written = 0;
    return stream->write(bytes.data(), int32(bytes.size()), &written) == kResultOk && written == bytes.size() ? kResultOk : kResultFalse;
  }
  tresult PLUGIN_API setState(IBStream *stream) override {
    if (!stream) return kInvalidArgument;
    std::array<uint8_t, 16> bytes{}; int32 count = 0;
    auto result = stream->read(bytes.data(), int32(bytes.size()), &count);
    if (count == 0) return kResultOk; // Earlier versions had no controller state.
    if (result != kResultOk || count != bytes.size() || std::memcmp(bytes.data(), "XSUI\1\0\0\0", 8)) return kResultFalse;
    uint64_t value = 0; for (int i = 0; i < 8; ++i) value |= uint64_t(bytes[8+i]) << (i*8);
    double width; std::memcpy(&width, &value, 8);
    if (!std::isfinite(width) || width < 400 || width > 1250) return kResultFalse;
    editorWidth = width;
#ifdef _WIN32
    for (auto view : views) view->requestSize();
#endif
    return kResultOk;
  }
  tresult PLUGIN_API setParamNormalized(ParamID id, ParamValue value) override {
    if (id >= HostParameterCount || !xs::valid(value)) return kInvalidArgument;
    return EditControllerEx1::setParamNormalized(id, xs::stepped(id, value));
  }
  static FUnknown *create(void *) { return static_cast<IEditController *>(new Controller); }
  tresult PLUGIN_API initialize(FUnknown *c) override {
    auto r = EditControllerEx1::initialize(c);
    if (r != kResultOk)
      return r;
    auto d = xs::defaults();
    const char *sections[24] = {"VCO1",      "VCO1",      "VCO2",      "VCO2",       "LFO",
                                "LFO",       "LFO",       "MIXER",     "PORTAMENTO", "EG1 (VCA)",
                                "EG1 (VCA)", "EG1 (VCA)", "EG1 (VCA)", "EG1 (VCA)",  "EG1 (VCA)",
                                "EG2",       "EG2",       "EG2",       "EG2",        "EG2",
                                "EG2",       "VCF",       "VCF",       "VOLUME"};
    for (int i = 0; i < xs::Count; ++i) {
      std::string name;
      int steps = 0;
      if (i < 24)
        name = std::string(sections[i]) + " " + xs::specs[i].name;
      else if (i < 27) {
        name = i == 24 ? "VCO1 waveform" : i == 25 ? "VCO2 waveform" : "LFO waveform";
        steps = 5;
      } else {
        name = i == 27   ? "oscillator sync"
               : i == 28 ? "12-24 db/oct"
               : i == 29 ? "POWER"
               : i == 30 ? "pitch bend"
                         : "modulation";
        steps = i < 30 ? 1 : 0;
      }
      String128 title{};
      UString(title, 128).fromAscii(name.c_str());
      parameters.addParameter(title, nullptr, steps, d[i], ParameterInfo::kCanAutomate, i);
    }
    parameters.addParameter(STR16("MIDI All Notes Off"), nullptr, 0, 0, ParameterInfo::kIsHidden, AllNotesOff);
    parameters.addParameter(STR16("MIDI All Sounds Off"), nullptr, 0, 0, ParameterInfo::kIsHidden, AllSoundsOff);
    return kResultOk;
  }
  IPlugView *PLUGIN_API createView(FIDString name) override {
#ifdef _WIN32
    return name && std::strcmp(name, ViewType::kEditor) == 0 ? new View(this) : nullptr;
#else
    (void)name;
    return nullptr; // Initial native DSP validation; no custom view yet.
#endif
  }
  tresult PLUGIN_API setComponentState(IBStream *s) override {
    xs::State v;
    if (!load(s, v))
      return kResultFalse;
    for (int i = 0; i < xs::Count; ++i)
      setParamNormalized(i, v[i]);
    return kResultOk;
  }
  tresult PLUGIN_API getMidiControllerAssignment(int32 bus, int16 channel, CtrlNumber cc,
                                                 ParamID &id) override {
    if (bus != 0 || channel < 0 || channel > 15)
      return kResultFalse;
    if (cc == kPitchBend) {
      id = 30;
      return kResultTrue;
    }
    if (cc == kCtrlModWheel) {
      id = 31;
      return kResultTrue;
    }
    if (cc == kCtrlAllNotesOff || cc == kCtrlAllSoundsOff) {
      id = cc == kCtrlAllNotesOff ? AllNotesOff : AllSoundsOff;
      return kResultTrue;
    }
    return kResultFalse;
  }
  tresult PLUGIN_API getParamStringByValue(ParamID id, ParamValue value, String128 text) override {
    if (id >= HostParameterCount || !xs::valid(value)) return kInvalidArgument;
    value = xs::stepped(id, value);
    char b[64]{};
    if (id < 24)
      std::snprintf(b, sizeof b, "%.5g", xs::physical(id, value));
    else if (id < 27) {
      const char *w[] = {"sine", "triangle", "up sawtooth", "down sawtooth", "square", "pulse"};
      std::snprintf(b, sizeof b, "%s", w[std::clamp(int(std::round(value * 5)), 0, 5)]);
    } else if (id == 28)
      std::snprintf(b, sizeof b, "%s", value >= .5 ? "24 dB/oct" : "12 dB/oct");
    else if (id == 27 || id == 29)
      std::snprintf(b, sizeof b, "%s", value >= .5 ? "On" : "Off");
    else
      std::snprintf(b, sizeof b, "%.4g", value);
    UString(text, 128).fromAscii(b);
    return kResultOk;
  }
  tresult PLUGIN_API getParamValueByString(ParamID id, TChar *text, ParamValue &value) override {
    if (!text || id >= HostParameterCount)
      return kInvalidArgument;
    char b[128]{};
    UString(text, 128).toAscii(b, 128);
    if (id >= 27 && id <= 29) {
      if (std::strcmp(b, id == 28 ? "24 dB/oct" : "On") == 0) { value = 1; return kResultOk; }
      if (std::strcmp(b, id == 28 ? "12 dB/oct" : "Off") == 0) { value = 0; return kResultOk; }
    }
    if (id >= 24 && id < 27) {
      const char *w[] = {"sine", "triangle", "up sawtooth", "down sawtooth", "square", "pulse"};
      for (int i = 0; i < 6; ++i)
        if (std::strcmp(b, w[i]) == 0) {
          value = i / 5.;
          return kResultOk;
        }
      return kResultFalse;
    }
    char *end{};
    double v = std::strtod(b, &end);
    if (end == b || *end || !std::isfinite(v))
      return kResultFalse;
    value = xs::stepped(id, id < 24 ? xs::normalized(id, v) : std::clamp(v, 0., 1.));
    return xs::valid(value) ? kResultOk : kResultFalse;
  }
  ParamValue PLUGIN_API normalizedParamToPlain(ParamID id, ParamValue v) override {
    if (id >= 24 && id < 27) return std::round(std::clamp(v, 0., 1.) * 5.);
    if (id >= 27 && id < 30) return xs::stepped(id, v);
    return id < 24 ? xs::physical(id, v) : EditControllerEx1::normalizedParamToPlain(id, v);
  }
  ParamValue PLUGIN_API plainParamToNormalized(ParamID id, ParamValue v) override {
    if (id >= 24 && id < 27) return std::round(std::clamp(v, 0., 5.)) / 5.;
    if (id >= 27 && id < 30) return xs::stepped(id, v);
    return id < 24 ? xs::normalized(id, v) : EditControllerEx1::plainParamToNormalized(id, v);
  }
  OBJ_METHODS(Controller, EditControllerEx1)
  DEFINE_INTERFACES DEF_INTERFACE(IMidiMapping) END_DEFINE_INTERFACES(EditControllerEx1)
      REFCOUNT_METHODS(EditControllerEx1)
};
#ifdef _WIN32
View::View(Controller *c) : controller(c) {
  controller->addRef();
  controller->views.push_back(this);
  rect = ViewRect(0, 0, int32(std::round(c->editorWidth)), int32(std::round(c->editorWidth * 573. / 500.)));
  editor.dpiChanged = [this] {
    if (!hostScale && systemWindow) { dpi = windowDpi(HWND(systemWindow)); requestSize(); }
  };
  editor.read = [this] {
    xs::State s;
    for (int i = 0; i < xs::Count; ++i)
      s[i] = controller->getParamNormalized(i);
    return s;
  };
  editor.begin = [this](int id) { controller->beginEdit(id); };
  editor.end = [this](int id) { controller->endEdit(id); };
  editor.change = [this](int id, double v) {
    controller->setParamNormalized(id, v);
    controller->performEdit(id, v);
  };
}
View::~View() {
  editor.close();
  auto &views = controller->views;
  views.erase(std::remove(views.begin(), views.end(), this), views.end());
  controller->release();
}
tresult View::requestSize() {
  const auto width = int32(std::round(std::min(controller->editorWidth * dpi, 3000.)));
  ViewRect desired(0, 0, width, int32(std::round(width * 573. / 500.)));
  if (desired.getWidth() == rect.getWidth() && desired.getHeight() == rect.getHeight()) return kResultOk;
  requestingSize = true;
  auto result = plugFrame ? plugFrame->resizeView(this, &desired) : onSize(&desired);
  requestingSize = false;
  return result;
}
tresult View::onSize(ViewRect *r) {
  if (!r || r->getWidth() < 1 || r->getWidth() > 3000 || r->getHeight() < 1 ||
      std::abs(r->getHeight() - r->getWidth() * 573. / 500.) > 1.) return kInvalidArgument;
  if (!requestingSize) controller->editorWidth = std::clamp(r->getWidth() / dpi, 400., 1250.);
  editor.resize(r->getWidth(), r->getHeight());
  return CPluginView::onSize(r);
}
#endif
} // namespace
BEGIN_FACTORY_DEF("Phaos", "", "")
DEF_CLASS2(INLINE_UID_FROM_FUID(ProcessorID), PClassInfo::kManyInstances, kVstAudioEffectClass,
           "Xsynth", 0, "Instrument|Synth", XSYNTH_VERSION, kVstVersionString, Processor::create)
DEF_CLASS2(INLINE_UID_FROM_FUID(ControllerID), PClassInfo::kManyInstances,
           kVstComponentControllerClass, "Xsynth Controller", 0, "", XSYNTH_VERSION, kVstVersionString,
           Controller::create)
END_FACTORY
