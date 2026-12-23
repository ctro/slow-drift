// Everything Drift is made of: scales, sounds, beats, kinds of world. Written by hand, except LV, which test/level.js measures.
// node port/gen_tables.js turns it into port/app/dsp/tables.h for the synth; every build does that first.
// ---------- musical material: all hand-picked, so every roll is safe ----------
// Progressions are scale degrees; none of them uses the mode's diminished chord.
const MODES = {
  ionian:     { s: [0,2,4,5,7,9,11], dim: 6, p: [[0,5,3,3],[3,0,1,0],[0,2,3,1],[0,2,5,3],[3,2,1,0],[0,3,0,4],[3,4,5,0]] },
  dorian:     { s: [0,2,3,5,7,9,10], dim: 5, p: [[0,3,0,3],[0,6,3,0],[0,2,3,3],[0,1,2,3],[0,3,6,2]] },
  aeolian:    { s: [0,2,3,5,7,8,10], dim: 1, p: [[0,5,2,6],[0,3,5,6],[5,6,0,0],[0,2,5,3],[3,0,5,2],[5,3,0,6]] },
  lydian:     { s: [0,2,4,6,7,9,11], dim: 3, p: [[0,1,0,1],[0,1,5,4],[0,4,1,0],[0,2,5,1]] },
  mixolydian: { s: [0,2,4,5,7,9,10], dim: 2, p: [[0,6,3,0],[0,4,3,0],[0,3,6,3],[3,0,4,0]] },
};
// Same seven notes, different home: the smoothest possible key change.
const RELATIVE = { ionian: ['aeolian', 9], aeolian: ['ionian', 3], dorian: ['mixolydian', 5], mixolydian: ['dorian', 7], lydian: ['ionian', 7] };

// One voice shape for everything. saw/tri/fm mix, detune, filter, envelope.
const T = o => Object.assign({ saw:0, tri:0, sin:1, det:0, fr:1, fi:0, fd:9, cut:4000, ce:0, cd:.4, a:.005, d:2, s:0, r:.6, vib:0, trem:0, nz:0, sq:0, ks:0, br:0, kn:0, sw:0, ens:0, dry:0, form:0, form2:0, bow:0, late:0, hold:1.1, pluck:0, shape:0, scoop:0, body:.5, vow:0, lv:1 }, o);
const PADS = {
  velvet:  T({ saw:.55, sin:.5, det:9, cut:850, a:2.4, d:4, s:.8, r:4.5 }),
  breath:  T({ tri:.8, sin:.3, det:5, cut:1300, a:2.8, d:4, s:.85, r:5, vib:.12, nz:.10 }),
  glass:   T({ sin:.9, fr:2, fi:.55, fd:6, det:6, cut:2600, a:1.8, d:5, s:.7, r:5 }),
  strings: T({ saw:.8, sin:.2, det:14, cut:1250, a:2.1, d:4, s:.85, r:4, trem:.1 }),
  choir:   T({ saw:.8, sin:0, vow:[620,1050,2500], det:11, a:2.2, d:4, s:.9, r:4.5, vib:.14, nz:.05 }),
  hum:     T({ saw:.7, sin:.25, vow:[320,820,2300], det:8, a:2.6, d:4, s:.9, r:5, vib:.1 }),
  accordion: T({ sq:.4, saw:.3, sin:.2, det:13, cut:1500, a:.9, d:3, s:.85, r:2.2, trem:.1 }),
  neon:    T({ saw:.5, sq:.35, sin:.1, det:17, cut:700, ce:1, cd:3, a:.7, d:4, s:.75, r:3 }),
  organ:   T({ sin:.8, tri:.25, fr:3, fi:.18, det:4, cut:1700, a:1.4, d:3, s:.9, r:3.5, trem:.14 }),
};
const KEYS = {
  'electric piano': T({ fr:1, fi:1.1, fd:.7, det:3, cut:2600, a:.004, d:1.9, r:.8, trem:.16 }),
  vibraphone:       T({ fr:4, fi:.42, fd:.22, cut:5000, a:.003, d:2.6, r:1.4, trem:.24 }),
  'felt piano':     T({ tri:.8, sin:.5, det:2, cut:900, ce:1.1, cd:.18, a:.006, d:1.7, r:.6, nz:.03 }),
  kalimba:          T({ fr:5, fi:.7, fd:.05, cut:4200, a:.002, d:.75, r:.5 }),
  'music box':      T({ fr:7, fi:.32, fd:.3, cut:6000, a:.002, d:1.5, r:1 }),
  'nylon guitar':   T({ ks:.34, dec:.9965, body:1, a:.001, d:9, s:1, r:.3 }),
  harp:             T({ ks:.5, dec:.9978, body:.45, a:.001, d:9, s:1, r:1.4 }),
  koto:             T({ ks:.95, dec:.9950, a:.001, d:9, s:1, r:.5, vib:.12 }),
  marimba:          T({ fr:4, fi:.55, fd:.03, cut:2600, a:.002, d:.55, r:.3 }),
  celesta:          T({ fr:3, fi:.5, fd:.16, det:2, cut:7000, a:.002, d:1.3, r:.9 }),
  'toy piano':      T({ fr:5.4, fi:.45, fd:.09, tri:.3, cut:5000, a:.002, d:.8, r:.4 }),
  'glass bow':      T({ sin:.9, fr:3, fi:.12, fd:9, det:5, cut:4500, a:.7, d:3, s:.7, r:2.4, vib:.12, nz:.02 }),
  'muted horn':     T({ saw:.7, sin:.2, det:3, cut:520, ce:.9, cd:.9, a:.16, d:2, s:.7, r:.6, vib:.14 }),
  ocarina:          T({ sin:.9, tri:.2, cut:2600, a:.09, d:2, s:.75, r:.5, vib:.2, nz:.06 }),
  'neon pluck':     T({ sq:.5, saw:.4, sin:0, det:9, cut:420, ce:2.4, cd:.13, a:.002, d:.42, r:.25 }),
  'dub chord':      T({ saw:.6, sq:.3, sin:0, det:10, cut:480, ce:1.5, cd:.09, a:.003, d:.3, r:.2 }),
  church:           T({ fr:2.76, fi:.7, fd:1.1, det:2, cut:3600, a:.003, d:4, r:3 }),
  'soft pluck':     T({ saw:.6, tri:.4, sin:.2, det:7, cut:500, ce:2, cd:.22, a:.003, d:.9, r:.6 }),
};
// The worn shelf: the same family of players on tired gear.
Object.assign(PADS, {
  'tape choir':    T({ saw:.8, sin:0, vow:[560,980,2350], det:17, a:1.6, d:4, s:.85, r:3.5, vib:.2, nz:.12 }),
  'dusty strings': T({ saw:.8, sin:.1, det:23, cut:950, a:1.3, d:4, s:.8, r:3, trem:.16, nz:.08 }),
  'broken organ':  T({ sq:.3, sin:.7, fr:2, fi:.45, fd:40, det:19, cut:1250, a:.8, d:3, s:.85, r:2.4, trem:.26 }),
});
Object.assign(KEYS, {
  'worn rhodes':      T({ fr:1, fi:2.1, fd:.4, det:7, cut:1750, a:.004, d:1.8, r:.7, trem:.24 }),
  'tape flute':       T({ sin:.7, saw:.15, tri:.3, det:7, cut:1500, a:.05, d:2, s:.75, r:.35, vib:.28, nz:.15 }),
  'rusty bell':       T({ fr:1.414, fi:1.5, fd:.7, det:5, cut:2200, a:.003, d:2.3, r:1.6 }),
  'broken music box': T({ fr:6.8, fi:.6, fd:.2, det:15, cut:2700, a:.002, d:1.1, r:.7 }),
  'prepared piano':   T({ tri:.6, sin:.5, fr:2.4, fi:1.2, fd:.07, det:4, cut:1300, ce:.8, cd:.1, a:.002, d:1.2, r:.4, nz:.05 }),
  // air blown across a stopped pipe: mostly odd harmonics, breath that rings at the note, a puff and a scoop up at the start
  panpipe:            T({ sin:.75, sq:.13, tri:.12, cut:2900, br:1, scoop:1.3, hold:.16, a:.018, d:.9, s:.5, r:.13, vib:.14 }),
  'gritty organ':     T({ sq:.3, sin:.6, fr:2, fi:.6, fd:9, det:8, cut:1450, a:.015, d:1, s:.8, r:.22, trem:.18 }),
});
// Drops, frost, hollow wood, strings struck with hammers.
Object.assign(KEYS, {
  'water drop':   T({ sin:.95, fr:2, fi:.25, fd:.04, cut:3600, a:.002, d:.42, r:.3, scoop:5, kn:.15 }),
  'frost bell':   T({ sin:.9, fr:3.5, fi:.55, fd:.6, det:4, cut:5200, a:.002, d:3, r:2.2, trem:.08, kn:.12 }),
  bamboo:         T({ sin:.7, tri:.5, fr:3.3, fi:1.1, fd:.025, det:4, cut:2300, a:.002, d:.34, r:.2, kn:.7, nz:.02 }),
  'hollow flute': T({ sin:.85, tri:.15, br:1, cut:1700, a:.1, d:2, s:.8, r:.6, vib:.2, scoop:.7, hold:1.5 }),
  dulcimer:       T({ ks:.8, dec:.9972, body:.35, a:.001, d:9, s:1, r:.9 }),
  glow:           T({ sin:1, fr:1, fi:.4, fd:1.8, det:6, cut:2000, a:.05, d:2.8, s:.2, r:1.8, trem:.18 }),
  gong:           T({ sin:.9, fr:1.48, fi:1.2, fd:1.4, det:5, cut:1700, a:.004, d:4.5, r:3 }),
});
Object.assign(PADS, {
  haze:    T({ tri:.6, saw:.22, det:16, cut:700, a:3, d:4, s:.85, r:5, nz:.12 }),
  shimmer: T({ sin:.85, fr:4, fi:.2, fd:9, det:10, cut:4800, a:2.4, d:5, s:.75, r:5, trem:.2 }),
  pipes:   T({ sin:.75, sq:.12, br:.7, det:5, cut:1600, a:1, d:4, s:.85, r:2.6, vib:.08 }),
  swarm:   T({ saw:.65, tri:.2, det:26, cut:820, a:1.5, d:4, s:.85, r:3, trem:.24, nz:.04 }),
});
// What a player adds: breath or bow on held notes, the knock of a mallet on struck ones.
const HANDS = { ocarina:{ br:.55, scoop:.5, nz:.02, a:.05 }, 'tape flute':{ br:.7, scoop:.6, nz:.04 }, 'muted horn':{ br:.16, scoop:.7, det:5 }, 'glass bow':{ br:.22, a:.45, det:7 }, 
  vibraphone:{ kn:.3, det:3 }, kalimba:{ kn:.5, det:4 }, marimba:{ kn:.6, det:3 }, celesta:{ kn:.25, det:4, cut:4600 }, 'music box':{ kn:.2, det:4, cut:4200 }, 'toy piano':{ kn:.5, det:5, cut:3600 }, church:{ kn:.2, det:4 },
  'felt piano':{ kn:.5, det:4 }, 'electric piano':{ kn:.25, det:5 }, 'worn rhodes':{ kn:.3 }, 'rusty bell':{ kn:.3 }, 'prepared piano':{ kn:.6 }, 'neon pluck':{ sq:.3, saw:.35, sin:.3, ce:1.7, d:.6, kn:.3, det:12 } };
