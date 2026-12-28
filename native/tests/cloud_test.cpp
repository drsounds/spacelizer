#include <algorithm>
#include <map>
#include <set>

#include "../src/engine/Cloud.h"
#include "test.h"

using namespace spacelizer;

namespace {

constexpr double kRateOfSamples = 48000;

/** A host that plays notes into a cloud and writes down what comes out. */
struct Host : MidiSink {
  struct Sent {
    double time;
    int kind, channel, data1, data2;
  };
  Cloud cloud;
  Settings settings;
  Transport transport;
  std::vector<Sent> sent;
  std::vector<std::pair<int64_t, MidiEvent>> notes;
  int64_t now = 0;
  int block = 512, longest = 0;

  void send(const MidiEvent& e) override {
    longest = std::max(longest, e.offset);
    sent.push_back({(now + e.offset) / kRateOfSamples, e.status >> 4, e.status & 15, e.data1, e.data2});
  }
  void at(double seconds, int status, int data1, int data2 = 100) {
    notes.push_back({std::llround(seconds * kRateOfSamples), {0, static_cast<uint8_t>(status), static_cast<uint8_t>(data1), static_cast<uint8_t>(data2)}});
  }
  void hold(std::vector<int> chord, double from, double to) {
    for (int note : chord) at(from, 0x90, note), at(to, 0x80, note, 0);
  }
  /** Plays on until `seconds`. */
  void run(double seconds) {
    const int64_t end = std::llround(seconds * kRateOfSamples);
    while (now < end) {
      const int frames = static_cast<int>(std::min<int64_t>(block, end - now));
      for (const auto& [time, e] : notes)
        if (time >= now && time < now + frames) cloud.receive({static_cast<int>(time - now), e.status, e.data1, e.data2});
      cloud.process(frames, kRateOfSamples, settings, transport, *this);
      now += frames;
      if (transport.playing) transport.position += frames * transport.tempo / 60 / kRateOfSamples;
    }
  }
  std::vector<Sent> grains(double from = 0, double to = 1e9) const {
    std::vector<Sent> out;
    for (const Sent& s : sent)
      if (s.kind == 9 && s.time >= from && s.time < to) out.push_back(s);
    return out;
  }
  /** Every note that began has ended, and none began twice. */
  bool tidy() const {
    std::set<int> on;
    double last = 0;
    for (const Sent& s : sent) {
      if (s.time < last) return false;
      last = s.time;
      if (s.kind == 9 && !on.insert(s.data1).second) return false;
      if (s.kind == 8 && !on.erase(s.data1)) return false;
    }
    return on.empty();
  }
};

/** Even, dry grains of one octave, to change one thing at a time. */
Settings plain() {
  Settings s;
  s.density = 10;
  s.timeScatter = s.lengthScatter = s.velocityScatter = s.intervalChance = s.octaveSpread = 0;
  s.length = 50;
  s.attack = s.release = 0;
  s.level = 100;
  s.voices = 64;
  s.seed = 1;
  return s;
}

}  // namespace

TEST("grains come from the held chord, in the octaves that are set, and all of them end", {
  Host host;
  host.settings = plain();
  host.settings.octaveSpread = 100;
  host.settings.octavesDown = 1;
  host.settings.octavesUp = 2;
  host.hold({60, 64, 67}, 0.1, 20);
  host.run(21);
  std::set<int> notes;
  for (const auto& grain : host.grains()) notes.insert(grain.data1);
  CHECK(notes == std::set<int>({48, 52, 55, 60, 64, 67, 72, 76, 79, 84, 88, 91}));
  CHECK(host.tidy());
  CHECK(host.longest < 512);
})

TEST("without scatter grains are as even as an arpeggiator, and with it as many but uneven", {
  Host host;
  host.settings = plain();
  host.hold({60, 64, 67}, 0.1, 10.05);
  host.run(11);
  const auto even = host.grains();
  CHECK(even.size() == 100);
  for (size_t i = 0; i < even.size(); i++) CHECK_NEAR(even[i].time, 0.1 + i * 0.1, 0.0001);

  Host loose;
  loose.settings = plain();
  loose.settings.timeScatter = 100;
  loose.hold({60, 64, 67}, 0.1, 10.05);
  loose.run(11);
  const auto uneven = loose.grains();
  CHECK_NEAR(static_cast<double>(uneven.size()), 100, 1);
  double shortest = 1;
  double longest = 0;
  for (size_t i = 1; i < uneven.size(); i++) {
    shortest = std::min(shortest, uneven[i].time - uneven[i - 1].time);
    longest = std::max(longest, uneven[i].time - uneven[i - 1].time);
  }
  CHECK(shortest < 0.03 && longest > 0.15);
})

