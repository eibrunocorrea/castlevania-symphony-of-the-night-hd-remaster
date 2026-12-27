// SPDX-License-Identifier: AGPL-3.0-or-later
// Adapted from renanbianchi/sotn-ultimate (AGPL-3.0), modified 2026-12-27: what
// the fields of a tone and of a sequence mean, and the times of the envelopes,
// are after its saturn_sfx.py.
//! The effects that a stage of the Saturn has in its own sound bank, as samples
//!
//! An effect is a short sequence, that plays tones of the bank of the stage, or
//! of the one that all the stages share. All of it is done here once, as the
//! sound chip would do it, so that the game only has to mix the result.

use crate::seq::{self, Event};
use crate::tone::{self, Layer};
use crate::{crt, Error, Result};
use std::collections::HashMap;
use std::path::Path;

/// what tells the bank and the sequence of each sound, in 0.BIN
const CONFIGS: usize = 0x3D5D5;
const CONFIG_SIZE: usize = 5;
const FIRST: usize = 0x600;
const COUNT: usize = 791;
/// the last one that the PS1 has too, of the ones that all the stages share
const LAST_COMMON: usize = 0x8E0;
const COMMON: &str = "SD_JO10.CRT";
const PLAYER: &str = "SD_ALK.CRT";

pub const RATE: usize = 44100;
const TAIL: usize = 2 * RATE;
const RANGE_DB: f64 = 96.0;
const STEP_DB: f64 = 0.375; // of the total level
const SILENCE: f64 = 0.001;
const MIX: f64 = 0.5; // one voice, as loud as it can be, is at half
/// sound.c makes them 1.47 times as loud, and past this they would be cut
const CEILING: f64 = 0.68;

/// milliseconds to go up, and to go down all of the range, for each rate
const ATTACK: [f64; 64] = [
    1e9, 1e9, 8100.0, 6900.0, 6000.0, 4800.0, 4000.0, 3400.0, 3000.0, 2400.0, 2000.0, 1700.0,
    1500.0, 1200.0, 1000.0, 860.0, 760.0, 600.0, 500.0, 430.0, 380.0, 300.0, 250.0, 220.0, 190.0,
    150.0, 130.0, 110.0, 95.0, 76.0, 63.0, 55.0, 47.0, 38.0, 31.0, 27.0, 24.0, 19.0, 15.0, 13.0,
    12.0, 9.4, 7.9, 6.8, 6.0, 4.7, 3.8, 3.4, 3.0, 2.4, 2.0, 1.8, 1.6, 1.3, 1.1, 0.93, 0.85, 0.65,
    0.53, 0.44, 0.40, 0.35, 0.0, 0.0,
];
const DECAY: [f64; 64] = [
    1e9, 1e9, 118200.0, 101300.0, 88600.0, 70900.0, 59100.0, 50700.0, 44300.0, 35500.0, 29600.0,
    25300.0, 22200.0, 17700.0, 14800.0, 12700.0, 11100.0, 8900.0, 7400.0, 6300.0, 5500.0, 4400.0,
    3700.0, 3200.0, 2800.0, 2200.0, 1800.0, 1600.0, 1400.0, 1100.0, 920.0, 790.0, 690.0, 550.0,
    460.0, 390.0, 340.0, 270.0, 230.0, 200.0, 170.0, 140.0, 110.0, 98.0, 85.0, 68.0, 57.0, 49.0,
    43.0, 34.0, 28.0, 25.0, 22.0, 18.0, 14.0, 12.0, 11.0, 8.5, 7.1, 6.1, 5.4, 4.3, 3.6, 3.1,
];

struct Package {
    name: String,
    songs: Vec<Vec<seq::Song>>,
    tones: tone::Bank,
    tone_data: Vec<u8>,
}

