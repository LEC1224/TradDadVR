"""Reimport local ElevenLabs takes with Unreal Python. Makes no network requests.

Put each original <name>.mp3 in Saved/ClimbSound/ELEJSABiBAB2zb9l1His.
The rip layers Cam, Nut, Whip, Scrape and Rock are MP3s in Saved/ClimbSound/Rip.
Requires ffmpeg on PATH. The cooked game only uses the imported Sound Waves.
"""

from array import array
from pathlib import Path
import re
import subprocess
import wave

import unreal as ue

root = Path(ue.Paths.convert_relative_path_to_full(ue.Paths.project_saved_dir())) / "ClimbSound"
originals = root / "ELEJSABiBAB2zb9l1His"

# Generation ID, start/end in seconds, extra processing. Breathing starts in
# a natural pause. Leave a beat between the hardware striking rock and clipping.
takes = {
    "Woods": ("GScvr8JAjKJj0rp7o7FN", 0, 29, "highpass=f=75"),
    "Wind": ("fXactNhprkpy5wa1LDHv", 0, 23, "highpass=f=48"),
    "Raven": ("Gpn3r2EKXPWpui2unlZR", 0, 3.6, "highpass=f=100"),
    "BreathCalm": ("IG6NRABeOHJXA4akyu1C", 1.18, 12.15, "highpass=f=90"),
    "BreathEffort": ("jxviEBjujrp0TIjSWj7I", 1.59, 10.67, "highpass=f=90,atempo=1.28"),
    "BreathFear": ("LR5nPSqbNqj3cEemCEVq", .46, 8.74, "highpass=f=90,atempo=0.85"),
    "GrabEdge": ("YFmkH6OfgUcKaO1qJrtQ", .043, .30, "highpass=f=65"),
    "GrabJam": ("ck5URMjLJuAiZ8D3aCXj", .021, .44, "highpass=f=55"),
    "GrabPalm": ("9NYiGvp99KGPr4Waagm2", 0, .68, "highpass=f=75,atempo=1.45"),
    "NutRock": ("CSZRcMlKRVm42qti2pKV", .15, .55, "highpass=f=110"),
    "CamRock": ("fSUZlyC4k0dMSrBBo09g", .26, .61, "highpass=f=110"),
    "Clip": ("z3YQ391khRJ5BzEeHFNL", 0, .29, "highpass=f=110,adelay=115"),
    "Trigger": ("9qP7nbZZ7z4trCNsplfi", 0, .52, "highpass=f=140"),
    # Keep the gate snap at the moment the rope enters the draw.
    "RopeClip": ("m2Z5hkAKszZwyEAUi9PF", .57, 1.14, "highpass=f=115"),
    "RopeCatch": ("Wb1NdgLRsv27lKu4VUxq", 0, 1.27, "highpass=f=65"),
    "SlipGasp": ("ybw1q247DHvMNLhxdyaz", 0, .63, "highpass=f=85"),
    "Strain": ("hsVqFJn9bb0ng8q5JJ5Q", 0, .81, "highpass=f=80"),
    # Use the anxious catch in the voice before the long cry.
    "Tension": ("CSZDxvGM9shL9e1rFFwi", .18, 1.63, "highpass=f=80,afade=t=out:st=0.82:d=0.62"),
    "FallScream": ("DzSajfcvAWCkaYIH5FFl", 0, 2.98, "highpass=f=100,lowpass=f=7000"),
    "CliffGust": ("CG0Vo4Nsf7ttkTquxVBx", 0, 7.48, "highpass=f=64"),
    "Songbirds": ("Lviwb0QFIYv4Z2RZKIVN", 0, 6.48, "highpass=f=210"),
}
loops = {"Woods", "Wind", "BreathCalm", "BreathEffort", "BreathFear"}