TEST("the size of the host's blocks doesn't change what is played", {
  for (const Rate rate : {Rate::Free, Rate::SixteenthTriplet}) {
    std::vector<Host::Sent> first;
    for (const int block : {512, 64, 1, 777}) {
      Host host;
      host.block = block;
      host.settings.seed = 7;
      host.settings.density = 20;
      host.settings.rate = rate;
      host.settings.burst = 2;
      host.transport.playing = true;
      host.hold({57, 60, 64}, 0.5, 3);
      host.hold({53, 57, 60}, 3, 5);
      host.run(12);
      CHECK(host.tidy());
      if (first.empty()) first = host.sent;
      CHECK(first.size() > 40 && host.sent.size() == first.size());
      for (size_t i = 0; i < std::min(first.size(), host.sent.size()); i++) {
        CHECK(host.sent[i].data1 == first[i].data1 && host.sent[i].data2 == first[i].data2);
        CHECK_NEAR(host.sent[i].time, first[i].time, 0.0001);
      }
    }
  }
})

TEST("steps lie on the host's beat, also after it jumps", {
  Host host;
  host.settings = plain();
  host.settings.rate = Rate::Eighth;
  host.transport.playing = true;
  host.transport.position = 8;
  // At 120 beats a minute an eighth is a quarter of a second. The chord comes between two.
  host.hold({60, 64}, 0.1, 100);
  host.run(2);
  for (const auto& grain : host.grains()) CHECK_NEAR(std::remainder(grain.time, 0.25), 0, 0.0001);
  CHECK(host.grains().size() == 7);
  host.transport.position = 3.8;
  host.run(3);
  const auto after = host.grains(2, 3);
  CHECK(!after.empty());
  if (!after.empty()) CHECK_NEAR(after[0].time, 2.1, 0.0001);
})

TEST("a note right on the beat is played at once", {
  Host host;
  host.settings = plain();
  host.settings.rate = Rate::Quarter;
  host.transport.playing = true;
  host.hold({60}, 0.5, 0.9);
  host.run(1);
  CHECK(host.grains().size() == 1);
  CHECK_NEAR(host.grains().at(0).time, 0.5, 0.0001);
})

TEST("one number makes the same cloud each time, another a different one", {
  const auto play = [](int seed) {
    Host host;
    host.settings.seed = seed;
    host.settings.density = 15;
    host.transport.playing = true;
    // Something else before it.
    if (seed == 3) host.hold({50}, 0, 0.2);
    host.settings.release = 0;
    host.hold({60, 64, 67}, 2, 6);
    host.run(7);
    std::vector<int> out;
    for (const auto& grain : host.grains(2)) out.push_back(grain.data1 * 128 + grain.data2);
    return out;
  };
  CHECK(play(3) == play(3));
  CHECK(play(3) != play(4));

  // The second time round, after another passage.
  Host host;
  host.settings.seed = 5;
  host.settings.release = 0;
  host.settings.length = 100;
  host.transport.playing = true;
  host.hold({60, 64, 67}, 1, 5);
  host.hold({60, 64, 67}, 7, 11);
  host.run(6);
  host.transport.position = 0;
  host.run(12);
  const auto first = host.grains(0, 6);
  const auto second = host.grains(6, 12);
  CHECK(first.size() == second.size() && first.size() > 8);
  for (size_t i = 0; i < std::min(first.size(), second.size()); i++) CHECK(first[i].data1 == second[i].data1);
})

TEST("a chord is built on one note, and intervals fit where they are told to", {
  const auto play = [](auto change) {
    Host host;
    host.settings = plain();
    host.settings.density = 50;
    change(host.settings);
    host.hold({60}, 0, 10);
    host.run(11);
    std::set<int> notes;
    for (const auto& grain : host.grains()) notes.insert(grain.data1);
    return notes;
  };
  CHECK(play([](Settings& s) { s.chord = Chord::Minor9; }) == std::set<int>({60, 63, 67, 70, 74}));
  CHECK(play([](Settings& s) {
          s.chord = Chord::Major;
          s.fit = Fit::Scale;
          s.scale = Scale::Minor;
        }) == std::set<int>({60, 63, 67}));
  CHECK(play([](Settings& s) {
          s.interval = 4;
          s.intervalChance = 100;
          s.fit = Fit::Anywhere;
        }) == std::set<int>({64}));
  CHECK(play([](Settings& s) {
          s.chord = Chord::Minor;
          s.interval = 4;
          s.intervalChance = 100;
          s.fit = Fit::Chord;
        }) == std::set<int>({63, 67, 72}));
})