impl Package {
    fn open(game: &[u8], folder: &Path, name: &str) -> Result<Package> {
        let data = std::fs::read(folder.join(name))?;
        let (_, start, areas) = crt::areas_of(game, name, data.len())?;
        let (mut songs, mut tones) = (Vec::new(), None);
        for area in areas {
            let at = (area.address - start) as usize;
            let bytes = &data[at..(at + area.size as usize).min(data.len())];
            match crt::Contents::of(area.id) {
                Some(crt::Contents::Sequence) => songs.push(seq::decode(bytes)?.songs),
                Some(crt::Contents::Tone) => {
                    tones = Some((tone::decode(bytes, "")?, bytes.to_vec()));
                }
                None => {}
            }
        }
        let (tones, tone_data) =
            tones.ok_or_else(|| Error::Format(format!("{name} has no tones")))?;
        Ok(Package {
            name: name.to_string(),
            songs,
            tones,
            tone_data,
        })
    }
}

/// a value that changes along the time
#[derive(Clone)]
struct Track(Vec<(f64, f64)>);

impl Track {
    fn new(value: f64) -> Track {
        Track(vec![(0.0, value)])
    }
    fn at(&self, time: f64) -> f64 {
        let i = self.0.partition_point(|&(from, _)| from <= time);
        self.0[i.max(1) - 1].1
    }
}

#[derive(Clone)]
struct Channel {
    bank: u8,
    program: u8,
    volume: Track,
    expression: Track,
    pan: Track,
    bend: Track,
}

struct Note {
    channel: usize,
    bank: u8,
    program: u8,
    key: u8,
    velocity: u8,
    from: f64,
    to: f64,
}

fn seconds(song: &seq::Song, tick: u32) -> f64 {
    let (mut time, mut at) = (0.0, 0);
    for (i, tempo) in song.tempo.iter().enumerate() {
        let left = tick - at;
        let span = if i + 1 == song.tempo.len() {
            left
        } else {
            tempo.delta.min(left)
        };
        time += span as f64 * tempo.microseconds_per_quarter as f64 / 1e6 / song.resolution as f64;
        at += span;
        if at >= tick {
            break;
        }
    }
    time
}

/// The events in the order they play: a reference is a run of the ones before
fn unroll(song: &seq::Song) -> Result<Vec<&Event>> {
    let (mut starts, mut at) = (HashMap::new(), 0);
    for (i, event) in song.events.iter().enumerate() {
        starts.insert(at, i);
        at += seq::encoded_size(event)?;
    }
    let mut out = Vec::new();
    for event in &song.events {
        if let Event::Reference { target, count } = event {
            let first = *starts
                .get(&(*target as usize))
                .ok_or_else(|| Error::Format("a reference to the middle of an event".into()))?;
            out.extend(song.events[first..].iter().take(*count as usize));
        } else {
            out.push(event);
        }
    }
    Ok(out)
}

fn read_song(song: &seq::Song, notes: &mut Vec<Note>) -> Result<Vec<Channel>> {
    let mut channels = vec![
        Channel {
            bank: 0,
            program: 0,
            volume: Track::new(127.0),
            expression: Track::new(127.0),
            pan: Track::new(64.0),
            bend: Track::new(64.0),
        };
        16
    ];
    let (mut tick, mut long) = (0u32, 0u32);
    for event in unroll(song)? {
        match *event {
            Event::Note {
                channel,
                key,
                velocity,
                gate,
                delta,
                ..
            } => {
                tick += delta as u32;
                let state = &channels[channel as usize];
                notes.push(Note {
                    channel: channel as usize,
                    bank: state.bank,
                    program: state.program,
                    key,
                    velocity,
                    from: seconds(song, tick),
                    to: seconds(song, tick + gate as u32 + long),
                });
                long = 0;
            }
            Event::GateAdd { value } => long += value as u32,
            Event::DeltaAdd { value } => tick += value as u32,
            Event::Control {
                channel,
                controller,
                value,
                delta,
                ..
            } => {
                tick += delta as u32;
                let now = seconds(song, tick);
                let state = &mut channels[channel as usize];
                match controller {
                    7 => state.volume.0.push((now, value as f64)),
                    10 => state.pan.0.push((now, value as f64)),
                    11 => state.expression.0.push((now, value as f64)),
                    32 => state.bank = value,
                    _ => {}
                }
            }
            Event::Program {
                channel,
                program,
                delta,
                ..
            } => {
                tick += delta as u32;
                channels[channel as usize].program = program;
            }
            Event::Bend {
                channel,
                value,
                delta,
            } => {
                tick += delta as u32;
                let now = seconds(song, tick);
                channels[channel as usize].bend.0.push((now, value as f64));
            }
            Event::Aftertouch { delta, .. } | Event::Pressure { delta, .. } => tick += delta as u32,
            Event::Loop { delta } => tick += delta as u32,
            Event::End => break,
            Event::Reference { .. } => return Err(Error::Format("a reference in another".into())),
        }
    }
    Ok(channels)
}