# Trim first, then pitch the isolated layers. Place the metal release
# just before the rope rush so the whip can be heard over the ring.
# source, trim in/out (s), playback rate, onset (ms), peak, filtering
rip_mixes = {
    "GearRipA": [
        ("Rock", .232, .671, .82, 0, .76, "highpass=f=140"),
        ("Scrape", .235, .945, .86, 0, .84, "highpass=f=180,lowpass=f=10500"),
        ("Cam", .475, .766, .91, 4, .52, "highpass=f=145"),
        ("Whip", .070, .56, .87, 45, .90, "highpass=f=100,highshelf=f=1400:g=5"),
        ("Nut", .562, .855, .9, 285, .26, "highpass=f=350"),
    ],
    "GearRipB": [
        ("Nut", .080, .285, .72, 0, .48, "highpass=f=170"),
        ("Rock", .256, .73, .75, 0, .78, "highpass=f=125"),
        ("Scrape", .204, .97, .96, 20, .79, "highpass=f=200"),
        ("Whip", .079, .559, .99, 114, .88, "highpass=f=103,highshelf=f=1320:g=4"),
        ("Cam", .468, .809, .83, 226, .47, "highpass=f=150"),
    ]
}


def mix_rip(name):
    rate = 44100
    output = []
    for source, start, end, speed, delay, peak, eq in rip_mixes[name]:
        track = root / "Rip" / (source + ".mp3")
        filters = (f"atrim=start={start}:end={end},asetpts=PTS-STARTPTS,"
                   f"asetrate={round(rate*speed)},aresample={rate},{eq},afade=t=in:d=0.003,"
                   "areverse,afade=t=in:d=0.050,areverse")
        raw = subprocess.run(
            ["ffmpeg", "-nostdin", "-v", "error", "-i", str(track), "-af", filters,
             "-ac", "1", "-f", "f32le", "-"], check=True, capture_output=True,
            creationflags=subprocess.CREATE_NO_WINDOW,
        ).stdout
        samples = array("f", raw)
        gain = peak / max(map(abs, samples))
        offset = round(rate * delay / 1000)
        output.extend([0.] * (offset + len(samples) - len(output)))
        for i, sample in enumerate(samples, offset):
            output[i] += sample * gain

    path = root / f"{name}.wav"
    gain = 32767 * .67 / max(map(abs, output))
    with wave.open(str(path), "wb") as wav:
        wav.setparams((1, 2, rate, 0, "NONE", "NONE"))
        wav.writeframes(array("h", (round(s * gain) for s in output)).tobytes())
    return path


def prepare(name):
    if name in rip_mixes:
        return mix_rip(name)
    _, start, end, effect = takes[name]
    track = originals / f"{name}.mp3"
    wav = root / f"{name}.wav"
    # Keep the woodland stereo. Hardware, holds and birds are positioned by
    # the mixer, while wind and breathing stay centred on the listener.
    channels = "" if name == "Woods" else "pan=mono|c0=0.5*c0+0.5*c1,"
    attack = .012 if name in loops else .001
    filters = (f"atrim=start={start}:end={end},asetpts=PTS-STARTPTS,{channels}"
               f"afade=t=in:d={attack},{effect},areverse,afade=t=in:d=0.012,areverse")

    def convert(chain, *output):
        return subprocess.run(
            ["ffmpeg", "-nostdin", "-y", "-i", str(track), "-af", chain, *output],
            check=True, capture_output=True, creationflags=subprocess.CREATE_NO_WINDOW,
        ).stderr

    report = convert(filters + ",volumedetect", "-f", "null", "-")
    peak = float(re.search(rb"max_volume: ([-.0-9]+) dB", report).group(1))
    convert(f"{filters},volume={-4 - peak}dB", "-c:a", "pcm_s16le", str(wav))
    return wav


assets = ue.get_editor_subsystem(ue.EditorAssetSubsystem)
tools = ue.AssetToolsHelpers.get_asset_tools()
for name in (*takes, *rip_mixes):
    if "-MissingSounds" in ue.SystemLibrary.get_command_line() and assets.does_asset_exist("/Game/Audio/" + name):
        continue
    task = ue.AssetImportTask()
    task.filename = str(prepare(name))
    task.destination_path = "/Game/Audio"
    task.automated = True
    task.replace_existing = True
    task.factory = ue.SoundFactory()
    tools.import_asset_tasks([task])
    sound, = task.get_objects()
    assert isinstance(sound, ue.SoundWave)
    sound.set_editor_property("looping", name in loops)
    sound.set_editor_property("compression_quality", 78)
    loading = ue.SoundWaveLoadingBehavior
    sound.set_editor_property("loading_behavior", loading.RETAIN_ON_LOAD if name in loops else loading.FORCE_INLINE)
    assert assets.save_loaded_asset(sound, False)
    ue.log(f"Climbing audio saved {name}")