TEST("notes stay within the range", {
  Host host;
  host.settings = plain();
  host.settings.octaveSpread = 100;
  host.settings.octavesDown = host.settings.octavesUp = 4;
  host.settings.lowest = 55;
  host.settings.highest = 70;
  host.hold({60, 64, 67}, 0, 19.95);
  host.run(21);
  CHECK(host.grains().size() == 200);
  for (const auto& grain : host.grains()) CHECK(grain.data1 >= 55 && grain.data1 <= 70);
})

TEST("another note each time, unless it is left to chance", {
  const auto repeats = [](Choice choice) {
    Host host;
    host.settings = plain();
    host.settings.choice = choice;
    host.settings.length = 20;
    host.hold({60, 64, 67}, 0, 30);
    host.run(31);
    const auto grains = host.grains();
    int count = 0;
    for (size_t i = 1; i < grains.size(); i++) count += grains[i].data1 == grains[i - 1].data1;
    return count;
  };
  CHECK(repeats(Choice::Another) < 5);
  CHECK(repeats(Choice::Any) > 60);
})

TEST("the cloud fades in, and goes on softer with the whole last chord", {
  Host host;
  host.settings = plain();
  host.settings.attack = 4000;
  host.settings.release = 4000;
  // Let go of one by one, as fingers do.
  host.at(0, 0x90, 60);
  host.at(0, 0x90, 64);
  host.at(0, 0x90, 67);
  host.at(8, 0x80, 60, 0);
  host.at(8.01, 0x80, 64, 0);
  host.at(8.03, 0x80, 67, 0);
  host.run(16);
  const auto loudness = [&](double from, double to) {
    double sum = 0;
    const auto grains = host.grains(from, to);
    for (const auto& grain : grains) sum += grain.data2;
    return grains.empty() ? 0 : sum / static_cast<double>(grains.size());
  };
  CHECK(loudness(0, 1) > 15 && loudness(0, 1) < 40);
  CHECK_NEAR(loudness(5, 8), 100, 0.01);
  CHECK(loudness(9, 10) < 75 && loudness(11, 12) < 30 && loudness(11, 12) > 0);
  CHECK(host.grains(12.1).empty());
  std::set<int> tail;
  for (const auto& grain : host.grains(8.1)) tail.insert(grain.data1);
  CHECK(tail == std::set<int>({60, 64, 67}));
  CHECK(host.tidy());
})

TEST("the next chord takes over without a gap or a new fade", {
  Host host;
  host.settings = plain();
  host.settings.attack = host.settings.release = 2000;
  host.hold({60, 64, 67}, 0, 4);
  host.hold({62, 65, 69}, 4, 8);
  host.run(8);
  for (const auto& grain : host.grains(4, 8)) {
    CHECK(grain.data2 == 100);
    CHECK(grain.data1 == 62 || grain.data1 == 65 || grain.data1 == 69);
  }
  CHECK(host.grains(3.9, 4.3).size() == 4);
})

TEST("no more grains sound together than allowed", {
  Host host;
  host.settings.density = 60;
  host.settings.length = 5000;
  host.settings.voices = 6;
  host.hold({48, 52, 55, 59, 62}, 0, 10);
  host.run(25);
  int now = 0;
  int most = 0;
  for (const auto& s : host.sent) {
    now += s.kind == 9 ? 1 : s.kind == 8 ? -1 : 0;
    most = std::max(most, now);
  }
  CHECK(most == 6 && host.tidy());
})

TEST("latch and pedal hold the chord", {
  Host host;
  host.settings = plain();
  host.settings.latch = true;
  host.transport.playing = true;
  host.hold({60, 64}, 0, 1);
  host.hold({65, 69}, 3, 4);
  host.run(6);
  CHECK(host.grains(1.1, 3).size() > 15);
  for (const auto& grain : host.grains(3.01, 6)) CHECK(grain.data1 == 65 || grain.data1 == 69);
  CHECK(host.grains(5, 6).size() == 10);
  host.transport.playing = false;
  host.run(8);
  CHECK(host.grains(6.02).empty() && host.tidy());

  Host pedal;
  pedal.settings = plain();
  pedal.at(0, 0xB0, 64, 127);
  pedal.hold({60}, 0.5, 1);
  pedal.at(3, 0xB0, 64, 0);
  pedal.run(5);
  CHECK(pedal.grains(1, 3).size() > 18 && pedal.grains(3.01).empty());
  // The synthesizer would hold every grain with it.
  for (const auto& s : pedal.sent) CHECK(s.kind != 0xB);
})