fn read_samples(data: &[u8], layer: &Layer) -> Vec<f64> {
    let at = (layer.source_address & 0xF_FFFF) as usize;
    let count = layer.loop_end as usize + 1;
    if layer.source_address >> 20 & 1 != 0 {
        data.iter()
            .skip(at)
            .take(count)
            .map(|&b| b as i8 as f64 / 128.0)
            .collect()
    } else {
        data.get(at..)
            .unwrap_or(&[])
            .chunks_exact(2)
            .take(count)
            .map(|b| i16::from_be_bytes([b[0], b[1]]) as f64 / 32768.0)
            .collect()
    }
}

/// through the points of the curve that the tone has for how hard it is hit
fn level_of(bank: &tone::Bank, curve: u8, velocity: u8) -> f64 {
    let Some(curve) = bank.velocity_curves.get(curve as usize) else {
        return velocity as f64;
    };
    let [a, b, c] = &curve.segments;
    let points = [
        (0.0, a.level as f64),
        (b.velocity as f64, b.level as f64),
        (c.velocity as f64, c.level as f64),
        (127.0, 127.0),
    ];
    let v = velocity as f64;
    for pair in points.windows(2) {
        let ((x0, y0), (x1, y1)) = (pair[0], pair[1]);
        if v <= x1 {
            return if x1 > x0 {
                y0 + (y1 - y0) * (v - x0) / (x1 - x0)
            } else {
                y1
            };
        }
    }
    127.0
}

struct Envelope {
    level: f64, // while it goes up
    lost: f64,  // after that, in dB
    up: f64,
    first: f64,
    second: f64,
    release: f64,
    until: f64,
    plain: bool,
}

impl Envelope {
    fn new(layer: &Layer, ratio: f64) -> Envelope {
        let octave = ratio.log2().floor();
        let high = i32::from(ratio / octave.exp2() >= 1.5);
        let scaling = (layer.envelope >> 10 & 15) as i32;
        let rate = |field: u32| -> usize {
            if field & 31 == 0 {
                return 0;
            }
            let mut rate = (field & 31) as i32 * 2;
            if scaling != 15 {
                rate += octave as i32 + 2 * scaling + high;
            }
            rate.clamp(0, 63) as usize
        };
        let down = |field: u32| -> f64 {
            let time = DECAY[rate(field)];
            if time >= 1e8 {
                0.0
            } else {
                RANGE_DB / (time * RATE as f64 / 1000.0)
            }
        };
        let attack = ATTACK[rate(layer.envelope >> 16)];
        Envelope {
            level: if attack == 0.0 { 1.0 } else { 0.0 },
            lost: 0.0,
            up: if attack == 0.0 || attack >= 1e8 {
                0.0
            } else {
                1.0 / (attack * RATE as f64 / 1000.0).max(1.0)
            },
            first: down(layer.envelope >> 22),
            second: down(layer.envelope >> 27),
            release: down(layer.envelope),
            until: (layer.envelope >> 5 & 31) as f64 * RANGE_DB / 32.0,
            plain: layer.sound_direct & 1 != 0,
        }
    }

    fn step(&mut self, is_on: bool) -> f64 {
        if self.plain {
            return 1.0;
        }
        let out = self.level * 10f64.powf(-self.lost / 20.0);
        if !is_on {
            self.lost += self.release;
        } else if self.level < 1.0 {
            self.level = (self.level + self.up).min(1.0);
        } else {
            self.lost += if self.lost < self.until {
                self.first
            } else {
                self.second
            };
        }
        if self.lost >= RANGE_DB {
            0.0
        } else {
            out
        }
    }
}

