#pragma once

#include <bitset>

#include "IPlug_include_in_plug_hdr.h"

#include "../engine/Cloud.h"
#include "../midi/SystemPort.h"
#include "Params.h"

/** The plugin: notes from the host become a cloud of grains for whatever the host has after it. */
class Spacelizer final : public iplug::Plugin {
public:
  explicit Spacelizer(const iplug::InstanceInfo& info);

  /** The system's MIDI port that is played instead of the plugin's own output. No name for none. */
  std::string systemPort() const { return mPort.name(); }
  bool systemPortReady() const { return mPort.ready(); }
  void chooseSystemPort(const std::string& name);

  /** From the interface: as if the host had sent the note. */
  void playNote(int note, bool on);

  const spacelizer::Display& display() const { return mCloud.display(); }

  bool SerializeState(iplug::IByteChunk& chunk) const override;
  int UnserializeState(const iplug::IByteChunk& chunk, int startPos) override;

  void OnIdle() override;

#if IPLUG_DSP
  void ProcessBlock(iplug::sample** inputs, iplug::sample** outputs, int nFrames) override;
  void ProcessMidiMsg(const iplug::IMidiMsg& msg) override;
  void OnReset() override { mCloud.askToStop(); }
  void OnActivate(bool) override { mCloud.askToStop(); }
#endif

private:
  class Output final : public spacelizer::MidiSink {
  public:
    explicit Output(Spacelizer& plugin) : mPlugin(plugin) {}
    void send(const spacelizer::MidiEvent& e) override;

  private:
    Spacelizer& mPlugin;
  };

  spacelizer::SystemPort mPort;
  /** When the block that is played now begins. */
  spacelizer::SystemPort::Clock::time_point mBlockTime;
  /** Whether this block goes to the system's port, and if that takes anything. */
  bool mToPort = false;
  Output mOutput{*this};
  spacelizer::Cloud mCloud;
  /** Notes that went straight through while the plugin was bypassed, by channel and note. */
  std::bitset<16 * 128> mPassed;
  bool mWasBypassed = false;
};