TEST("channels are kept apart, and a change of channel leaves nothing hanging", {
  Host host;
  host.settings = plain();
  host.settings.inputChannel = 2;
  host.settings.outputChannel = 9;
  host.at(0, 0x90, 40);
  host.at(0, 0x92, 60);
  host.at(1, 0xE2, 0, 80);
  host.at(1, 0xB5, 1, 80);
  host.run(2);
  int others = 0;
  for (const auto& s : host.sent) {
    CHECK(s.channel == 9 && (s.kind > 9 || s.data1 == 60));
    others += s.kind > 9;
  }
  CHECK(others == 1);
  // While one sounds.
  host.run(2.02);
  host.settings.outputChannel = 3;
  host.run(2.03);
  CHECK(host.sent.back().kind == 8 && host.sent.back().channel == 9);
})

TEST("all channels get the same grains, and are all let go of", {
  Host host;
  host.settings = plain();
  host.settings.outputChannel = -1;
  host.settings.length = 500;
  host.hold({60, 64, 67}, 0, 100);
  host.at(1, 0xE0, 0, 80);
  host.run(2);
  // Then only one of them, while grains sound.
  host.settings.outputChannel = 4;
  host.run(2.01);
  std::vector<std::vector<int>> played(16);
  std::vector<std::set<int>> on(16);
  std::vector<int> bends(16);
  for (const auto& s : host.sent) {
    if (s.kind == 0xE) bends[s.channel]++;
    if (s.kind == 9 && s.time < 2) played[s.channel].push_back(s.data1 * 128 + s.data2);
    if (s.kind == 9) CHECK(on[s.channel].insert(s.data1).second);
    if (s.kind == 8) CHECK(on[s.channel].erase(s.data1) == 1);
  }
  for (int channel = 0; channel < 16; channel++) {
    CHECK(played[channel].size() == 20 && played[channel] == played[0] && bends[channel] == 1);
    CHECK(channel == 4 || on[channel].empty());
  }
})

TEST("all notes off ends everything at once", {
  Host host;
  host.settings.density = 20;
  host.hold({60, 64, 67}, 0, 100);
  host.at(3, 0xB0, 123, 0);
  host.run(6);
  CHECK(host.grains(2, 3).size() > 10 && host.grains(3).empty() && host.tidy());
  CHECK(host.sent.back().kind == 0xB && host.sent.back().data1 == 123);
})

TEST("grains come as fast as those of sound", {
  const auto play = [](auto change) {
    Host host;
    host.settings = plain();
    host.settings.length = 1;
    host.transport.playing = true;
    change(host.settings);
    host.hold({60, 64, 67}, 0, 3.999);
    host.run(5);
    CHECK(host.tidy());
    return host.grains();
  };
  // At 120 beats a minute, for four seconds.
  CHECK(play([](Settings& s) { s.rate = Rate::Over128; }).size() == 256);
  CHECK(play([](Settings& s) { s.rate = Rate::Over256; }).size() == 512);
  const auto fastest = play([](Settings& s) { s.rate = Rate::Over512; });
  CHECK(fastest.size() == 1024);
  for (size_t i = 0; i < fastest.size(); i++) CHECK_NEAR(fastest[i].time, i / 256.0, 0.0001);
  CHECK_NEAR(static_cast<double>(play([](Settings& s) { s.density = 500; }).size()), 2000, 2);
  // Bursts that are spread out wait in line. Only those due after the end are lost, about 3500 of 16000.
  const auto bursts = play([](Settings& s) {
    s.density = 500;
    s.burst = 8;
    s.burstSpread = 2000;
  });
  CHECK(bursts.size() > 12000);
})

TEST("a flood of notes is no trouble", {
  Host host;
  host.settings.density = 100;
  host.settings.burst = 8;
  host.settings.burstSpread = 2000;
  host.settings.chord = Chord::Major9;
  host.settings.voices = 64;
  host.settings.lowest = 0;
  host.settings.highest = 127;
  std::vector<int> all;
  for (int note = 0; note < 128; note++) all.push_back(note);
  host.hold(all, 0, 3);
  host.run(25);
  CHECK(host.grains().size() > 1000 && host.tidy());
})

TEST("notes have names", {
  CHECK(noteName(60) == "C4" && noteName(0) == "C-1" && noteName(127) == "G9" && noteName(70) == "A#4");
})

int main() { return runTests(); }