fn play(
    note: &Note,
    channel: &Channel,
    package: &Package,
    bend_range: f64,
    layer: &Layer,
    out: &mut Vec<[f64; 2]>,
) {
    let samples = read_samples(&package.tone_data, layer);
    if samples.len() < 2 || layer.direct_pan >> 5 == 0 {
        return;
    }
    let base = layer.base_note as f64 - layer.fine_tune as f64 / 128.0;
    let ratio = |time: f64| {
        let bend = (channel.bend.at(time) - 64.0) / 64.0 * bend_range;
        ((note.key as f64 - base + bend) / 12.0).exp2()
    };
    let first = (note.from * RATE as f64).round() as usize;
    let on = (((note.to - note.from) * RATE as f64).round() as usize).max(1);
    let mut envelope = Envelope::new(layer, ratio(note.from));
    let struck = level_of(&package.tones, layer.velocity_curve, note.velocity);
    let mut side = [1.0, 1.0];
    if layer.direct_pan & 15 != 0 {
        side[usize::from(layer.direct_pan & 16 != 0)] = if layer.direct_pan & 15 == 15 {
            0.0
        } else {
            10f64.powf(-3.0 * (layer.direct_pan & 15) as f64 / 20.0)
        };
    }
    let total = if layer.sound_direct & 1 != 0 {
        0
    } else {
        layer.total_level
    };
    let fixed = MIX * ((layer.direct_pan >> 5) as f64 - 7.0).exp2();
    let (start, end) = (
        (layer.loop_start as usize).min(samples.len() - 1) as f64,
        (samples.len() - 1) as f64,
    );
    let kind = layer.source_address >> 21 & 3;
    let mut at = 0.0;
    for i in 0..on + TAIL {
        let time = note.from + i as f64 / RATE as f64;
        let mut from = at;
        if kind == 0 {
            if at > end {
                break;
            }
        } else if at > start && end > start {
            let span = end - start;
            from = if kind == 3 {
                let turn = (at - start) % (2.0 * span);
                start + if turn < span { turn } else { 2.0 * span - turn }
            } else {
                start + (at - start) % span
            };
        }
        let left = from as usize;
        let right = (left + 1).min(samples.len() - 1);
        let dot = samples[left] + (samples[right] - samples[left]) * from.fract();
        let loud = envelope.step(i < on);
        if i > on && loud == 0.0 {
            break;
        }
        let volume = channel.volume.at(time);
        let lost = total as f64
            + (127.0 - struck)
            + (127.0 - volume)
            + (127.0 - channel.expression.at(time));
        let gain = if volume <= 0.0 {
            0.0
        } else {
            fixed * loud * 10f64.powf(-STEP_DB * lost / 20.0)
        };
        let pan = channel.pan.at(time);
        let sides = [
            ((127.0 - pan) / 63.0).clamp(0.0, 1.0) * side[0],
            (pan / 64.0).clamp(0.0, 1.0) * side[1],
        ];
        if out.len() <= first + i {
            out.resize(first + i + 1, [0.0; 2]);
        }
        for (k, value) in out[first + i].iter_mut().enumerate() {
            *value += dot * gain * sides[k];
        }
        at += ratio(time);
    }
}

pub struct Sound {
    pub id: usize,
    pub priority: u8,
    song: (u8, u8),
    /// the one that has its samples
    same: Option<usize>,
    /// both sides are the same in most
    pub channels: usize,
    pub samples: Vec<i16>,
}

