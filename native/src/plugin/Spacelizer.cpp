#include "Spacelizer.h"

#include "IPlug_include_in_plug_src.h"

#include "../ui/Editor.h"
#ifdef APP_API
#include <filesystem>
#include <fstream>

#include "IPlugPaths.h"
#endif

using namespace iplug;
using namespace spacelizer;

namespace {

constexpr int kNumPresets = 1;
/** What the saved state begins with, to be raised if its layout ever changes. */
constexpr int kStateVersion = 1;

#ifdef APP_API
/** The app has no project to keep the port in. */
std::filesystem::path portFile() {
#ifdef OS_LINUX
  const char* home = std::getenv("HOME");
  return std::filesystem::path(home ? home : ".") / ".config" / PLUG_NAME / "port.txt";
#else
  WDL_String folder;
  INIPath(folder, PLUG_NAME);
  return std::filesystem::u8path(folder.Get()) / "port.txt";
#endif
}
#endif

}  // namespace

Spacelizer::Spacelizer(const InstanceInfo& info) : iplug::Plugin(info, MakeConfig(kNumParams, kNumPresets)) {
  defineParams(*this);
  MakeDefaultPreset();
#ifdef APP_API
  std::ifstream port(portFile());
  std::string name;
  if (std::getline(port, name)) mPort.choose(name);
#endif

#ifdef VST3_API
  // Hosts may leave out what isn't asked for.
  processContextRequirements.needTempo();
  processContextRequirements.needProjectTimeMusic();
  processContextRequirements.needTransportState();
#endif

#if IPLUG_EDITOR
  mMakeGraphicsFunc = [this] {
    return igraphics::MakeGraphics(*this, PLUG_WIDTH, PLUG_HEIGHT, PLUG_FPS, GetScaleForScreen(PLUG_WIDTH, PLUG_HEIGHT));
  };
  mLayoutFunc = [this](igraphics::IGraphics* graphics) { layOutEditor(*graphics, *this); };
#endif
}

void Spacelizer::chooseSystemPort(const std::string& name) {
  if (name == systemPort()) return;
  mPort.choose(name);
  DirtyParametersFromUI();
#ifdef APP_API
  std::ofstream(portFile()) << name << '\n';
#endif
}

void Spacelizer::playNote(int note, bool on) {
  const int channel = std::max(0, GetParam(kInputChannel)->Int() - 1);
  IMidiMsg msg;
  if (on) msg.MakeNoteOnMsg(note, 100, 0, channel);
  else msg.MakeNoteOffMsg(note, 0, channel);
  SendMidiMsgFromUI(msg);
}

void Spacelizer::OnIdle() {
#if IPLUG_DSP
  // Bypassed, blocks are no longer processed, but messages are: they let go of the notes.
  const bool bypassed = GetBypassed();
  if (bypassed && !mWasBypassed) {
    IMidiMsg off;
    off.MakeControlChangeMsg(static_cast<IMidiMsg::EControlChangeMsg>(kAllNotesOff), 0);
    DeferMidiMsg(off);
  }
  mWasBypassed = bypassed;
#endif
}

#if IPLUG_DSP
void Spacelizer::Output::send(const MidiEvent& e) {
  if (mPlugin.mToPort) {
    const std::chrono::duration<double> after(e.offset / mPlugin.GetSampleRate());
    const auto due = mPlugin.mBlockTime + std::chrono::duration_cast<SystemPort::Clock::duration>(after);
    if (mPlugin.mPort.ready()) mPlugin.mPort.send(due, e.status, e.data1, e.data2);
    return;
  }
  mPlugin.SendMidiMsg(IMidiMsg(e.offset, e.status, e.data1, e.data2));
}

void Spacelizer::ProcessBlock(sample**, sample** outputs, int nFrames) {
  for (int c = 0; c < NOutChansConnected(); c++) std::fill_n(outputs[c], nFrames, sample(0));

  Transport transport;
  transport.tempo = GetTempo();
#ifndef APP_API
  transport.playing = GetTransportIsRunning();
  transport.position = GetPPQPos();
#endif
  mBlockTime = SystemPort::Clock::now();
  // What sounds has to end where it began.
  if (mPort.chosen() != mToPort) {
    mCloud.stop(mOutput);
    mToPort = !mToPort;
  }
  mCloud.process(nFrames, GetSampleRate(), readSettings(*this), transport, mOutput);
}

void Spacelizer::ProcessMidiMsg(const IMidiMsg& msg) {
  const int status = msg.StatusMsg(), note = msg.Channel() * 128 + (msg.mData1 & 127);
  const bool on = status == IMidiMsg::kNoteOn && msg.mData2 > 0;
  const bool off = status == IMidiMsg::kNoteOff || (status == IMidiMsg::kNoteOn && !on);
  const auto passOn = [&] {
    const int channel = GetParam(kOutputChannel)->Int() - 1;
    mOutput.send({msg.mOffset, static_cast<uint8_t>((msg.mStatus & 0xF0) | channel), msg.mData1, msg.mData2});
  };

  // Bypassed, the synthesizer plays what the host does.
  if (GetBypassed()) {
    mBlockTime = SystemPort::Clock::now();
    if (status == IMidiMsg::kControlChange && (msg.mData1 == kAllNotesOff || msg.mData1 == kAllSoundOff)) mCloud.stop(mOutput, msg.mOffset);
    if (on) mPassed.set(note);
    if (off) mPassed.reset(note);
    return passOn();
  }
  if (off && mPassed.test(note)) {
    mPassed.reset(note);
    return passOn();
  }
  mCloud.receive({msg.mOffset, msg.mStatus, msg.mData1, msg.mData2});
}
#endif

bool Spacelizer::SerializeState(IByteChunk& chunk) const {
  chunk.Put(&kStateVersion);
  chunk.PutStr(systemPort().c_str());
  const int count = kNumParams;
  chunk.Put(&count);
  return SerializeParams(chunk);
}

int Spacelizer::UnserializeState(const IByteChunk& chunk, int startPos) {
  int version = 0, count = 0;
  int at = chunk.Get(&version, startPos);
  if (at < 0 || version < 1 || version > kStateVersion) return -1;
  WDL_String port;
  at = chunk.GetStr(port, at);
  if (at >= 0) at = chunk.Get(&count, at);
  if (at < 0 || count < 0) return -1;

  mPort.choose(port.Get());
  for (int i = 0; i < count && at >= 0; i++) {
    double value = 0;
    at = chunk.Get(&value, at);
    if (at >= 0 && i < kNumParams) GetParam(i)->Set(value);
  }
  // What the project doesn't know yet plays as it does from the start.
  for (int i = count; i < kNumParams; i++) GetParam(i)->SetToDefault();
  OnParamReset(kPresetRecall);
  return at;
}
