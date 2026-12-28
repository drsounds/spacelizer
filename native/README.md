# Spacelizer, native version

Turns held notes into a cloud of short ones, as a MIDI plugin for Windows DAWs. Native C++, made with
[iPlug2](https://github.com/iPlug2/iPlug2): VST 3, CLAP, and an app.

![Spacelizer](docs/screenshot.png)

## Download

Each build of `main` is on the [Releases page](https://github.com/drsounds/spacelizer/releases):

- `Spacelizer-…-setup.exe`: an installer for the VST 3 plugin, the CLAP plugin and the app.
- `Spacelizer-….zip`: the same files to copy yourself. `README.txt` in it says where they go.

A tag such as `native-v0.1.0`, the version in `config.h`, makes a release without a build number. The
files of a pull request are at the bottom of its run under Actions. They aren't signed, so Windows warns
about an unknown publisher the first time. The interface needs a graphics driver with OpenGL 2,
which every ordinary Windows PC has.

## Playing

1. Put Spacelizer on an instrument track, and write long chords in its piano roll. It is listed as an
   instrument because many hosts only give MIDI to those, and only take it from those.
2. On another track with a synthesizer, choose Spacelizer's track as the MIDI input and turn on
   monitoring. In Ableton Live that is **MIDI From** → the track → **Spacelizer**, with **Monitor** on **In**.
   In CLAP hosts it is a note effect and can stand before the synthesizer on the same track.
3. Choose a preset, and make it your own. Pressing in the picture holds a note, to try a sound.

A pad with a slow attack and a long release, and some reverb after it, makes the softest clouds. For
hosts that take no MIDI from plugins, make a port with
[loopMIDI](https://www.tobias-erichsen.de/software/loopmidi.html), choose it as **Output** under **MIDI**,
and use it as the MIDI input of the synthesizer's track. That goes past the DAW, so it isn't part of a
rendering.

### Grains

An arpeggiator plays a pattern. Here every note is thrown, and you set how far.

- **Rate** is free, with **Density** in grains a second, or follows the host's beat, from a
  whole bar down to 1/512: 256 grains a second at 120 BPM, where they melt into one granular sound.
  For that, use a synthesizer with a short attack and release, and a short **Grain length**.
- **Time scatter** is how far a grain may stray from its step. At 0 % they are even, like an arpeggiator.
- **Chance** leaves some out. **Grains at a time** throws several, **Spread over** a time.
- **Grain length** and **Length scatter**: longer than the time between them and grains overlap into a
  pad; a few milliseconds and they are dust.
- **Most at once** keeps the synthesizer from running out of voices.

### Notes

Grains only play the notes you hold, plus what you add to them:

- **Chord on each note** makes a chord of a single key.
- **Harmonic interval** moves some grains, as many as **Interval chance** says, by a third, a fifth and
  so on. **Added notes fit** keeps those in the chord you hold or in a scale.
- **Octaves down**, **Octaves up** and **Octave scatter** spread them out. **Lowest note** and **Highest
  note** fold what lands outside back in, an octave at a time.
- **Next note** is any, another than the last, or one close by.

### Cloud

- **Fade in** and **Fade out** are of the whole cloud. The last chord goes on softly after you let go, and
  a new one takes over from it without a gap.
- **Velocity** and **Velocity scatter** follow how hard the notes were played.
- **Latch** goes on until the next chord. The sustain pedal does so while it is down.
- **Repeatable**: with a number, the same place in the song sounds the same each time, also when it is
  rendered. Another number is another cloud.

All grains go to the **Output channel** under **MIDI**: 1 to 16, or 0 for all of them. Use all for several
instruments that listen to a channel each. One that listens to every channel would play each grain 16 times. **Settings** are dragged, or typed after a click. A
right click puts one back. The host can automate all of them.

## Building

Needs CMake and Visual Studio 2022. Everything else is downloaded, at fixed versions.

    cmake -S native -B build -A x64
    cmake --build build --config Release
    ctest --test-dir build -C Release
    cmake --install build --config Release --prefix stage

It also builds on Linux, to work on it there.

- `src/engine`: held notes to grains. No plugin or interface in it.
- `src/midi`: the system's MIDI ports.
- `src/plugin`, `src/ui`: the iPlug2 plugin and what it draws.
- `resources/licenses`: the licences of what is built in.