for (const n in HANDS) Object.assign(KEYS[n], HANDS[n]);
KEYS['soft pluck'] = T({ ks:.24, dec:.9935, body:1, a:.001, d:9, s:1, r:.25 });   // a palm-muted string, not a synth
// Sections. ens = how many players; each has their own tuning, vibrato, entrance and seat.
// form = where the wood or the mouth rings: [Hz, width, level]; form2 = the vowel a held note opens into. dry = the bare string.
const WOOD = [[285,.22,.5],[520,.25,.36],[1180,.3,.42],[2750,.36,.4]], CELLO = [[180,.24,.6],[420,.25,.42],[900,.3,.36],[2100,.4,.24]];
const AH = [[700,.13,1],[1150,.1,.6],[2750,.07,.3],[3400,.07,.16]], OO = [[330,.18,1.1],[760,.11,.42],[2500,.07,.09],[3300,.07,.04]], MM = [[260,.22,1.2],[950,.2,.12],[2200,.1,.05],[3000,.1,.02]], OH = [[460,.15,1],[850,.1,.6],[2600,.07,.16],[3300,.07,.07]];
const SEC = o => T(Object.assign({ sin:0, ens:5, det:11, s:.92, d:4, vib:.2, late:.12 }, o));
Object.assign(PADS, {
  strings:         SEC({ form:WOOD, dry:.75, cut:4600, a:1.1, r:2, bow:.05 }),
  'low strings':   SEC({ form:CELLO, dry:.7, cut:2500, a:1.4, r:2.4, bow:.06 }),
  'dusty strings': SEC({ form:WOOD, dry:.55, cut:2000, det:19, a:.9, r:1.8, bow:.12, vib:.28 }),
  choir:           SEC({ form:OO, form2:AH, cut:1500, det:14, a:1.3, r:2.4, bow:.09, vib:.26, late:.2 }),
  hum:             SEC({ form:MM, form2:OO, cut:1100, det:12, a:1.7, r:2.8, bow:.05, vib:.2, late:.25 }),
  'tape choir':    SEC({ form:OH, form2:AH, cut:1300, det:22, a:1, r:2, bow:.16, vib:.34, late:.2 }),
});
Object.assign(KEYS, {
  violin:    SEC({ ens:2, det:5, form:WOOD, dry:.7, cut:5200, a:.13, r:.5, bow:.07, vib:.32, late:.03, hold:1.7 }),
  cello:     SEC({ ens:2, det:5, form:CELLO, dry:.7, cut:2900, a:.15, r:.6, bow:.08, vib:.28, late:.03, hold:2 }),
  'chamber strings': SEC({ ens:4, det:10, form:WOOD, dry:.7, cut:4000, a:.22, r:.8, bow:.06, vib:.24, late:.06, hold:2 }),
  singers:   SEC({ ens:4, det:13, form:OO, form2:AH, cut:1700, a:.16, r:.6, bow:.1, vib:.26, late:.07, hold:1.9 }),
  'oo voices': SEC({ ens:3, det:11, form:MM, form2:OO, cut:1400, a:.14, r:.55, bow:.1, vib:.3, late:.05, hold:1.7 }),
});
const DIRT = ['tape', 'sampler', 'amp'];
const CHORUS = { ionian:[[3,4,0,5],[5,3,0,4],[3,0,4,5]], dorian:[[3,0,6,0],[2,6,3,0],[6,3,0,0]], aeolian:[[5,6,0,2],[5,2,6,0],[2,6,0,5]], lydian:[[4,1,0,0],[1,0,4,0]], mixolydian:[[3,6,0,0],[6,3,0,4]] };
// shape: [semitones above home, level, side]. Only homes and fifths, so any chord can sit on top.
// sw = how much each note swells and fades on its own. pluck = restruck four times a chord instead of held.
const LOW = [[0,1,0],[12,.55,-.4],[19,.28,.4]], MID = [[12,.9,0],[19,.6,-.45],[24,.4,.45]], HIGH = [[24,.8,-.5],[31,.5,.5],[36,.35,0],[12,.35,0]];
const DRONES = {
  hum:           T({ sin:1, tri:.25, det:4, cut:500, a:5, s:1, r:7, sw:.3, shape:LOW }),
  reed:          T({ saw:.6, sin:.6, det:8, cut:330, a:6, s:1, r:7, sw:.3, shape:LOW }),
  bowl:          T({ sin:.9, fr:2.71, fi:.5, fd:99, det:7, cut:1800, a:3, s:1, r:8, sw:.75, shape:[[12,1,0],[24,.5,-.5],[19,.35,.5]] }),
  wind:          T({ sin:.3, tri:.1, det:5, cut:1500, a:6, s:1, r:7, br:1.4, sw:.7, shape:[[12,.8,-.5],[24,.7,.5],[19,.4,0]] }),
  tanpura:       T({ ks:.5, dec:.9994, body:.8, a:.001, d:9, s:1, r:5, vib:.1, pluck:[19,12,12,0], shape:LOW }),
  harmonium:     T({ sq:.45, saw:.35, sin:.2, det:9, cut:1500, a:3, s:1, r:4, trem:.12, sw:.4, shape:MID }),
  'glass halo':  T({ sin:.8, fr:2, fi:.25, fd:99, det:9, cut:5000, a:5, s:1, r:7, sw:.85, shape:HIGH }),
  voices:        SEC({ ens:4, form:MM, form2:OH, cut:1200, det:13, a:4, s:1, r:6, bow:.07, sw:.6, shape:MID }),
  'bowed metal': T({ sin:.5, fr:1.414, fi:1.1, fd:99, det:6, cut:1300, a:5, s:1, r:7, sw:.7, shape:[[12,.9,-.3],[24,.4,.4]] }),
  'tape loop':   T({ saw:.7, tri:.4, sin:.2, det:19, cut:900, a:2, s:1, r:4, trem:.65, nz:.05, sw:.35, shape:[[0,.8,0],[12,.7,-.5],[19,.5,.5]] }),
  'singing stone': T({ sin:.75, fr:1.5, fi:.7, fd:99, det:8, cut:900, a:4, s:1, r:7, sw:.8, shape:LOW }),
  insects:       T({ sin:.4, sq:.12, tri:.2, det:14, cut:2600, br:.5, a:4, s:1, r:5, trem:.5, sw:.8, shape:[[12,.7,0],[36,.22,-.6],[43,.14,.6]] }),
  'deep pipe':   T({ sin:.7, tri:.4, det:4, cut:1200, br:.9, a:2.5, s:1, r:4, sw:.5, shape:[[0,.9,0],[12,.8,-.35],[24,.25,.35]] }),
};
// A bass note is recognised by its overtones, 150 to 800 Hz: small speakers play little else.
const BASSES = {
  sub:      T({ sin:.8, tri:.8, saw:.4, cut:1100, a:.012, d:2.2, s:.35, r:.25 }),
  upright:  T({ ks:.1, dec:.9925, body:.7, a:.002, d:9, s:1, r:.12 }),
  'bass guitar': T({ ks:.3, dec:.9965, body:.35, a:.002, d:9, s:1, r:.09 }),
  fretless: T({ sin:.85, saw:.25, fr:1, fi:.55, fd:.6, cut:900, ce:.25, cd:.5, a:.018, d:2.6, s:.5, r:.16, vib:.16, scoop:.25 }),
  'synth bass': T({ saw:.8, sq:.25, sin:.6, det:7, cut:620, ce:.9, cd:.3, a:.006, d:1.4, s:.45, r:.14 }),
  pulse:    T({ saw:.5, sq:.3, sin:.5, cut:520, ce:1, cd:.12, a:.004, d:.4, s:.16, r:.08 }),
  deep:     T({ sin:.8, fr:2, fi:.7, fd:1.6, tri:.4, saw:.25, cut:1000, a:.02, d:3, s:.6, r:.2 }),
  bowed:    T({ sin:.6, saw:.7, det:5, cut:760, a:.7, d:3, s:.9, r:1.6 }),
  // the smooth ones: nothing sweeps, nothing twangs, a soft start and an even hold
  round:    T({ sin:.7, tri:.8, saw:.16, cut:1100, a:.035, d:4, s:.75, r:.3 }),
  'velvet bass': T({ tri:.9, saw:.22, det:4, cut:520, a:.06, d:5, s:.85, r:.4 }),
  'felt bass': T({ sin:.75, tri:.7, saw:.2, cut:900, a:.02, d:1.6, s:.4, r:.22 }),
};
for (const k in BASSES) BASSES[k].low = true;      // a bass note's layers start together, or some notes boom and others vanish
// Bass lines: [step of 32, what (0 root, 1 fifth, 2 octave, 3 third, 4 a step into the next chord), how busy it has to be, how hard]
const LINES = [
  [[0,0,0,.85],[16,0,.3,.62],[26,2,.62,.55]],
  [[0,0,0,.85],[12,1,.2,.6],[16,0,.35,.66],[24,1,.5,.55],[30,4,.3,.6]],
  [[0,0,0,.85],[6,0,.4,.5],[10,2,.25,.6],[16,1,.15,.66],[22,3,.45,.55],[28,4,.3,.6]],
  [[0,0,0,.85],[8,3,.4,.58],[16,1,.15,.66],[24,2,.35,.58],[28,4,.5,.55]],
];
const TEXTURES = { vinyl:[1,0,0,.25], rain:[0,1,0,0], sea:[0,0,1,0], tape:[.25,0,0,1], hush:[0,0,.25,.3] };
const KITS = {
  dusty: { kf:50, kd:.26, kc:.5, sf:185, sn:.12, st:.4, hc:5200, hd:.035 },
  soft:  { kf:46, kd:.34, kc:.25, sf:320, sn:.05, st:.75, hc:6500, hd:.028 },
  brush: { kf:52, kd:.22, kc:.2, sf:210, sn:.2, st:.12, hc:4300, hd:.06 },
  hand:  { kf:74, kd:.2, kc:.12, sf:215, sn:.03, st:1.1, hc:3800, hd:.04 },
  drum_machine: { kf:44, kd:.4, kc:.1, sf:190, sn:.15, st:.3, hc:7800, hd:.024 },
  wood:  { kf:48, kd:.3, kc:.3, sf:430, sn:.03, st:.9, hc:7200, hd:.02 },
};
// Kicks. f pitch, drop how far it falls and in how long, d ring, on how soft the front is, h knock an octave up, n puff of low noise and how long, lv level
const KICKS = {
  round: { f:59, drop:110, dt:.03,  d:.26,  on:900, h:.42, n:.75, nt:.008, nc:.3,  lv:1 },
  muted: { f:64, drop:70,  dt:.012, d:.06,  on:500, h:.3,  n:1.2, nt:.022, nc:.07, lv:1.25 },
  thump: { f:56, drop:45,  dt:.025, d:.1,   on:260, h:.35, n:.9,  nt:.03,  nc:.05, lv:1.25 },
  thud:  { f:88, drop:60,  dt:.01,  d:.045, on:700, h:.25, n:2.2, nt:.035, nc:.05, lv:1.2 },
  heart: { f:48, drop:22,  dt:.05,  d:.14,  on:90,  h:.45, n:.3,  nt:.04,  nc:.04, lv:1.35 },
  box:   { f:104, drop:50, dt:.012, d:.07,  on:900, h:.5,  n:1.3, nt:.014, nc:.16, lv:.9 },
};
// [instrument, step of 16, velocity, how busy it has to be before this hit plays]
const GROOVES = {
  'boom bap':  [['k',0,1,.05],['s',4,.8,.22],['s',12,.85,.18],['k',10,.75,.32],['k',7,.5,.62],['h',2,.5,.4],['h',6,.6,.34],['h',10,.5,.4],['h',14,.6,.34],['h',0,.7,.5],['h',4,.6,.5],['h',8,.7,.5],['h',12,.6,.5],['h',15,.3,.74],['h',7,.28,.8],['s',15,.25,.86]],
  'half time': [['k',0,1,.05],['s',8,.85,.18],['k',6,.6,.42],['k',11,.6,.6],['h',4,.55,.3],['h',12,.55,.3],['h',2,.4,.45],['h',6,.4,.45],['h',10,.4,.45],['h',14,.45,.45],['h',13,.28,.72],['s',14,.22,.8],['h',5,.25,.85]],
  heartbeat:   [['k',0,1,.05],['k',8,.75,.14],['s',12,.6,.28],['s',4,.55,.44],['h',2,.45,.38],['h',6,.5,.38],['h',10,.45,.38],['h',14,.5,.38],['h',11,.25,.7],['k',15,.35,.76],['h',3,.25,.82]],
  lazy:        [['k',0,1,.05],['s',4,.8,.2],['s',12,.8,.2],['k',7,.65,.34],['k',10,.6,.5],['h',0,.5,.42],['h',3,.32,.68],['h',4,.55,.42],['h',6,.4,.55],['h',8,.5,.42],['h',11,.32,.68],['h',12,.55,.42],['h',14,.45,.55],['s',9,.2,.84]],
  'dusty break': [['k',0,1,.05],['k',2,.6,.4],['s',4,.9,.14],['k',10,.85,.24],['s',12,.9,.14],['s',7,.3,.46],['s',9,.28,.6],['h',0,.6,.26],['h',2,.45,.26],['h',4,.6,.26],['h',6,.5,.26],['h',8,.6,.26],['h',10,.45,.26],['h',12,.6,.26],['h',14,.55,.26],['s',15,.3,.72],['k',11,.5,.66]],
  shuffle:     [['k',0,1,.05],['s',4,.8,.14],['k',6,.6,.36],['k',8,.8,.22],['s',12,.85,.14],['h',2,.6,.2],['h',3,.3,.44],['h',6,.6,.2],['h',7,.3,.44],['h',10,.6,.2],['h',11,.3,.44],['h',14,.6,.2],['h',15,.35,.44],['s',10,.25,.78]],
  'two step':  [['k',0,1,.05],['s',4,.85,.14],['k',10,.85,.18],['s',12,.85,.14],['h',2,.6,.24],['h',5,.3,.5],['h',6,.6,.24],['h',9,.35,.42],['h',10,.5,.24],['h',14,.6,.24],['k',7,.45,.6],['s',15,.25,.74],['h',13,.3,.66]],
  'night drive': [['k',0,.9,.05],['k',8,.85,.1],['k',4,.8,.34],['k',12,.8,.34],['s',4,.6,.22],['s',12,.65,.22],['h',2,.5,.3],['h',6,.55,.3],['h',10,.5,.3],['h',14,.55,.3],['h',1,.2,.66],['h',5,.2,.66],['h',9,.2,.66],['h',13,.2,.66],['h',15,.3,.8]],
  pattering:   [['s',0,.5,.05],['s',6,.35,.2],['k',0,.5,.12],['s',10,.4,.3],['h',4,.4,.35],['h',12,.4,.35],['s',13,.3,.5],['k',8,.45,.42],['s',3,.25,.7],['h',14,.3,.75]],
  distant:     [['k',0,.8,.12],['h',8,.35,.35],['s',12,.3,.5],['k',10,.4,.68],['h',4,.3,.75]],
  dub:         [['k',0,1,.05],['s',12,.7,.18],['s',7,.35,.52],['k',8,.55,.58],['h',2,.5,.32],['h',6,.55,.32],['h',10,.5,.32],['h',14,.6,.32],['h',15,.28,.72],['k',11,.4,.78]],
};
Object.assign(GROOVES, {
  'just kick':      [['k',0,.9,.05],['k',8,.6,.3],['k',11,.4,.62],['k',6,.4,.8],['c',12,.3,.6],['c',4,.24,.74],['b',2,.26,.68],['b',6,.3,.68],['b',10,.26,.68],['b',14,.32,.68]],
  'kick and snare': [['k',0,.9,.05],['s',8,.55,.2],['k',10,.55,.42],['k',3,.35,.7],['s',15,.2,.84]],
  'kick and clap':  [['k',0,.9,.05],['c',12,.6,.16],['k',7,.5,.44],['c',4,.4,.62],['k',10,.4,.76]],
  'soft claps':     [['c',4,.55,.05],['c',12,.65,.12],['b',2,.35,.4],['b',10,.35,.4],['c',15,.25,.74]],
  'hand drums':     [['o',0,.8,.05],['t',6,.5,.16],['t',10,.6,.24],['o',8,.5,.36],['t',3,.3,.5],['t',13,.35,.6],['o',14,.35,.78]],
  shaker:           [['b',0,.6,.05],['b',4,.5,.08],['b',8,.6,.08],['b',12,.5,.08],['b',2,.3,.3],['b',6,.3,.3],['b',10,.3,.3],['b',14,.35,.3],['o',0,.6,.42],['t',11,.35,.6]],
});
// The same for bars of twelve: a waltz-like sway.
const SWAYS = {
  waltz:      [['k',0,.95,.05],['s',4,.4,.2],['s',8,.5,.2],['h',4,.4,.36],['h',8,.45,.36],['h',2,.25,.62],['h',10,.3,.62],['k',10,.4,.78]],
  'slow sway': [['k',0,1,.05],['s',6,.75,.16],['h',2,.4,.32],['h',4,.45,.32],['h',8,.4,.32],['h',10,.45,.32],['k',4,.45,.6],['s',11,.22,.8]],
};
Object.assign(SWAYS, {
  'lilting kick':  [['k',0,.9,.05],['k',6,.45,.34],['k',10,.35,.7],['c',8,.26,.62],['b',4,.26,.68],['b',10,.3,.68]],
  'swaying claps': [['k',0,.75,.05],['c',6,.6,.12],['b',4,.3,.42],['b',10,.3,.42],['c',11,.22,.76]],
  'rolling hands': [['o',0,.8,.05],['t',4,.4,.24],['t',6,.6,.14],['t',10,.45,.36],['o',8,.35,.6],['t',3,.25,.78]],
});
// Kinds of world: 42 of them, six families of seven, each moving the way something in nature does.
// K(pace, bars, ways of playing, first players, second voices ('' none), pads, basses, drones, beats, bare percussion, kits, weather, the rest)
// The rest: mo darker or lighter than the knob says, sc a scale with gaps (1 five notes, 2 the koto's five, 3 no third), reg higher or lower,
// sw how far the beat may swing, haze, beat how loud the drums sit, grit, pipes and song how often, perc how often bare percussion, look the picture.
const FAMILY = ['water', 'sky', 'forest', 'earth', 'night', 'life'], KINDS = {}, WORN = {}, PIPES = {}, SONG = {}, PERC = {};
const SHELF = [
  { keys:['tape flute','broken music box'], two:['rusty bell','worn rhodes'], pad:['tape choir','broken organ'] },
  { keys:['rusty bell','tape flute'], two:['cello','tape flute'], pad:['tape choir','dusty strings'] },
  { keys:['prepared piano'], two:['tape flute','cello'], pad:['dusty strings'] },
  { keys:['prepared piano','gritty organ'], two:['rusty bell','tape flute'], pad:['broken organ','dusty strings'] },
  { keys:['worn rhodes','gritty organ'], two:['tape flute','rusty bell','cello'], pad:['dusty strings','tape choir'] },
  { keys:['broken music box','prepared piano'], two:['tape flute','rusty bell'], pad:['broken organ','tape choir'] } ];