fn render(packages: &[Package; 3], id: usize, kind: u8, index: usize) -> Result<Option<Vec<[f64; 2]>>> {
    let (package, table) = match kind {
        0 => (&packages[0], 0),
        1 => (&packages[1], 0),
        2 => (&packages[2], 0),
        _ => (&packages[2], 1),
    };
    let Some(song) = package.songs.get(table).and_then(|songs| songs.get(index)) else {
        return Ok(None);
    };
    let mut notes = Vec::new();
    let channels = read_song(song, &mut notes)?;
    let mut out = Vec::new();
    for note in &notes {
        let voice = packages
            .get(note.bank as usize)
            .and_then(|from| Some((from, from.tones.voices.get(note.program as usize)?)));
        let Some((from, voice)) = voice else {
            println!("sound {id:03X}: no tone {}:{}", note.bank, note.program);
            continue;
        };
        for layer in &voice.layers {
            if (layer.start_note..=layer.end_note).contains(&note.key) {
                let range = (voice.play_mode_and_bend_range & 15) as f64;
                play(note, &channels[note.channel], from, range, layer, &mut out);
            }
        }
    }
    while out.last().is_some_and(|s| s[0].abs().max(s[1].abs()) < SILENCE) {
        out.pop();
    }
    Ok((!out.is_empty()).then_some(out))
}

/// All the effects that only the bank of the stage has, or that the PS1 does not.
/// With `shared`, the ones that the PS1 has too, to compare how loud they are.
pub fn render_stage(disc: &Path, bank: &str, shared: bool) -> Result<Vec<Sound>> {
    let game = std::fs::read(disc.join("0.BIN"))?;
    let folder = disc.join("SD");
    let packages = [
        Package::open(&game, &folder, COMMON)?,
        Package::open(&game, &folder, PLAYER)?,
        Package::open(&game, &folder, bank)?,
    ];
    let configs = game
        .get(CONFIGS..CONFIGS + COUNT * CONFIG_SIZE)
        .ok_or_else(|| Error::Format("0.BIN does not reach the sounds".into()))?;
    let mut sounds: Vec<Sound> = Vec::new();
    for (i, config) in configs.chunks_exact(CONFIG_SIZE).enumerate() {
        let id = FIRST + i;
        if config[0] == 1 || shared != (config[0] == 0 && id <= LAST_COMMON) {
            continue;
        }
        // many numbers are of the same one
        let song = (config[0], config[3]);
        if let Some(same) = sounds.iter().position(|s| s.song == song && s.same.is_none()) {
            sounds.push(Sound {
                id,
                priority: config[4],
                song,
                same: Some(same),
                channels: sounds[same].channels,
                samples: Vec::new(),
            });
            continue;
        }
        // the ones that the bank of the stage lacks are silent in it: what the
        // PS1 would play instead is of the stage before
        let out = render(&packages, id, config[0], config[3] as usize)?.unwrap_or_default();
        let peak = out
            .iter()
            .fold(CEILING, |top, s| top.max(s[0].abs()).max(s[1].abs()));
        let is_wide = out.iter().any(|s| (s[0] - s[1]).abs() > 1e-6);
        let channels = if is_wide { 2 } else { 1 };
        let samples = out
            .iter()
            .flat_map(|s| s[..channels].to_vec())
            .map(|s| (s / peak * CEILING * 32767.0).round() as i16)
            .collect();
        sounds.push(Sound {
            id,
            priority: config[4],
            song,
            same: None,
            channels,
            samples,
        });
    }
    let count = sounds.iter().filter(|s| !s.samples.is_empty()).count();
    println!("{}: {count} different sounds", packages[2].name);
    Ok(sounds)
}

/// How many there are, five numbers for each and the samples. See sound.c
pub fn export(disc: &Path, bank: &str, shared: bool, output: &Path) -> Result<()> {
    let sounds = render_stage(disc, bank, shared)?;
    let mut data = (sounds.len() as u32).to_le_bytes().to_vec();
    let (mut at, mut starts) = (0, Vec::new());
    for sound in &sounds {
        starts.push(sound.same.map_or(at, |same| starts[same]));
        let samples = &sounds[sound.same.unwrap_or(starts.len() - 1)].samples;
        let (start, frames) = (starts[starts.len() - 1], samples.len() / sound.channels);
        for value in [sound.id, sound.priority as usize, sound.channels, start, frames] {
            data.extend((value as u32).to_le_bytes());
        }
        at += sound.samples.len();
    }
    for sound in &sounds {
        data.extend(sound.samples.iter().flat_map(|s| s.to_le_bytes()));
    }
    if let Some(parent) = output.parent() {
        std::fs::create_dir_all(parent)?;
    }
    std::fs::write(output, data)?;
    Ok(())
}
