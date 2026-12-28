#pragma once

#include <cstdint>

namespace spacelizer {

struct MidiEvent {
  /** Samples into the block. */
  int offset = 0;
  uint8_t status = 0, data1 = 0, data2 = 0;
};

/** Where the engine's MIDI goes. */
class MidiSink {
public:
  virtual ~MidiSink() = default;
  virtual void send(const MidiEvent& e) = 0;
};

/** Sends an event on a channel, 0..15, or on all of them for -1. */
inline void sendOn(MidiSink& out, int channel, MidiEvent e) {
  for (int c = channel < 0 ? 0 : channel; c <= (channel < 0 ? 15 : channel); c++) {
    e.status = static_cast<uint8_t>((e.status & 0xF0) | c);
    out.send(e);
  }
}

constexpr int kSustainPedal = 64, kAllSoundOff = 120, kAllNotesOff = 123;

}  // namespace spacelizer