const KICKY = 'just kick,kick and snare,kick and clap', HANDY = 'hand drums,shaker,soft claps', BARE = 'just kick,hand drums';
const K = (name, bpm, bar, style, keys, two, pad, bass, drone, groove, perc, kit, texture, o = {}) => {
  const l = s => s.split(','), n = Object.keys(KINDS).length;
  KINDS[name] = { bpm, bar, style:l(style), keys:l(keys), two:l(two), pad:l(pad), bass:l(bass), drone:l(drone), groove:l(groove), kit:l(kit), texture:l(texture), haze:0, beat:.8, mo:0, sc:0, reg:0, sw:.11, look:['blob', 2], ...o };
  WORN[name] = { ...SHELF[Math.floor(n / 7)], grit: o.grit ?? .4 }; PIPES[name] = o.pipes ?? .1; SONG[name] = o.song ?? .15; PERC[name] = [o.perc ?? .5, ...l(perc)];
};
// water
K('stream',  [72,92],  [16],       'ripple',        'harp,kalimba,water drop',        'ocarina,,cello,hollow flute',   'glass,breath,strings',      'round,upright,fretless',         'glass halo,bowl,tanpura',         'pattering,half time',          HANDY, 'hand,brush',        'rain,hush',  { haze:.05, beat:.7, look:['dashes', 3] });
K('tide',    [48,60],  [16],       'swell,surge',   'glass bow,singers,chamber strings', 'harp,church,cello,oo voices', 'hum,choir,low strings',     'bowed,deep,velvet bass',         'deep pipe,voices,bowl',           'distant,heartbeat',            BARE,  'soft,hand',         'sea',        { haze:.15, beat:.65, song:0, look:['lines', 3] });
K('rain',    [80,100], [16],       'drip,pick',     'water drop,celesta,felt piano',  ',muted horn,violin,singers',    'velvet,haze,strings',       'felt bass,bass guitar,round',    'hum,tape loop,harmonium',         'lazy,shuffle,pattering',       HANDY, 'dusty,brush',       'rain',       { song:.4, look:['flakes', 14] });
K('ice',     [46,58],  [16,12],    'spiral,swell',  'frost bell,glass bow,church',    'celesta,,oo voices',            'glass,shimmer,breath',      'sub,bowed,deep',                 'glass halo,bowed metal,bowl',     'distant',                      BARE,  'soft',              'hush',       { haze:.2, beat:.5, sc:2, reg:4, pipes:0, look:['facets', 12] });
K('marsh',   [62,74],  [16],       'stab,call',     'dub chord,electric piano,bamboo', ',ocarina,kalimba,cello',       'organ,hum,low strings',     'deep,sub,velvet bass,round',     'deep pipe,reed,insects',          'dub,two step,heartbeat',       BARE,  'wood,soft',         'rain,vinyl', { haze:.1, beat:1, mo:-1, sc:3, grit:.55, pipes:.2, look:['pools', 3] });
K('spring',  [84,104], [16,16,12], 'accrue,ripple', 'marimba,water drop,toy piano',   'glass bow,violin,ocarina',      'breath,accordion,shimmer',  'upright,round,bass guitar',      'tanpura,glass halo,harmonium',    'pattering,shuffle,two step',   HANDY, 'hand,wood',         'hush,rain',  { mo:1, sc:1, reg:2, song:.3, look:['beads', 32] });
K('deep',    [44,54],  [16],       'orbit,swell',   'glow,gong,singers',              'church,cello,,hollow flute',    'hum,haze,low strings,pipes', 'sub,deep,bowed',                'deep pipe,singing stone,bowed metal', 'heartbeat,distant',        BARE,  'soft',              'sea,hush',   { haze:.3, beat:.6, mo:-1, sc:3, reg:-7, pipes:0, look:['orbits', 2] });
// sky
K('snow',    [48,60],  [16,12],    'fall',          'celesta,music box,felt piano,frost bell', ',singers,cello,glass bow', 'choir,breath,low strings', 'velvet bass,felt bass,bowed',   'voices,wind,glass halo',          'distant,heartbeat',            BARE,  'soft,brush',        'hush,vinyl', { haze:.2, beat:.55, reg:2, look:['flakes', 18] });
K('cloud',   [54,66],  [16,12],    'chords,swell',  'glow,chamber strings,vibraphone', 'muted horn,,oo voices',        'haze,velvet,choir,strings', 'velvet bass,round,fretless',     'hum,voices,harmonium',            'half time,distant,lazy',       BARE,  'brush,soft',        'hush,tape',  { haze:.18, beat:.65, mo:1, look:['pools', 2] });
K('wind',    [66,84],  [16],       'surge,call',    'hollow flute,harp,ocarina',      'dulcimer,cello,singers',        'pipes,breath,hum',          'fretless,bowed,deep',            'wind,deep pipe,reed',             'distant,pattering',            HANDY, 'hand,soft',         'hush,sea',   { haze:.12, beat:.65, sc:1, pipes:.35, look:['dashes', 5] });
K('aurora',  [56,70],  [16],       'arp,ripple',    'neon pluck,glow,frost bell',     'glass bow,violin,singers',      'shimmer,neon,choir',        'synth bass,velvet bass,sub',     'glass halo,singing stone,voices', 'half time,heartbeat,night drive', KICKY, 'drum_machine,soft', 'tape,hush', { haze:.15, beat:.7, mo:1, reg:3, sw:.02, look:['lines', 6] });
K('storm',   [70,86],  [16,12],    'surge,stab',    'cello,gong,dub chord',           'muted horn,violin,,church',     'low strings,swarm,organ',   'deep,bowed,pulse',               'bowed metal,reed,wind',           'dub,half time,dusty break',    BARE,  'dusty,wood',        'rain',       { beat:1, mo:-1, grit:.6, reg:-4, look:['facets', 6] });
K('mist',    [50,62],  [16],       'firefly,chords', 'felt piano,glow,electric piano', ',hollow flute,cello',          'haze,breath,hum',           'round,velvet bass,sub',          'hum,wind,voices',                 'heartbeat,distant',            BARE,  'soft,brush',        'hush,rain',  { haze:.35, beat:.55, sc:3, look:['pools', 1] });
K('dawn',    [64,80],  [16,12],    'branch,melody', 'nylon guitar,electric piano,harp', 'ocarina,violin,cello',        'strings,accordion,velvet',  'upright,round,bass guitar',      'harmonium,tanpura,voices',        'lazy,pattering,half time',     HANDY, 'brush,hand',        'hush,vinyl', { haze:-.05, mo:1, song:.6, look:['blob', 2] });
// forest
K('canopy',  [64,84],  [16,16,12], 'branch',        'marimba,nylon guitar,kalimba',   'ocarina,muted horn,violin,',    'organ,strings,pipes',       'upright,felt bass,bass guitar',  'harmonium,deep pipe,insects',     'shuffle,pattering,lazy',       HANDY, 'wood,hand',         'rain,hush',  { beat:.85, pipes:.25, look:['twigs', 9] });
K('fern',    [70,88],  [16],       'spiral,pick',   'harp,dulcimer,soft pluck',       'glass bow,ocarina,',            'breath,strings,accordion',  'round,upright,felt bass',        'tanpura,harmonium,glass halo',    'pattering,lazy,half time',     HANDY, 'brush,hand',        'hush,rain',  { sc:1, look:['sunflower', 90] });
K('moss',    [52,64],  [16],       'accrue,chords', 'felt piano,bamboo,glow',         ',cello,oo voices',              'velvet,hum,low strings',    'velvet bass,felt bass,sub',      'hum,deep pipe,singing stone',     'heartbeat,half time',          BARE,  'soft,wood',         'rain,vinyl', { haze:.2, beat:.65, reg:-5, look:['blob', 4] });
K('roots',   [58,72],  [16],       'branch,riff',   'cello,dulcimer,prepared piano',  'bamboo,muted horn,,gong',       'low strings,organ,pipes',   'deep,upright,bowed',             'singing stone,reed,deep pipe',    'dub,lazy,half time',           BARE,  'wood,hand',         'vinyl,hush', { beat:.95, mo:-1, sc:1, reg:-7, look:['twigs', 6] });
K('pollen',  [92,112], [16],       'ripple,firefly', 'toy piano,celesta,soft pluck',  'violin,oo voices,,ocarina',     'shimmer,accordion,breath',  'felt bass,synth bass,round',     'glass halo,harmonium,tanpura',    'two step,pattering,shuffle',   HANDY, 'brush,wood',        'hush,tape',  { beat:.65, mo:1, reg:4, look:['beads', 24] });
K('meadow',  [68,90],  [16,12,16], 'pick,call',     'nylon guitar,harp,dulcimer',     'ocarina,,violin,singers',       'accordion,strings,choir',   'upright,bass guitar,round',      'tanpura,harmonium,deep pipe',     'pattering,lazy,shuffle',       HANDY, 'brush,hand',        'hush,rain',  { haze:-.05, beat:.9, song:1, look:['grass', 3] });
K('autumn',  [60,76],  [16,16,12], 'fall,melody',   'felt piano,electric piano,nylon guitar', 'cello,violin,muted horn', 'dusty strings,strings,hum', 'bass guitar,upright,felt bass', 'tape loop,harmonium,hum',         'boom bap,lazy,half time',      KICKY, 'dusty,brush',       'vinyl,tape', { beat:1, mo:-1, song:.5, grit:.55, look:['flakes', 10] });
// earth
K('canyon',  [54,68],  [16],       'drip,melody',   'dulcimer,hollow flute,gong',     'ocarina,,cello',                'pipes,low strings,haze',    'deep,upright,sub',               'singing stone,wind,bowed metal',  'dub,distant,half time',        BARE,  'hand,wood',         'hush,sea',   { haze:.28, beat:.85, sc:1, pipes:.3, look:['facets', 8] });
K('dune',    [66,80],  [16],       'accrue,riff',   'dulcimer,koto,nylon guitar',     'hollow flute,violin,',          'pipes,organ,strings',       'fretless,upright,round',         'tanpura,reed,singing stone',      'pattering,dub,two step',       HANDY, 'hand',              'hush,sea',   { sc:2, pipes:.2, perc:.8, look:['lines', 4] });
K('peaks',   [50,62],  [16,16,12], 'swell,fall',    'church,singers,chamber strings', 'muted horn,glass bow,violin',   'choir,low strings,strings', 'bowed,fretless,velvet bass',     'voices,bowed metal,wind',         'distant',                      BARE,  'soft',              'hush,tape',  { haze:.2, beat:.65, look:['facets', 8] });
K('cave',    [46,58],  [16],       'drip',          'water drop,gong,frost bell',     ',oo voices,church',             'hum,haze,glass',            'sub,deep,velvet bass',           'singing stone,bowl,deep pipe',    'heartbeat,distant,dub',        BARE,  'soft,wood',         'hush',       { haze:.4, beat:.6, mo:-1, sc:2, reg:-3, look:['pools', 4] });
K('lava',    [58,70],  [16],       'riff,drip',     'gritty organ,dub chord,worn rhodes', 'muted horn,,rusty bell',    'swarm,neon,broken organ',   'synth bass,deep,pulse',          'reed,tape loop,bowed metal',      'dub,dusty break,boom bap',     KICKY, 'dusty,drum_machine', 'tape,vinyl', { beat:1, mo:-1, grit:.8, reg:-5, look:['blob', 1] });
K('quartz',  [78,96],  [16],       'spiral,weave',  'frost bell,celesta,kalimba',     'glass bow,music box,vibraphone', 'glass,shimmer,organ',      'round,synth bass,felt bass',     'bowl,glass halo,bowed metal',     'two step,night drive,shuffle', KICKY, 'wood,drum_machine', 'hush,tape',  { beat:.75, reg:3, sw:.02, pipes:0, look:['facets', 16] });
K('islands', [76,96],  [16,16,12], 'weave,accrue',  'kalimba,marimba,bamboo',         'celesta,ocarina,koto,singers',  'glass,organ,strings',       'upright,fretless,bass guitar',   'tanpura,bowl,insects',            'pattering,shuffle,two step',   HANDY, 'wood,hand',         'sea,hush',   { beat:.7, sc:1, song:.35, pipes:.2, look:['beads', 32] });
// night
K('dusk',    [62,82],  [16,16,12], 'melody,chords', 'electric piano,felt piano,vibraphone', ',muted horn,cello,oo voices', 'velvet,strings,choir', 'bass guitar,upright,round',      'tape loop,harmonium,hum',         'boom bap,lazy,dusty break',    KICKY, 'dusty,drum_machine', 'vinyl,tape', { beat:1, song:.4, grit:.5, pipes:.16, look:['blob', 2] });
K('moon',    [48,60],  [16,12],    'swell,melody',  'glass bow,glow,cello',           'celesta,,singers,harp',         'velvet,shimmer,low strings', 'velvet bass,bowed,sub',         'glass halo,hum,voices',           'heartbeat,distant',            BARE,  'soft,brush',        'hush,vinyl', { haze:.2, beat:.6, look:['orbits', 1] });
K('stars',   [58,72],  [16],       'orbit,ripple',  'celesta,frost bell,music box',   'glow,violin,,singers',          'shimmer,haze,choir',        'sub,velvet bass,round',          'glass halo,singing stone,bowl',   'distant,heartbeat,half time',  BARE,  'soft,drum_machine', 'hush,tape',  { haze:.22, beat:.6, reg:5, sc:3, look:['sunflower', 60] });
K('fireflies', [60,76], [16],      'firefly',       'kalimba,neon pluck,vibraphone',  'hollow flute,cello,',           'velvet,hum,breath',         'round,felt bass,upright',        'insects,tanpura,hum',             'lazy,heartbeat,half time',     HANDY, 'hand,brush',        'hush,rain',  { haze:.08, beat:.75, sc:1, look:['sunflower', 34] });
K('orbit',   [54,70],  [16],       'orbit',         'vibraphone,electric piano,church', 'celesta,oo voices,koto',      'neon,haze,glass',           'deep,sub,synth bass',            'bowl,reed,tape loop',             'night drive,heartbeat,dub',    KICKY, 'drum_machine,soft', 'tape,hush',  { haze:.15, beat:.7, sw:.02, pipes:0, look:['orbits', 3] });
K('ember',   [58,72],  [16,12],    'riff,chords',   'worn rhodes,nylon guitar,glow',  'muted horn,cello,tape flute',   'dusty strings,velvet,tape choir', 'bass guitar,fretless,felt bass', 'tape loop,reed,hum',        'lazy,boom bap,shuffle',        KICKY, 'dusty,brush',       'vinyl',      { beat:.95, mo:-1, grit:.7, song:.4, reg:-3, look:['blob', 3] });
K('eclipse', [50,64],  [16],       'surge,spiral',  'gong,chamber strings,neon pluck', 'violin,hollow flute,',         'swarm,choir,low strings',   'deep,synth bass,sub',            'singing stone,bowed metal,voices', 'dub,night drive,distant',     BARE,  'drum_machine,wood', 'tape,sea',   { haze:.2, mo:-1, sc:2, sw:.02, look:['orbits', 4] });
// life
K('spiral',  [80,100], [16],       'spiral',        'toy piano,koto,soft pluck',      'glass bow,violin,vibraphone',   'neon,accordion,breath',     'synth bass,round,fretless',      'tanpura,tape loop,hum',           'two step,dusty break,boom bap', KICKY, 'dusty,wood',        'vinyl,tape', { beat:.9, look:['sunflower', 110] });
K('shell',   [56,70],  [16,12],    'firefly,fall',  'harp,music box,singers',         'hollow flute,,glass bow',       'pipes,glass,choir',         'fretless,round,bowed',           'bowl,voices,deep pipe',           'half time,distant,heartbeat',  BARE,  'soft,hand',         'sea',        { haze:.15, beat:.65, sc:2, look:['lines', 2] });
K('flock',   [76,96],  [16,12],    'call',          'ocarina,bamboo,celesta',         'violin,hollow flute,kalimba',   'breath,strings,pipes',      'upright,fretless,felt bass',     'wind,insects,harmonium',          'pattering,shuffle,two step',   HANDY, 'brush,hand',        'hush,sea',   { beat:.75, mo:1, reg:4, sc:1, pipes:.3, look:['grass', 5] });
K('hive',    [94,114], [16],       'arp,accrue',    'neon pluck,soft pluck,bamboo',   'muted horn,electric piano,singers', 'swarm,neon,accordion',  'pulse,synth bass,round',         'insects,reed,tape loop',          'night drive,two step,shuffle', KICKY, 'drum_machine,wood', 'tape,vinyl', { haze:-.05, beat:.85, sw:.02, song:.4, look:['bars', 24] });
K('web',     [68,84],  [16],       'weave,pick',    'koto,harp,music box',            'oo voices,violin,church',       'glass,haze,dusty strings',  'felt bass,round,velvet bass',    'glass halo,bowed metal,tanpura',  'shuffle,heartbeat,lazy',       KICKY, 'brush,wood',        'vinyl,hush', { haze:.1, sc:2, look:['twigs', 12] });
K('coral',   [74,92],  [16,12],    'branch,weave',  'marimba,vibraphone,water drop',  'singers,celesta,ocarina',       'organ,shimmer,choir',       'bass guitar,round,upright',      'bowl,harmonium,glass halo',       'shuffle,pattering,two step',   HANDY, 'wood,hand',         'sea,tape',   { beat:.75, mo:1, song:.3, look:['beads', 16] });
K('whale',   [42,52],  [16],       'swell,call',    'cello,hollow flute,singers',     'gong,,glass bow,oo voices',     'hum,low strings,haze',      'bowed,sub,deep',                 'voices,deep pipe,singing stone',  'distant,heartbeat',            BARE,  'soft',              'sea',        { haze:.35, beat:.5, sc:1, reg:-7, song:0, look:['lines', 8] });
const KN = Object.keys(KINDS), famOf = k => Math.floor(KN.indexOf(k) / 7);
// a scale with gaps, as the notes that are off: [in a bright mode, in a dark one]
const GAPS = [null, [[3,6],[1,5]], [[1,5],[3,6]], [[2],[2]]];
// light percussion needs lifting to be heard at all
const LIFT = { shaker:2, distant:1.55, 'hand drums':1.3, 'just kick':1.25, 'lilting kick':1.25, 'soft claps':1.15, 'swaying claps':1.2, 'rolling hands':1.2 };
// sparse playing needs more level to sit at the same place in the mix
const STYLE = { riff:2.1, melody:2, chords:1.8, swell:2.064, stab:1.6, pick:1.15, arp:.85, weave:1, ripple:1.15, fall:1.5, branch:1.65, orbit:1.9, spiral:1.35, drip:1.5, call:1.7, accrue:1.1, firefly:1.5, surge:1.6 }, BLV = { sub:2.4, upright:1.7, 'bass guitar':1.5, fretless:2.3, 'synth bass':1.7, pulse:1.2, deep:2.2, bowed:1.6, round:.85, 'velvet bass':.68, 'felt bass':1.15 };
// darkest to brightest; each step changes one note
const BRIGHT = ['aeolian','dorian','mixolydian','ionian','lydian'];
// Short hooks, [step of 32, how busy it has to be]. The answer half is left out on every other chord.
const RIFFS = [
  [[0,0],[3,0],[6,.1],[10,.3],[12,.1],[20,.2],[22,.35],[27,.55]],
  [[2,0],[4,0],[7,.15],[8,.3],[14,.1],[18,.25],[20,.2],[24,.5]],
  [[0,0],[2,.25],[6,0],[8,.1],[11,.35],[16,.2],[22,.2],[24,.45]],
];
const PICKS = [[0,-1,2,-1,1,-1,3,-1,2,-1,1,-1,3,-1,2,-1],[0,-1,1,2,-1,3,-1,2,0,-1,1,3,-1,2,-1,1],[0,-1,3,-1,2,-1,1,-1,0,-1,2,-1,3,-1,1,-1]];
// [step of 32, how busy it has to be]; the first of each always plays.
const RHYTHMS = [
  [[0,0],[12,.12],[6,.34],[20,.45],[26,.7],[15,.85]],
  [[4,0],[16,.14],[10,.36],[26,.5],[22,.7],[30,.88]],
  [[0,0],[14,.18],[8,.34],[22,.46],[3,.66],[28,.82]],
  [[6,0],[20,.12],[14,.3],[28,.5],[10,.68],[24,.86]],
  [[2,0],[18,.16],[8,.38],[24,.44],[12,.72],[29,.85]],
];
/* World names: soft syllables, no real words. Made from the world's own number, so it always has the same name.
 * port/app/dsp/names.h has the same three lists (written by port/gen_tables.js). */
