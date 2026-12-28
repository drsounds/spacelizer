SPACELIZER
Turns the notes you hold into a cloud of short ones, scattered over time, chord and octaves, for any
synthesizer to play. A base for ambient music. It makes no sound of its own.

What is in this folder, and where it goes:

  Spacelizer.vst3   VST 3 plugin.  Copy the whole folder to C:\Program Files\Common Files\VST3
  Spacelizer.clap   CLAP plugin.   Copy it to C:\Program Files\Common Files\CLAP
  Spacelizer.exe    The same as an app. It takes MIDI from the port you choose under File, Preferences,
                    and sends it to the one you choose there or under MIDI.

The plugin itself is Spacelizer.vst3\Contents\x86_64-win\Spacelizer.vst3, which is a DLL. Hosts look
for the folder around it.

Then scan for plugins in your DAW, put Spacelizer on an instrument track, and let another track with
a synthesizer take its MIDI from there. Write long chords on Spacelizer's track. If your DAW takes no
MIDI from plugins, make a port with loopMIDI and choose it as the output under MIDI in the plugin.

Spacelizer is free software under the GNU General Public License, version 3: see LICENSE.txt. The
licenses folder has those of what it is built with. More about it, and the source code:
https://github.com/drsounds/spacelizer/tree/main/native