const SYL = [['ve','lu','mo','sa','ne','ori','tha','el','os','va','mi','lo','ru','na','se','ae','no','wi','su','ha','ila','ke','ulo','be','ro','fa','li','ena','du','yo','pa','ora'],
  ['lu','ra','mi','no','sse','la','va','ri','lle','mo','na','we','re','do','ni','sha','le','mu','ro','the','ly','wa','ba','zi'],
  ['mo','ra','len','wyn','la','no','ssa','ro','mir','na','vel','ri','um','ine','sei','lo','da','th','rel','lin','ne','va','ren','my']];
const NN = ['C','D\u266d','D','E\u266d','E','F','F\u266f','G','A\u266d','A','B\u266d','B'];

/*LV*/const LV = {"pad":{"velvet":1.251,"breath":0.231,"glass":0.343,"strings":0.207,"choir":0.634,"hum":0.367,"accordion":0.622,"neon":0.886,"organ":0.326,"tape choir":0.639,"dusty strings":0.252,"broken organ":0.331,"low strings":0.219,"haze":0.242,"shimmer":0.41,"pipes":0.322,"swarm":0.452},"keys":{"electric piano":0.488,"vibraphone":0.42,"felt piano":0.307,"kalimba":0.582,"music box":0.444,"nylon guitar":1.009,"harp":1.136,"koto":2.04,"marimba":0.622,"celesta":0.479,"toy piano":0.518,"glass bow":0.314,"muted horn":0.954,"ocarina":0.455,"neon pluck":2.061,"dub chord":3.508,"church":0.328,"soft pluck":1.097,"worn rhodes":0.552,"tape flute":0.353,"rusty bell":0.399,"broken music box":0.559,"prepared piano":0.44,"panpipe":0.297,"gritty organ":0.336,"violin":0.199,"cello":0.232,"chamber strings":0.205,"singers":0.368,"oo voices":0.444,"water drop":0.672,"frost bell":0.407,"bamboo":0.697,"hollow flute":0.361,"dulcimer":1.471,"glow":0.384,"gong":0.351},"drone":{"hum":0.515,"reed":2.036,"bowl":0.56,"wind":1.412,"tanpura":1.838,"harmonium":0.869,"glass halo":0.516,"voices":1.133,"bowed metal":1.205,"tape loop":1.075,"deep pipe":0.59,"singing stone":1.043,"insects":1.645},"bass":{"sub":0.261,"upright":0.731,"bass guitar":0.982,"fretless":0.567,"synth bass":1.073,"pulse":1.828,"deep":0.405,"bowed":1.349}};/*LV*/
for (const B of [PADS, KEYS, DRONES, BASSES]) for (const n in B) B[n].lv = (LV[B === PADS ? 'pad' : B === KEYS ? 'keys' : B === DRONES ? 'drone' : 'bass'] || {})[n] || 1;
KEYS.ocarina.lv *= .7;   // a pure tone up high cuts through more than its level says

module.exports = { LIFT, FAMILY, GAPS, PERC, KICKS, PADS, KEYS, DRONES, BASSES, GROOVES, TEXTURES, MODES, KINDS, SWAYS, CHORUS, WORN, KITS, RHYTHMS, RIFFS, PICKS, SYL, NN, BRIGHT, RELATIVE, DIRT, SONG, PIPES, STYLE, BLV, LINES };
